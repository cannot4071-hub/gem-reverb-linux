/* void blend_avx2(uint32_t *d, uint8_t *cov, size_t n, uint32_t col)
   Paints premultiplied ARGB col over n pixels through the coverage, then clears the coverage.
   n is a multiple of 32. Same rounding as paint() in draw.c; 8 pixels at a time. */
#ifdef __x86_64__
        .section .rodata
        .p2align 5
spread: .rept 2                                 /* coverage of each pixel into its 4 channels */
        .byte 0,0,0,0, 4,4,4,4, 8,8,8,8, 12,12,12,12
        .endr
        .text
        .globl  blend_avx2
        .hidden blend_avx2
        .type   blend_avx2, @function
        .p2align 4
blend_avx2:
        test    %rdx, %rdx
        jz      9f
        vpxor   %xmm4, %xmm4, %xmm4             /* zero */
        vmovd   %ecx, %xmm11
        vpbroadcastd %xmm11, %ymm11             /* 8 pixels of col */
        vpunpcklbw %ymm4, %ymm11, %ymm5         /* col as words */
        mov     $0x00800080, %eax
        vmovd   %eax, %xmm6
        vpbroadcastd %xmm6, %ymm6               /* 128 */
        mov     $0x01010101, %eax
        vmovd   %eax, %xmm7
        vpbroadcastd %xmm7, %ymm7               /* 257: ((x+128)*257)>>16 == (x+127)/255 */
        mov     $0x00ff00ff, %eax
        vmovd   %eax, %xmm8
        vpbroadcastd %xmm8, %ymm8               /* 255 */
        vmovdqa spread(%rip), %ymm9
        xor     %eax, %eax
        .p2align 4
1:      vmovdqu (%rsi,%rax), %ymm0
        vptest  %ymm0, %ymm0                    /* 32 empty pixels? */
        jnz     2f
        add     $32, %rax
        cmp     %rdx, %rax
        jb      1b
        jmp     8f
2:      lea     32(%rax), %r8
3:      mov     (%rsi,%rax), %r9                /* 8 coverage bytes */
        test    %r9, %r9
        jz      6f
        cmp     $-1, %r9                        /* all fully covered by an opaque colour: just store */
        jne     4f
        cmp     $0xff000000, %ecx
        jb      4f
        vmovdqu %ymm11, (%rdi,%rax,4)
        jmp     5f
4:      vmovq   %r9, %xmm0
        vpmovzxbd %xmm0, %ymm0
        vpshufb %ymm9, %ymm0, %ymm0
        vpunpcklbw %ymm4, %ymm0, %ymm1          /* a, low half */
        vpunpckhbw %ymm4, %ymm0, %ymm0          /* a, high half */
        vpmullw %ymm5, %ymm1, %ymm1
        vpmullw %ymm5, %ymm0, %ymm0
        vpaddw  %ymm6, %ymm1, %ymm1
        vpaddw  %ymm6, %ymm0, %ymm0
        vpmulhuw %ymm7, %ymm1, %ymm1            /* col * a / 255 */
        vpmulhuw %ymm7, %ymm0, %ymm0
        vmovdqu (%rdi,%rax,4), %ymm2
        vpunpcklbw %ymm4, %ymm2, %ymm3          /* destination, low half */
        vpunpckhbw %ymm4, %ymm2, %ymm2
        vpshuflw $0xff, %ymm1, %ymm10
        vpshufhw $0xff, %ymm10, %ymm10
        vpxor   %ymm8, %ymm10, %ymm10           /* keep = 255 - alpha */
        vpmullw %ymm10, %ymm3, %ymm3
        vpshuflw $0xff, %ymm0, %ymm10
        vpshufhw $0xff, %ymm10, %ymm10
        vpxor   %ymm8, %ymm10, %ymm10
        vpmullw %ymm10, %ymm2, %ymm2
        vpaddw  %ymm6, %ymm3, %ymm3
        vpaddw  %ymm6, %ymm2, %ymm2
        vpmulhuw %ymm7, %ymm3, %ymm3
        vpmulhuw %ymm7, %ymm2, %ymm2
        vpaddw  %ymm1, %ymm3, %ymm3
        vpaddw  %ymm0, %ymm2, %ymm2
        vpackuswb %ymm2, %ymm3, %ymm3           /* saturates at 255 */
        vmovdqu %ymm3, (%rdi,%rax,4)
5:      movq    $0, (%rsi,%rax)
6:      add     $8, %rax
        cmp     %r8, %rax
        jb      3b
        cmp     %rdx, %rax
        jb      1b
8:      vzeroupper
9:      ret
        .size   blend_avx2, . - blend_avx2
#endif
        .section .note.GNU-stack,"",@progbits
