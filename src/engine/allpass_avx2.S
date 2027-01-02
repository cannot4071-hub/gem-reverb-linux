// rdi d, rsi out, rdx in, rcx n, xmm0 g
    .text
    .globl allpass_avx2
    .type allpass_avx2,@function
    .p2align 5
allpass_avx2:
    vbroadcastss %xmm0, %ymm0
    xor %eax, %eax
    mov %rcx, %r8
    and $-8, %r8
    jz 2f
    .p2align 4
1:  vmovups (%rdx,%rax,4), %ymm1          // z
    vmovups (%rdi,%rax,4), %ymm2
    vfnmadd231ps %ymm1, %ymm0, %ymm2      // y = d - g*z
    vmovups %ymm2, (%rsi,%rax,4)
    vfmadd231ps %ymm2, %ymm0, %ymm1       // z + g*y
    vmovups %ymm1, (%rdi,%rax,4)
    add $8, %rax
    cmp %r8, %rax
    jb 1b
2:  cmp %rcx, %rax
    jae 4f
3:  vmovss (%rdx,%rax,4), %xmm1
    vmovss (%rdi,%rax,4), %xmm2
    vfnmadd231ss %xmm1, %xmm0, %xmm2
    vmovss %xmm2, (%rsi,%rax,4)
    vfmadd231ss %xmm2, %xmm0, %xmm1
    vmovss %xmm1, (%rdi,%rax,4)
    inc %rax
    cmp %rcx, %rax
    jb 3b
4:  vzeroupper
    ret
    .size allpass_avx2,.-allpass_avx2
    .section .note.GNU-stack,"",@progbits
