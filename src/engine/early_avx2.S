// Early reflections, AVX2+FMA: dst[j] = sum over 8 taps of src[t][j] * gain[t]
// void early_avx2(float *dst, const float *const *src, const float *gain, long n)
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
    vbroadcastss 4*\t(%rdx), %ymm\g
.endm

// ymm0 / xmm0 accumulates; tap 0 starts the sum, the rest are fused into it
.macro VECTOR ptr, t, g
    .if \t == 0
    vmulps      (\ptr,%rsi,4), %ymm\g, %ymm0
    .else
    vfmadd231ps (\ptr,%rsi,4), %ymm\g, %ymm0
    .endif
.endm

.macro SCALAR ptr, t, g
    .if \t == 0
    vmulss      (\ptr,%rsi,4), %xmm\g, %xmm0
    .else
    vfmadd231ss (\ptr,%rsi,4), %xmm\g, %xmm0
    .endif
.endm

    .text
    .globl early_avx2
    .type early_avx2,@function
    .p2align 5
early_avx2:
    push    %rbx
    push    %r12
    push    %r13
    EACH_TAP LOAD_TAP
    xor     %esi, %esi
    mov     %rcx, %rdx
    and     $-8, %rdx                  // frames handled 8 at a time
    jz      .Ltail
    .p2align 4
.Lvector:
    EACH_TAP VECTOR
    vmovups %ymm0, (%rdi,%rsi,4)
    add     $8, %rsi
    cmp     %rdx, %rsi
    jb      .Lvector
.Ltail:
    cmp     %rcx, %rsi
    jae     .Ldone
.Lscalar:
    EACH_TAP SCALAR
    vmovss  %xmm0, (%rdi,%rsi,4)
    inc     %rsi
    cmp     %rcx, %rsi
    jb      .Lscalar
.Ldone:
    vzeroupper
    pop     %r13
    pop     %r12
    pop     %rbx
    ret
    .size early_avx2,.-early_avx2
    .section .note.GNU-stack,"",@progbits
