// rdi d, rsi out, rdx in, rcx n, xmm0 g
    .text
    .globl allpass_sse2
    .type allpass_sse2,@function
    .p2align 5
allpass_sse2:
    shufps $0, %xmm0, %xmm0
    xor %eax, %eax
    mov %rcx, %r8
    and $-4, %r8
    jz 2f
    .p2align 4
1:  movups (%rdx,%rax,4), %xmm1
    movups (%rdi,%rax,4), %xmm2
    movaps %xmm1, %xmm3
    mulps %xmm0, %xmm3
    subps %xmm3, %xmm2
    movups %xmm2, (%rsi,%rax,4)
    mulps %xmm0, %xmm2
    addps %xmm2, %xmm1
    movups %xmm1, (%rdi,%rax,4)
    add $4, %rax
    cmp %r8, %rax
    jb 1b
2:  cmp %rcx, %rax
    jae 4f
3:  movss (%rdx,%rax,4), %xmm1
    movss (%rdi,%rax,4), %xmm2
    movaps %xmm1, %xmm3
    mulss %xmm0, %xmm3
    subss %xmm3, %xmm2
    movss %xmm2, (%rsi,%rax,4)
    mulss %xmm0, %xmm2
    addss %xmm2, %xmm1
    movss %xmm1, (%rdi,%rax,4)
    inc %rax
    cmp %rcx, %rax
    jb 3b
4:  ret
    .size allpass_sse2,.-allpass_sse2
    .section .note.GNU-stack,"",@progbits
