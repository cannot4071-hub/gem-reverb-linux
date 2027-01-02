// rdi dst, rsi src[8], rdx gain[8], rcx n. Generated layout: one pass over all 8 taps.
    .text
    .globl early_avx2
    .type early_avx2,@function
    .p2align 5
early_avx2:
    push %rbx
    push %r12
    push %r13
    mov 0(%rsi), %rax
    vbroadcastss 0(%rdx), %ymm8
    mov 8(%rsi), %r8
    vbroadcastss 4(%rdx), %ymm9
    mov 16(%rsi), %r9
    vbroadcastss 8(%rdx), %ymm10
    mov 24(%rsi), %r10
    vbroadcastss 12(%rdx), %ymm11
    mov 32(%rsi), %r11
    vbroadcastss 16(%rdx), %ymm12
    mov 40(%rsi), %rbx
    vbroadcastss 20(%rdx), %ymm13
    mov 48(%rsi), %r12
    vbroadcastss 24(%rdx), %ymm14
    mov 56(%rsi), %r13
    vbroadcastss 28(%rdx), %ymm15
    xor %esi, %esi
    mov %rcx, %rdx
    and $-8, %rdx
    jz 2f
    .p2align 4
1:
    vmulps (%rax,%rsi,4), %ymm8, %ymm0
    vfmadd231ps (%r8,%rsi,4), %ymm9, %ymm0
    vfmadd231ps (%r9,%rsi,4), %ymm10, %ymm0
    vfmadd231ps (%r10,%rsi,4), %ymm11, %ymm0
    vfmadd231ps (%r11,%rsi,4), %ymm12, %ymm0
    vfmadd231ps (%rbx,%rsi,4), %ymm13, %ymm0
    vfmadd231ps (%r12,%rsi,4), %ymm14, %ymm0
    vfmadd231ps (%r13,%rsi,4), %ymm15, %ymm0
    vmovups %ymm0, (%rdi,%rsi,4)
    add $8, %rsi
    cmp %rdx, %rsi
    jb 1b
2:  cmp %rcx, %rsi
    jae 4f
3:
    vmulss (%rax,%rsi,4), %xmm8, %xmm0
    vfmadd231ss (%r8,%rsi,4), %xmm9, %xmm0
    vfmadd231ss (%r9,%rsi,4), %xmm10, %xmm0
    vfmadd231ss (%r10,%rsi,4), %xmm11, %xmm0
    vfmadd231ss (%r11,%rsi,4), %xmm12, %xmm0
    vfmadd231ss (%rbx,%rsi,4), %xmm13, %xmm0
    vfmadd231ss (%r12,%rsi,4), %xmm14, %xmm0
    vfmadd231ss (%r13,%rsi,4), %xmm15, %xmm0
    vmovss %xmm0, (%rdi,%rsi,4)
    inc %rsi
    cmp %rcx, %rsi
    jb 3b
4:
    vzeroupper
    pop %r13
    pop %r12
    pop %rbx
    ret
    .size early_avx2,.-early_avx2
    .section .note.GNU-stack,"",@progbits
