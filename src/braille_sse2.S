/* braille_sse2: same contract as braille_avx2, for CPUs without AVX2. */
#ifdef __x86_64__
        .text
        .globl  braille_sse2
        .hidden braille_sse2
        .type   braille_sse2, @function
        .p2align 4
braille_sse2:
        movdqu  (%rdi), %xmm0
        movdqu  16(%rdi), %xmm1
        pxor    %xmm2, %xmm2                    /* zero */
        movdqa  %xmm0, %xmm3
        movdqa  %xmm1, %xmm4
        pcmpeqb %xmm2, %xmm3
        pcmpeqb %xmm2, %xmm4
        pmovmskb %xmm3, %eax
        pmovmskb %xmm4, %edx
        shl     $16, %edx
        or      %edx, %eax
        not     %eax                            /* 1 where lit */
        test    %eax, %eax
        jz      1f
        mov     $0x2800, %edx
        movd    %edx, %xmm5
        pshufd  $0, %xmm5, %xmm5
        .macro  widen src, at
        movdqa  \src, %xmm3
        punpcklbw %xmm2, %xmm3                  /* 8 cells as words */
        movdqa  %xmm3, %xmm4
        punpcklwd %xmm2, %xmm3
        punpckhwd %xmm2, %xmm4
        por     %xmm5, %xmm3
        por     %xmm5, %xmm4
        movdqu  %xmm3, \at(%rsi)
        movdqu  %xmm4, \at+16(%rsi)
        movdqa  \src, %xmm3
        punpckhbw %xmm2, %xmm3                  /* the other 8 */
        movdqa  %xmm3, %xmm4
        punpcklwd %xmm2, %xmm3
        punpckhwd %xmm2, %xmm4
        por     %xmm5, %xmm3
        por     %xmm5, %xmm4
        movdqu  %xmm3, \at+32(%rsi)
        movdqu  %xmm4, \at+48(%rsi)
        .endm
        widen   %xmm0, 0
        widen   %xmm1, 64
1:      ret
        .size   braille_sse2, . - braille_sse2
#endif
        .section .note.GNU-stack,"",@progbits
