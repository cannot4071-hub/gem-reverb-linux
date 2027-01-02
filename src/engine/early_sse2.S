// Early reflections, SSE2: dst[j] = sum over 8 taps of src[t][j] * gain[t]
// void early_sse2(float *dst, const float *const *src, const float *gain, long n)
//   rdi = dst, rsi = src, rdx = gain, rcx = n. rsi becomes the index j.

// one line per tap: source pointer register, tap number, gain register number
.macro EACH_TAP op
    \op %rax, 0, 8
    \op %r8,  1, 9
    \op %r9,  2, 10
    \op %r10, 3, 11
    \op %r11, 4, 12
    \op %rbx, 5, 13
    \op %r12, 6, 14
    \op %r13, 7, 15
.endm

.macro LOAD_TAP ptr, t, g
    mov     8*\t(%rsi), \ptr
    movss   4*\t(%rdx), %xmm\g
    shufps  $0, %xmm\g, %xmm\g
.endm

// xmm0 accumulates; tap 0 starts the sum, the rest are added to it
.macro VECTOR ptr, t, g
    .if \t == 0
    movups  (\ptr,%rsi,4), %xmm0
    mulps   %xmm\g, %xmm0
    .else
    movups  (\ptr,%rsi,4), %xmm1
    mulps   %xmm\g, %xmm1
    addps   %xmm1, %xmm0
    .endif
.endm

.macro SCALAR ptr, t, g
    .if \t == 0
    movss   (\ptr,%rsi,4), %xmm0
    mulss   %xmm\g, %xmm0
    .else
    movss   (\ptr,%rsi,4), %xmm1
    mulss   %xmm\g, %xmm1
    addss   %xmm1, %xmm0
    .endif
.endm

    .text
    .globl early_sse2
    .type early_sse2,@function
    .p2align 5
early_sse2:
    push    %rbx
    push    %r12
    push    %r13
    EACH_TAP LOAD_TAP
    xor     %esi, %esi
    mov     %rcx, %rdx
    and     $-4, %rdx                  // frames handled 4 at a time
    jz      .Ltail
    .p2align 4
.Lvector:
    EACH_TAP VECTOR
    movups  %xmm0, (%rdi,%rsi,4)
    add     $4, %rsi
    cmp     %rdx, %rsi
    jb      .Lvector
.Ltail:
    cmp     %rcx, %rsi
    jae     .Ldone
.Lscalar:
    EACH_TAP SCALAR
    movss   %xmm0, (%rdi,%rsi,4)
    inc     %rsi
    cmp     %rcx, %rsi
    jb      .Lscalar
.Ldone:
    pop     %r13
    pop     %r12
    pop     %rbx
    ret
    .size early_sse2,.-early_sse2
    .section .note.GNU-stack,"",@progbits
