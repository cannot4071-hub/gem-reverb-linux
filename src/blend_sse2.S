/* blend_sse2: same contract as blend_avx2, for CPUs without AVX2; 4 pixels at a time. */
#ifdef __x86_64__
        .text
        .globl  blend_sse2
        .hidden blend_sse2
        .type   blend_sse2, @function
        .p2align 4
blend_sse2:
        test    %rdx, %rdx
        jz      9f
        pxor    %xmm4, %xmm4                    /* zero */
        movd    %ecx, %xmm11
        pshufd  $0, %xmm11, %xmm11              /* 4 pixels of col */
        movdqa  %xmm11, %xmm5
        punpcklbw %xmm4, %xmm5                  /* col as words */
        mov     $0x00800080, %eax
        movd    %eax, %xmm6
        pshufd  $0, %xmm6, %xmm6                /* 128 */
        mov     $0x01010101, %eax
        movd    %eax, %xmm7
        pshufd  $0, %xmm7, %xmm7                /* 257 */
        mov     $0x00ff00ff, %eax
        movd    %eax, %xmm8
        pshufd  $0, %xmm8, %xmm8                /* 255 */
        xor     %eax, %eax
        .p2align 4
1:      movdqu  (%rsi,%rax), %xmm0
        movdqu  16(%rsi,%rax), %xmm1
        por     %xmm1, %xmm0
        pcmpeqb %xmm4, %xmm0
        pmovmskb %xmm0, %r9d
        cmp     $0xffff, %r9d                   /* 32 empty pixels? */
        jne     2f
        add     $32, %rax
        cmp     %rdx, %rax
        jb      1b
        ret
2:      lea     32(%rax), %r8
3:      mov     (%rsi,%rax), %r9d               /* 4 coverage bytes */
        test    %r9d, %r9d
        jz      6f
        cmp     $-1, %r9d
        jne     4f
        cmp     $0xff000000, %ecx
        jb      4f
        movdqu  %xmm11, (%rdi,%rax,4)
        jmp     5f
4:      movd    %r9d, %xmm0
        punpcklbw %xmm0, %xmm0
        punpcklwd %xmm0, %xmm0                  /* coverage of each pixel into its 4 channels */
        movdqa  %xmm0, %xmm1
        punpcklbw %xmm4, %xmm1
        punpckhbw %xmm4, %xmm0
        pmullw  %xmm5, %xmm1
        pmullw  %xmm5, %xmm0
        paddw   %xmm6, %xmm1
        paddw   %xmm6, %xmm0
        pmulhuw %xmm7, %xmm1
        pmulhuw %xmm7, %xmm0
        movdqu  (%rdi,%rax,4), %xmm2
        movdqa  %xmm2, %xmm3
        punpcklbw %xmm4, %xmm3
        punpckhbw %xmm4, %xmm2
        pshuflw $0xff, %xmm1, %xmm10
        pshufhw $0xff, %xmm10, %xmm10
        pxor    %xmm8, %xmm10
        pmullw  %xmm10, %xmm3
        pshuflw $0xff, %xmm0, %xmm10
        pshufhw $0xff, %xmm10, %xmm10
        pxor    %xmm8, %xmm10
        pmullw  %xmm10, %xmm2
        paddw   %xmm6, %xmm3
        paddw   %xmm6, %xmm2
        pmulhuw %xmm7, %xmm3
        pmulhuw %xmm7, %xmm2
        paddw   %xmm1, %xmm3
        paddw   %xmm0, %xmm2
        packuswb %xmm2, %xmm3
        movdqu  %xmm3, (%rdi,%rax,4)
5:      movl    $0, (%rsi,%rax)
6:      add     $4, %rax
        cmp     %r8, %rax
        jb      3b
        cmp     %rdx, %rax
        jb      1b
9:      ret
        .size   blend_sse2, . - blend_sse2
#endif
        .section .note.GNU-stack,"",@progbits
