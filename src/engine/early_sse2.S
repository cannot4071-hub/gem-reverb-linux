// rdi dst, rsi src[8], rdx gain[8], rcx n. Generated layout: one pass over all 8 taps.
    .text
    .globl early_sse2
    .type early_sse2,@function
    .p2align 5
early_sse2:
    push %rbx
    push %r12
    push %r13
    mov 0(%rsi), %rax
    movss 0(%rdx), %xmm8
    shufps $0, %xmm8, %xmm8
    mov 8(%rsi), %r8
    movss 4(%rdx), %xmm9
    shufps $0, %xmm9, %xmm9
    mov 16(%rsi), %r9
    movss 8(%rdx), %xmm10
    shufps $0, %xmm10, %xmm10
    mov 24(%rsi), %r10
    movss 12(%rdx), %xmm11
    shufps $0, %xmm11, %xmm11
    mov 32(%rsi), %r11
    movss 16(%rdx), %xmm12
    shufps $0, %xmm12, %xmm12
    mov 40(%rsi), %rbx
    movss 20(%rdx), %xmm13
    shufps $0, %xmm13, %xmm13
    mov 48(%rsi), %r12
    movss 24(%rdx), %xmm14
    shufps $0, %xmm14, %xmm14
    mov 56(%rsi), %r13
    movss 28(%rdx), %xmm15
    shufps $0, %xmm15, %xmm15
    xor %esi, %esi
    mov %rcx, %rdx
    and $-4, %rdx
    jz 2f
    .p2align 4
1:
    movups (%rax,%rsi,4), %xmm0
    mulps %xmm8, %xmm0
    movups (%r8,%rsi,4), %xmm1
    mulps %xmm9, %xmm1
    addps %xmm1, %xmm0
    movups (%r9,%rsi,4), %xmm1
    mulps %xmm10, %xmm1
    addps %xmm1, %xmm0
    movups (%r10,%rsi,4), %xmm1
    mulps %xmm11, %xmm1
    addps %xmm1, %xmm0
    movups (%r11,%rsi,4), %xmm1
    mulps %xmm12, %xmm1
    addps %xmm1, %xmm0
    movups (%rbx,%rsi,4), %xmm1
    mulps %xmm13, %xmm1
    addps %xmm1, %xmm0
    movups (%r12,%rsi,4), %xmm1
    mulps %xmm14, %xmm1
    addps %xmm1, %xmm0
    movups (%r13,%rsi,4), %xmm1
    mulps %xmm15, %xmm1
    addps %xmm1, %xmm0
    movups %xmm0, (%rdi,%rsi,4)
    add $4, %rsi
    cmp %rdx, %rsi
    jb 1b
2:  cmp %rcx, %rsi
    jae 4f
3:
    movss (%rax,%rsi,4), %xmm0
    mulss %xmm8, %xmm0
    movss (%r8,%rsi,4), %xmm1
    mulss %xmm9, %xmm1
    addss %xmm1, %xmm0
    movss (%r9,%rsi,4), %xmm1
    mulss %xmm10, %xmm1
    addss %xmm1, %xmm0
    movss (%r10,%rsi,4), %xmm1
    mulss %xmm11, %xmm1
    addss %xmm1, %xmm0
    movss (%r11,%rsi,4), %xmm1
    mulss %xmm12, %xmm1
    addss %xmm1, %xmm0
    movss (%rbx,%rsi,4), %xmm1
    mulss %xmm13, %xmm1
    addss %xmm1, %xmm0
    movss (%r12,%rsi,4), %xmm1
    mulss %xmm14, %xmm1
    addss %xmm1, %xmm0
    movss (%r13,%rsi,4), %xmm1
    mulss %xmm15, %xmm1
    addss %xmm1, %xmm0
    movss %xmm0, (%rdi,%rsi,4)
    inc %rsi
    cmp %rcx, %rsi
    jb 3b
4:
    pop %r13
    pop %r12
    pop %rbx
    ret
    .size early_sse2,.-early_sse2
    .section .note.GNU-stack,"",@progbits
