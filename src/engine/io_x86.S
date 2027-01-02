/* Reverb input filters and output stage, SysV x86-64. SSE2 and AVX2+FMA builds of one body. */
        .text
/* y = y * keep + in * a   (one FMA on the feedback path) */
.macro POLE_AVX y, in, a, keep
        vmulss  \a, \in, %xmm15
        vfmadd213ss %xmm15, \keep, \y
.endm
.macro POLE_SSE y, in, a, keep
        movaps  \in, %xmm15
        mulss   \a, %xmm15
        mulss   \keep, \y
        addss   %xmm15, \y
.endm

/* input(pre, io, n, w, st, side, ahc, alc)
   rdi = pre, rsi = io, rdx = n, ecx = w, r8 = st, r9d = side, xmm0 = ahc, xmm1 = alc
   xmm2 = 1 - ahc, xmm3 = 1 - alc, xmm4..7 = lp0 lp1 hp0 hp1 */
.macro INPUT name, pole
        .globl  \name
        .type   \name, @function
        .p2align 4
\name:
        test    %rdx, %rdx
        jle     3f
        movss   .Lone(%rip), %xmm2
        subss   %xmm0, %xmm2            /* 1 - ahc */
        movss   .Lone(%rip), %xmm3
        subss   %xmm1, %xmm3            /* 1 - alc */
        movaps  .Lmid(%rip), %xmm8      /* L, R gains: mid = L + R */
        test    %r9d, %r9d
        jz      1f
        movaps  .Lside(%rip), %xmm8     /* side = L - R */
1:      movss   (%r8), %xmm4
        movss   4(%r8), %xmm5
        movss   8(%r8), %xmm6
        movss   12(%r8), %xmm7
        .p2align 4
2:      movq    (%rsi), %xmm10          /* L R */
        mulps   %xmm8, %xmm10
        pshufd  $0x55, %xmm10, %xmm11
        addss   %xmm11, %xmm10          /* mono input */
        \pole   %xmm4, %xmm10, %xmm0, %xmm2
        \pole   %xmm5, %xmm4, %xmm0, %xmm2
        \pole   %xmm6, %xmm5, %xmm1, %xmm3
        movaps  %xmm5, %xmm12
        subss   %xmm6, %xmm12
        \pole   %xmm7, %xmm12, %xmm1, %xmm3
        subss   %xmm7, %xmm12
        movzwl  %cx, %eax               /* (w + f) & 65535 */
        movss   %xmm12, (%rdi,%rax,4)
        inc     %ecx
        add     $8, %rsi
        dec     %rdx
        jnz     2b
        movss   %xmm4, (%r8)
        movss   %xmm5, 4(%r8)
        movss   %xmm6, 8(%r8)
        movss   %xmm7, 12(%r8)
3:      ret
        .size   \name, . - \name
.endm
        INPUT   input_avx2, POLE_AVX
        INPUT   input_sse2, POLE_SSE

.macro SPLAT dst, src, i
        pshufd  $(\i * 0x55), \src, \dst
.endm

/* out(OutArgs *) : rdi = args, layout fixed by static_assert in kernels.h
   rcx = n, rax = frame, rsi = io, rdx/r8 = early L/R, r9/r10 = tail L/R, r11 = dry, rbx = wet
   xmm0 = gains (dry, early, tail, width), xmm1 = gain targets * 0.002, xmm2 = env, xmm3 = limiter */
        .globl  out_sse2
        .type   out_sse2, @function
        .p2align 4
out_sse2:
        movslq  44(%rdi), %rcx
        test    %rcx, %rcx
        jle     .Lout_done
        push    %rbx
        mov     48(%rdi), %rsi
        mov     56(%rdi), %rdx
        mov     64(%rdi), %r8
        mov     72(%rdi), %r9
        mov     80(%rdi), %r10
        mov     88(%rdi), %r11
        mov     96(%rdi), %rbx
        movups  (%rdi), %xmm0           /* g */
        movups  16(%rdi), %xmm1
        mulps   .Lglide(%rip), %xmm1    /* want * 0.002 */
        movss   32(%rdi), %xmm2         /* env */
        movss   36(%rdi), %xmm3         /* lim */
        xor     %eax, %eax
        .p2align 4
.Lout_frame:
        /* gain smoothing */
        mulps   .Lkeep(%rip), %xmm0
        addps   %xmm1, %xmm0
        /* ducking envelope follows the input peak */
        movq    (%rsi,%rax,8), %xmm4    /* L R */
        movaps  %xmm4, %xmm5
        andps   .Labs(%rip), %xmm5
        pshufd  $0x55, %xmm5, %xmm6
        maxss   %xmm6, %xmm5            /* peak */
        subss   %xmm2, %xmm5
        xorps   %xmm6, %xmm6
        maxss   %xmm5, %xmm6            /* rising part */
        minss   .Lzero(%rip), %xmm5     /* falling part */
        mulss   .Latt(%rip), %xmm6
        mulss   .Ldec(%rip), %xmm5
        addss   %xmm6, %xmm2
        addss   %xmm5, %xmm2
        movaps  %xmm2, %xmm5
        mulss   .Lfour(%rip), %xmm5
        minss   .Lone(%rip), %xmm5
        mulss   40(%rdi), %xmm5
        movss   .Lone(%rip), %xmm6
        subss   %xmm5, %xmm6            /* duck */
        shufps  $0, %xmm6, %xmm6
        /* early + tail, then width */
        movss   (%rdx,%rax,4), %xmm7
        movss   (%r8,%rax,4), %xmm8
        unpcklps %xmm8, %xmm7           /* early L R */
        movss   (%r9,%rax,4), %xmm8
        movss   (%r10,%rax,4), %xmm9
        unpcklps %xmm9, %xmm8           /* tail L R */
        SPLAT   %xmm9, %xmm0, 1
        SPLAT   %xmm10, %xmm0, 2
        mulps   %xmm9, %xmm7
        mulps   %xmm10, %xmm8
        mulps   .Ltail(%rip), %xmm8
        addps   %xmm8, %xmm7
        mulps   %xmm6, %xmm7            /* m */
        SPLAT   %xmm8, %xmm0, 3
        mulps   .Lhalf(%rip), %xmm8
        movaps  .Lhalf(%rip), %xmm9
        subps   %xmm8, %xmm9            /* k = .5 - .5 g3 */
        addps   .Lhalf(%rip), %xmm8     /* h = .5 + .5 g3 */
        pshufd  $0xe1, %xmm7, %xmm10
        mulps   %xmm8, %xmm7
        mulps   %xmm9, %xmm10
        addps   %xmm10, %xmm7           /* wet */
        SPLAT   %xmm8, %xmm0, 0
        mulps   %xmm8, %xmm4            /* dry */
        movq    %xmm4, (%r11,%rax,8)
        movq    %xmm7, (%rbx,%rax,8)
        addps   %xmm7, %xmm4            /* mix */
        /* limiter: instant attack, slow release */
        movaps  %xmm4, %xmm5
        andps   .Labs(%rip), %xmm5
        pshufd  $0x55, %xmm5, %xmm6
        maxss   %xmm6, %xmm5            /* top */
        movss   .Lone(%rip), %xmm6      /* need */
        comiss  .Lceil(%rip), %xmm5
        jbe     .Lout_limit
        movss   .Lceil(%rip), %xmm6
        divss   %xmm5, %xmm6
.Lout_limit:
        movaps  %xmm6, %xmm5
        subss   %xmm3, %xmm5
        mulss   .Lrel(%rip), %xmm5
        addss   %xmm5, %xmm3
        minss   %xmm6, %xmm3
        pshufd  $0, %xmm3, %xmm5
        mulps   %xmm5, %xmm4
        movq    %xmm4, (%rsi,%rax,8)
        inc     %rax
        cmp     %rcx, %rax
        jl      .Lout_frame
        movups  %xmm0, (%rdi)
        movss   %xmm2, 32(%rdi)
        movss   %xmm3, 36(%rdi)
        pop     %rbx
.Lout_done:
        ret
        .size   out_sse2, . - out_sse2
        .globl  out_avx2
        .set    out_avx2, out_sse2     /* the feedback chains are serial: wider registers gain nothing */

        .section .rodata
        .p2align 4
.Labs:  .long   0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff
.Lmid:  .float  0.5, 0.5, 0, 0
.Lside: .float  0.5, -0.5, 0, 0
.Lglide: .float 0.002, 0.002, 0.002, 0.002
.Lkeep: .float  0.998, 0.998, 0.998, 0.998
.Lhalf: .float  0.5, 0.5, 0.5, 0.5
.Ltail: .float  0.45, 0.45, 0.45, 0.45
.Lzero: .float  0
.Latt:  .float  0.01
.Ldec:  .float  0.00008
.Lfour: .float  4
.Lone:  .float  1
.Lceil: .float  0.999
.Lrel:  .float  0.0002
        .section .note.GNU-stack,"",@progbits
