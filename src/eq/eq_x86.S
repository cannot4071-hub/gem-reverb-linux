/* Gem EQ kernels, SysV x86-64, AVX2+FMA and SSE2.

   The 31 bands are a serial cascade, so they run as a skewed pipeline: vector lane j holds
   band j/2, channel j%2, and at step t it works on sample t - j/2. Each step shifts every
   band's output one band up. The first and last steps of a block update only the lanes that
   have a sample, so block boundaries are exact and no delay is added.

   k[group][coef][8] and z[group][2][8]: 8 groups of 4 bands, lanes L0 R0 L1 R1 L2 R2 L3 R3.
   Coefficients: y = k0 x + z1;  z1 = k1 x - k3 y + z2;  z2 = k2 x - k4 y. Band 31 passes through. */
        .text

/* ---------------- AVX2: 4 registers of 4 bands, 16 bands per pass ---------------- */
/* g = group, y/z1/z2 = its registers, yp = output of the group below (or the input) */
.macro AVX_G g, y, z1, z2, yp, edge
        vperm2i128 $0x21, %ymm\y, %ymm\yp, %ymm13
        vpalignr $8, %ymm13, %ymm\y, %ymm12             /* x */
.if \edge
        vpbroadcastd -8(%rsp), %ymm15                   /* t + 1 > lane band */
        vpcmpgtd .Lidx8+\g*32(%rip), %ymm15, %ymm15
        vpbroadcastd -4(%rsp), %ymm13                   /* lane band > t - n */
        vmovdqa .Lidx8+\g*32(%rip), %ymm14
        vpcmpgtd %ymm13, %ymm14, %ymm14
        vpand   %ymm14, %ymm15, %ymm15
.endif
        vmovaps %ymm\z1, %ymm\y
        vfmadd231ps \g*160(%rdx), %ymm12, %ymm\y
.if \edge
        vmulps  \g*160+32(%rdx), %ymm12, %ymm13
        vaddps  %ymm\z2, %ymm13, %ymm13
        vfnmadd231ps \g*160+96(%rdx), %ymm\y, %ymm13
        vmulps  \g*160+64(%rdx), %ymm12, %ymm14
        vfnmadd231ps \g*160+128(%rdx), %ymm\y, %ymm14
        vblendvps %ymm15, %ymm13, %ymm\z1, %ymm\z1
        vblendvps %ymm15, %ymm14, %ymm\z2, %ymm\z2
.else
        vmulps  \g*160+32(%rdx), %ymm12, %ymm\z1
        vaddps  %ymm\z2, %ymm\z1, %ymm\z1
        vfnmadd231ps \g*160+96(%rdx), %ymm\y, %ymm\z1
        vmulps  \g*160+64(%rdx), %ymm12, %ymm\z2
        vfnmadd231ps \g*160+128(%rdx), %ymm\y, %ymm\z2
.endif
.endm

.macro AVX_STEP edge
        vxorps  %xmm14, %xmm14, %xmm14
        cmp     %rsi, %rax
        jae     8f
        vbroadcastsd (%rdi,%rax,8), %ymm14
8:
.if \edge
        vperm2i128 $0x21, %ymm0, %ymm14, %ymm13
        vpalignr $8, %ymm13, %ymm0, %ymm13
        vmovups %ymm13, -40(%rsp)
.endif
        AVX_G   3, 3, 7, 11, 2, \edge
        AVX_G   2, 2, 6, 10, 1, \edge
        AVX_G   1, 1, 5, 9, 0, \edge
.if \edge
        vpbroadcastd -8(%rsp), %ymm15
        vpcmpgtd .Lidx8(%rip), %ymm15, %ymm15
        vpbroadcastd -4(%rsp), %ymm13
        vmovdqa .Lidx8(%rip), %ymm14
        vpcmpgtd %ymm13, %ymm14, %ymm14
        vpand   %ymm14, %ymm15, %ymm15
        vmovups -40(%rsp), %ymm12
        vmovaps %ymm4, %ymm0
        vfmadd231ps (%rdx), %ymm12, %ymm0
        vmulps  32(%rdx), %ymm12, %ymm13
        vaddps  %ymm8, %ymm13, %ymm13
        vfnmadd231ps 96(%rdx), %ymm0, %ymm13
        vmulps  64(%rdx), %ymm12, %ymm14
        vfnmadd231ps 128(%rdx), %ymm0, %ymm14
        vblendvps %ymm15, %ymm13, %ymm4, %ymm4
        vblendvps %ymm15, %ymm14, %ymm8, %ymm8
.else
        AVX_G   0, 0, 4, 8, 14, 0
.endif
        cmp     $15, %rax
        jb      9f
        vextractf128 $1, %ymm3, %xmm13
        vmovhps %xmm13, -120(%rdi,%rax,8)
9:
.endm

/* void eq_bands_avx2(float *io, long n, const float *k, float *z) */
        .globl  eq_bands_avx2
        .type   eq_bands_avx2, @function
        .p2align 5
eq_bands_avx2:
        test    %rsi, %rsi
        jle     5f
        mov     $2, %r8d
        lea     15(%rsi), %r9
1:      .irp r,0,1,2,3
        vxorps  %xmm\r, %xmm\r, %xmm\r
        .endr
        .irp r,4,5,6,7
        vmovups (\r-4)*64(%rcx), %ymm\r
        .endr
        .irp r,8,9,10,11
        vmovups (\r-8)*64+32(%rcx), %ymm\r
        .endr
        xor     %eax, %eax
        .p2align 5
2:      cmp     $15, %rax
        jb      3f
        cmp     %rsi, %rax
        jae     3f
        AVX_STEP 0
        inc     %rax
        jmp     2b
3:      lea     1(%rax), %r10d
        mov     %r10d, -8(%rsp)
        mov     %eax, %r10d
        sub     %esi, %r10d
        mov     %r10d, -4(%rsp)
        AVX_STEP 1
        inc     %rax
        cmp     %r9, %rax
        jb      2b
        .irp r,4,5,6,7
        vmovups %ymm\r, (\r-4)*64(%rcx)
        .endr
        .irp r,8,9,10,11
        vmovups %ymm\r, (\r-8)*64+32(%rcx)
        .endr
        add     $640, %rdx
        add     $256, %rcx
        dec     %r8d
        jnz     1b
        vzeroupper
5:      ret
        .size   eq_bands_avx2, . - eq_bands_avx2

/* ---------------- SSE2: 4 registers of 2 bands, 8 bands per pass ---------------- */
/* h = register 0..3 of the pass (two per group), at = its offsets into k */
.macro SSE_G h, k, y, z1, z2, yp, edge
        movaps  %xmm\yp, %xmm12
        shufps  $0x4e, %xmm\y, %xmm12                   /* x */
.if \edge
        movd    -8(%rsp), %xmm15
        pshufd  $0, %xmm15, %xmm15
        pcmpgtd .Lidx4+\h*16(%rip), %xmm15
        movd    -4(%rsp), %xmm14
        pshufd  $0, %xmm14, %xmm14
        movdqa  .Lidx4+\h*16(%rip), %xmm13
        pcmpgtd %xmm14, %xmm13
        pand    %xmm13, %xmm15
.endif
        movaps  %xmm12, %xmm\y
        mulps   \k(%rdx), %xmm\y
        addps   %xmm\z1, %xmm\y
.if \edge
        movaps  %xmm12, %xmm13
        mulps   \k+32(%rdx), %xmm13
        addps   %xmm\z2, %xmm13
        movaps  %xmm\y, %xmm14
        mulps   \k+96(%rdx), %xmm14
        subps   %xmm14, %xmm13
        xorps   %xmm\z1, %xmm13
        andps   %xmm15, %xmm13
        xorps   %xmm13, %xmm\z1
        movaps  %xmm12, %xmm13
        mulps   \k+64(%rdx), %xmm13
        movaps  %xmm\y, %xmm12
        mulps   \k+128(%rdx), %xmm12
        subps   %xmm12, %xmm13
        xorps   %xmm\z2, %xmm13
        andps   %xmm15, %xmm13
        xorps   %xmm13, %xmm\z2
.else
        movaps  %xmm12, %xmm\z1
        mulps   \k+32(%rdx), %xmm\z1
        addps   %xmm\z2, %xmm\z1
        movaps  %xmm\y, %xmm13
        mulps   \k+96(%rdx), %xmm13
        subps   %xmm13, %xmm\z1
        movaps  %xmm12, %xmm\z2
        mulps   \k+64(%rdx), %xmm\z2
        movaps  %xmm\y, %xmm13
        mulps   \k+128(%rdx), %xmm13
        subps   %xmm13, %xmm\z2
.endif
.endm

.macro SSE_STEP edge
        xorps   %xmm14, %xmm14
        cmp     %rsi, %rax
        jae     8f
        movq    (%rdi,%rax,8), %xmm14
        punpcklqdq %xmm14, %xmm14
8:
.if \edge
        movaps  %xmm14, %xmm12
        shufps  $0x4e, %xmm0, %xmm12
        movups  %xmm12, -40(%rsp)
.endif
        SSE_G   3, 176, 3, 7, 11, 2, \edge
        SSE_G   2, 160, 2, 6, 10, 1, \edge
        SSE_G   1, 16, 1, 5, 9, 0, \edge
.if \edge
        movd    -8(%rsp), %xmm15
        pshufd  $0, %xmm15, %xmm15
        pcmpgtd .Lidx4(%rip), %xmm15
        movd    -4(%rsp), %xmm14
        pshufd  $0, %xmm14, %xmm14
        movdqa  .Lidx4(%rip), %xmm13
        pcmpgtd %xmm14, %xmm13
        pand    %xmm13, %xmm15
        movups  -40(%rsp), %xmm12
        movaps  %xmm12, %xmm0
        mulps   (%rdx), %xmm0
        addps   %xmm4, %xmm0
        movaps  %xmm12, %xmm13
        mulps   32(%rdx), %xmm13
        addps   %xmm8, %xmm13
        movaps  %xmm0, %xmm14
        mulps   96(%rdx), %xmm14
        subps   %xmm14, %xmm13
        xorps   %xmm4, %xmm13
        andps   %xmm15, %xmm13
        xorps   %xmm13, %xmm4
        movaps  %xmm12, %xmm13
        mulps   64(%rdx), %xmm13
        movaps  %xmm0, %xmm12
        mulps   128(%rdx), %xmm12
        subps   %xmm12, %xmm13
        xorps   %xmm8, %xmm13
        andps   %xmm15, %xmm13
        xorps   %xmm13, %xmm8
.else
        SSE_G   0, 0, 0, 4, 8, 14, 0
.endif
        cmp     $7, %rax
        jb      9f
        movhps  %xmm3, -56(%rdi,%rax,8)
9:
.endm

        .globl  eq_bands_sse2
        .type   eq_bands_sse2, @function
        .p2align 5
eq_bands_sse2:
        test    %rsi, %rsi
        jle     5f
        mov     $4, %r8d
        lea     7(%rsi), %r9
1:      .irp r,0,1,2,3
        xorps   %xmm\r, %xmm\r
        .endr
        movups  (%rcx), %xmm4
        movups  16(%rcx), %xmm5
        movups  64(%rcx), %xmm6
        movups  80(%rcx), %xmm7
        movups  32(%rcx), %xmm8
        movups  48(%rcx), %xmm9
        movups  96(%rcx), %xmm10
        movups  112(%rcx), %xmm11
        xor     %eax, %eax
        .p2align 5
2:      cmp     $7, %rax
        jb      3f
        cmp     %rsi, %rax
        jae     3f
        SSE_STEP 0
        inc     %rax
        jmp     2b
3:      lea     1(%rax), %r10d
        mov     %r10d, -8(%rsp)
        mov     %eax, %r10d
        sub     %esi, %r10d
        mov     %r10d, -4(%rsp)
        SSE_STEP 1
        inc     %rax
        cmp     %r9, %rax
        jb      2b
        movups  %xmm4, (%rcx)
        movups  %xmm5, 16(%rcx)
        movups  %xmm6, 64(%rcx)
        movups  %xmm7, 80(%rcx)
        movups  %xmm8, 32(%rcx)
        movups  %xmm9, 48(%rcx)
        movups  %xmm10, 96(%rcx)
        movups  %xmm11, 112(%rcx)
        add     $320, %rdx
        add     $128, %rcx
        dec     %r8d
        jnz     1b
5:      ret
        .size   eq_bands_sse2, . - eq_bands_sse2

/* void eq_out(float *io, long n, float *lim, float g, float step): volume and limiter */
        .globl  eq_out
        .type   eq_out, @function
        .p2align 4
eq_out:
        test    %rsi, %rsi
        jle     4f
        movss   (%rdx), %xmm2
        movss   .Lceil(%rip), %xmm6
        movss   .Lrel(%rip), %xmm7
        movss   .Lone(%rip), %xmm8
        movaps  .Labs(%rip), %xmm9
        .p2align 4
1:      movq    (%rdi), %xmm3
        movaps  %xmm0, %xmm4
        shufps  $0, %xmm4, %xmm4
        mulps   %xmm4, %xmm3
        movaps  %xmm3, %xmm4
        andps   %xmm9, %xmm4
        movaps  %xmm4, %xmm5
        shufps  $0x55, %xmm5, %xmm5
        maxss   %xmm5, %xmm4
        movaps  %xmm8, %xmm5
        comiss  %xmm6, %xmm4
        jbe     2f
        movaps  %xmm6, %xmm5
        divss   %xmm4, %xmm5
2:      movaps  %xmm5, %xmm4
        subss   %xmm2, %xmm4
        mulss   %xmm7, %xmm4
        addss   %xmm4, %xmm2
        minss   %xmm5, %xmm2
        movaps  %xmm2, %xmm4
        shufps  $0, %xmm4, %xmm4
        mulps   %xmm4, %xmm3
        movq    %xmm3, (%rdi)
        addss   %xmm1, %xmm0
        add     $8, %rdi
        dec     %rsi
        jnz     1b
        movss   %xmm2, (%rdx)
4:      ret
        .size   eq_out, . - eq_out

/* void eq_an_*(const float *io, long n, const float k[3][32], float z[2][32], float sum[32])
   31 independent band-passes (+1 idle). All vectors of bands run side by side in one pass,
   so their feedback chains overlap in the CPU. */
.macro AN_AVX g, z1, z2, e
        vmovaps %ymm\z1, %ymm1
        vfmadd231ps \g*32(%rdx), %ymm0, %ymm1           /* y = b0 x + z1 */
        vmovaps %ymm\z2, %ymm\z1
        vfnmadd231ps \g*32+128(%rdx), %ymm1, %ymm\z1    /* z1 = z2 - a1 y */
        vmulps  \g*32+256(%rdx), %ymm1, %ymm\z2
        vfnmsub231ps \g*32(%rdx), %ymm0, %ymm\z2        /* z2 = -b0 x - a2 y */
        vfmadd231ps %ymm1, %ymm1, %ymm\e
.endm
        .globl  eq_an_avx2
        .type   eq_an_avx2, @function
        .p2align 5
eq_an_avx2:
        test    %rsi, %rsi
        jle     3f
        vbroadcastss .Lhalf(%rip), %ymm14
        vmovups 0(%rcx), %ymm4
        vmovups 32(%rcx), %ymm5
        vmovups 64(%rcx), %ymm6
        vmovups 96(%rcx), %ymm7
        vmovups 128(%rcx), %ymm8
        vmovups 160(%rcx), %ymm9
        vmovups 192(%rcx), %ymm10
        vmovups 224(%rcx), %ymm11
        vxorps  %xmm2, %xmm2, %xmm2
        vxorps  %xmm3, %xmm3, %xmm3
        vxorps  %xmm12, %xmm12, %xmm12
        vxorps  %xmm13, %xmm13, %xmm13
        xor     %eax, %eax
        .p2align 5
2:      vbroadcastss (%rdi,%rax,8), %ymm0
        vbroadcastss 4(%rdi,%rax,8), %ymm1
        vaddps  %ymm1, %ymm0, %ymm0
        vmulps  %ymm14, %ymm0, %ymm0
        AN_AVX  0, 4, 8, 2
        AN_AVX  1, 5, 9, 3
        AN_AVX  2, 6, 10, 12
        AN_AVX  3, 7, 11, 13
        inc     %rax
        cmp     %rsi, %rax
        jl      2b
        vmovups %ymm4, (%rcx)
        vmovups %ymm5, 32(%rcx)
        vmovups %ymm6, 64(%rcx)
        vmovups %ymm7, 96(%rcx)
        vmovups %ymm8, 128(%rcx)
        vmovups %ymm9, 160(%rcx)
        vmovups %ymm10, 192(%rcx)
        vmovups %ymm11, 224(%rcx)
        vmovups %ymm2, (%r8)
        vmovups %ymm3, 32(%r8)
        vmovups %ymm12, 64(%r8)
        vmovups %ymm13, 96(%r8)
        vzeroupper
3:      ret
        .size   eq_an_avx2, . - eq_an_avx2

/* SSE2: 4 vectors (16 bands) side by side, two passes */
.macro AN_SSE g, z1, z2, e
        movaps  %xmm0, %xmm2
        mulps   \g*16(%rdx), %xmm2                      /* b0 x */
        movaps  %xmm2, %xmm1
        addps   %xmm\z1, %xmm1                          /* y */
        movaps  %xmm1, %xmm3
        mulps   \g*16+128(%rdx), %xmm3
        movaps  %xmm\z2, %xmm\z1
        subps   %xmm3, %xmm\z1
        movaps  %xmm1, %xmm3
        mulps   \g*16+256(%rdx), %xmm3
        addps   %xmm3, %xmm2
        xorps   %xmm\z2, %xmm\z2
        subps   %xmm2, %xmm\z2                          /* -(b0 x + a2 y) */
        mulps   %xmm1, %xmm1
        addps   %xmm1, %xmm\e
.endm
        .globl  eq_an_sse2
        .type   eq_an_sse2, @function
        .p2align 5
eq_an_sse2:
        test    %rsi, %rsi
        jle     3f
        mov     $2, %r9d
1:      movups  (%rcx), %xmm4
        movups  16(%rcx), %xmm5
        movups  32(%rcx), %xmm6
        movups  48(%rcx), %xmm7
        movups  128(%rcx), %xmm8
        movups  144(%rcx), %xmm9
        movups  160(%rcx), %xmm10
        movups  176(%rcx), %xmm11
        .irp r,12,13,14,15
        xorps   %xmm\r, %xmm\r
        .endr
        xor     %eax, %eax
        .p2align 5
2:      movq    (%rdi,%rax,8), %xmm0
        pshufd  $0x55, %xmm0, %xmm1
        pshufd  $0, %xmm0, %xmm0
        pshufd  $0, %xmm1, %xmm1
        addps   %xmm1, %xmm0
        mulps   .Lhalf(%rip), %xmm0
        AN_SSE  0, 4, 8, 12
        AN_SSE  1, 5, 9, 13
        AN_SSE  2, 6, 10, 14
        AN_SSE  3, 7, 11, 15
        inc     %rax
        cmp     %rsi, %rax
        jl      2b
        movups  %xmm4, (%rcx)
        movups  %xmm5, 16(%rcx)
        movups  %xmm6, 32(%rcx)
        movups  %xmm7, 48(%rcx)
        movups  %xmm8, 128(%rcx)
        movups  %xmm9, 144(%rcx)
        movups  %xmm10, 160(%rcx)
        movups  %xmm11, 176(%rcx)
        movups  %xmm12, (%r8)
        movups  %xmm13, 16(%r8)
        movups  %xmm14, 32(%r8)
        movups  %xmm15, 48(%r8)
        add     $64, %rdx
        add     $64, %rcx
        add     $64, %r8
        dec     %r9d
        jnz     1b
3:      ret
        .size   eq_an_sse2, . - eq_an_sse2

        .section .rodata
        .p2align 5
.Lidx8: .long 0,0,1,1,2,2,3,3, 4,4,5,5,6,6,7,7, 8,8,9,9,10,10,11,11, 12,12,13,13,14,14,15,15
.Lidx4: .long 0,0,1,1, 2,2,3,3, 4,4,5,5, 6,6,7,7
.Labs:  .long 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff
.Lsign: .long 0x80000000, 0x80000000, 0x80000000, 0x80000000
.Lhalf: .float 0.5, 0.5, 0.5, 0.5
.Lceil: .float 0.999
.Lrel:  .float 0.0002
.Lone:  .float 1.0
        .section .note.GNU-stack,"",@progbits
