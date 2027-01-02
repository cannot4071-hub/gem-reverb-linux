/* uint32_t braille_avx2(const uint8_t *cells, wchar_t *out)
   Turns 32 cells of braille dot bits into U+2800+bits and returns a mask of the lit cells.
   If none is lit it returns 0 and leaves out untouched. */
#ifdef __x86_64__
        .text
        .globl  braille_avx2
        .hidden braille_avx2
        .type   braille_avx2, @function
        .p2align 4
braille_avx2:
        xor     %eax, %eax
        vmovdqu (%rdi), %ymm0
        vptest  %ymm0, %ymm0
        jz      1f
        vpxor   %xmm1, %xmm1, %xmm1
        vpcmpeqb %ymm1, %ymm0, %ymm0
        vpmovmskb %ymm0, %eax
        not     %eax                            /* 1 where lit */
        mov     $0x2800, %edx
        vmovd   %edx, %xmm1
        vpbroadcastd %xmm1, %ymm1
        .irp    k, 0, 8, 16, 24
        vpmovzxbd \k(%rdi), %ymm0
        vpor    %ymm1, %ymm0, %ymm0
        vmovdqu %ymm0, 4*\k(%rsi)
        .endr
1:      vzeroupper
        ret
        .size   braille_avx2, . - braille_avx2
#endif
        .section .note.GNU-stack,"",@progbits
