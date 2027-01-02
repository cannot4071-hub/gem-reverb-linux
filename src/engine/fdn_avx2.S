// 8-line delay network, AVX2+FMA. One ymm register holds all 8 lines.
// void fdn_avx2(FdnArgs *) : rdi = args. The layout is fixed by static_assert in kernels.h.
#define STRIDE 65548            /* bytes per line: (16384 + 3) floats */

#define ARG_LEN    0
#define ARG_STEP  32
#define ARG_LO    64
#define ARG_HF    96
#define ARG_GL   128
#define ARG_GH   160
#define ARG_AX   192
#define ARG_AD   196
#define ARG_FDN  200
#define ARG_D    208
#define ARG_WL   216
#define ARG_WR   224
#define ARG_W    232
#define ARG_N    236

#define BUF     %rsi            /* fdn[8][] */
#define DRY     %rdx            /* d[] */
#define WET_L   %rcx
#define WET_R   %r8
#define WPOS    %r9d            /* write position */
#define FRAME   %r10
#define FRAMES  %r11

#define LEN     %ymm0           /* state kept across frames */
#define STEP    %ymm1
#define LO      %ymm2
#define HF      %ymm3
#define RPOS    %ymm13          /* read position, +1 per frame */
#define AX      %ymm14
#define AD      %ymm15

#define FRAC    %ymm4           /* interpolation inputs, oldest (E) to newest (A) */
#define TAP_E   %ymm5
#define TAP_C   %ymm6
#define TAP_P   %ymm7           /* becomes the interpolated output */
#define TAP_A   %ymm8

#define IDX     -32             /* red zone: 8 read indices */

    .section .rodata
    .p2align 5
// sign masks for the three Hadamard stages
.Lsign_stage1:   .long 0,0x80000000,0,0x80000000,0,0x80000000,0,0x80000000
.Lsign_stage2:   .long 0,0,0x80000000,0x80000000,0,0,0x80000000,0x80000000
.Lsign_stage3: .long 0,0,0,0,0x80000000,0x80000000,0x80000000,0x80000000
// input send (0.35) with each line's sign built in
.Lsend:  .float 0.35,-0.35,-0.35,0.35,-0.35,-0.35,0.35,-0.35
.Lmask:  .rept 8
         .long 16383
         .endr
.Lone:   .rept 8
         .long 1
         .endr
.Lthree: .rept 8
         .float 3.0
         .endr
.Lfour:  .rept 8
         .float 4.0
         .endr
.Lfive:  .rept 8
         .float 5.0
         .endr
.Lhalf:  .rept 8
         .float 0.5
         .endr
.Lnorm:  .rept 8
         .float 0.35355339
         .endr
    .text

// load 4 samples of line i (low half) and line j (high half) into ymm\r
.macro PAIR i, j, r
    movl    IDX+4*\i(%rsp), %eax
    vmovups \i*STRIDE(BUF,%rax,4), %xmm\r
    movl    IDX+4*\j(%rsp), %eax
    vinsertf128 $1, \j*STRIDE(BUF,%rax,4), %ymm\r, %ymm\r
.endm

// store the 8 outputs (xmm4 = lines 0-3, xmm5 = lines 4-7) at rax + off
.macro PUT off
    vmovss     %xmm4, \off(%rax)
    vextractps $1, %xmm4, STRIDE+\off(%rax)
    vextractps $2, %xmm4, 2*STRIDE+\off(%rax)
    vextractps $3, %xmm4, 3*STRIDE+\off(%rax)
    vmovss     %xmm5, 4*STRIDE+\off(%rax)
    vextractps $1, %xmm5, 5*STRIDE+\off(%rax)
    vextractps $2, %xmm5, 6*STRIDE+\off(%rax)
    vextractps $3, %xmm5, 7*STRIDE+\off(%rax)
.endm

    .globl fdn_avx2
    .type fdn_avx2,@function
    .p2align 5
fdn_avx2:
    movslq  ARG_N(%rdi), FRAMES
    test    FRAMES, FRAMES
    jle     .Ldone
    mov     ARG_FDN(%rdi), BUF
    mov     ARG_D(%rdi), DRY
    mov     ARG_WL(%rdi), WET_L
    mov     ARG_WR(%rdi), WET_R
    mov     ARG_W(%rdi), WPOS
    xor     %r10d, %r10d                // FRAME = 0
    vmovups ARG_LEN(%rdi), LEN
    vmovups ARG_STEP(%rdi), STEP
    vmovups ARG_LO(%rdi), LO
    vmovups ARG_HF(%rdi), HF
    vbroadcastss ARG_AX(%rdi), AX
    vbroadcastss ARG_AD(%rdi), AD
    lea     -2(%r9), %eax
    vmovd   %eax, %xmm13
    vpbroadcastd %xmm13, RPOS

    .p2align 4
.Lframe:
    // 1. read positions: glide the lengths, split into integer and fraction
    vaddps     STEP, LEN, LEN
    vcvttps2dq LEN, %ymm5
    vcvtdq2ps  %ymm5, FRAC
    vsubps     FRAC, LEN, FRAC
    vpsubd     %ymm5, RPOS, %ymm6
    vpaddd     .Lone(%rip), RPOS, RPOS
    vpand      .Lmask(%rip), %ymm6, %ymm6
    vmovdqu    %ymm6, IDX(%rsp)

    // 2. load 4 samples per line, then transpose to one register per tap
    PAIR 0, 4, 5
    PAIR 1, 5, 6
    PAIR 2, 6, 7
    PAIR 3, 7, 8
    vunpcklps %ymm6, %ymm5, %ymm9
    vunpckhps %ymm6, %ymm5, %ymm10
    vunpcklps %ymm8, %ymm7, %ymm11
    vunpckhps %ymm8, %ymm7, %ymm12
    vshufps   $0x44, %ymm11, %ymm9, TAP_E
    vshufps   $0xEE, %ymm11, %ymm9, TAP_C
    vshufps   $0x44, %ymm12, %ymm10, TAP_P
    vshufps   $0xEE, %ymm12, %ymm10, TAP_A

    // 3. Hermite interpolation
    //    c3 = 3(p-c) + e - a
    vsubps      TAP_C, TAP_P, %ymm9
    vmulps      .Lthree(%rip), %ymm9, %ymm9
    vaddps      TAP_E, %ymm9, %ymm9
    vsubps      TAP_A, %ymm9, %ymm9
    //    c2 = 2a - 5p + 4c - e + u*c3
    vaddps      TAP_A, TAP_A, %ymm10
    vfnmadd231ps .Lfive(%rip), TAP_P, %ymm10
    vfmadd231ps .Lfour(%rip), TAP_C, %ymm10
    vsubps      TAP_E, %ymm10, %ymm10
    vfmadd231ps %ymm9, FRAC, %ymm10
    //    out = p + u/2 * (c - a + u*c2)
    vsubps      TAP_A, TAP_C, %ymm11
    vfmadd231ps %ymm10, FRAC, %ymm11
    vmulps      .Lhalf(%rip), FRAC, %ymm12
    vfmadd231ps %ymm11, %ymm12, TAP_P

    // 4. bass shelf, then high damping
    vsubps      LO, TAP_P, %ymm5
    vfmadd231ps %ymm5, AX, LO           // lo += ax * (x - lo)
    vsubps      LO, TAP_P, %ymm5
    vmulps      ARG_GH(%rdi), %ymm5, %ymm7
    vfmadd231ps ARG_GL(%rdi), LO, %ymm7 // gl*lo + gh*(x - lo)
    vsubps      HF, %ymm7, %ymm5
    vfmadd231ps %ymm5, AD, HF           // hf += ad * (y - hf)

    // 5. Hadamard feedback: three butterfly stages into ymm4
    vshufps     $0xB1, HF, HF, %ymm5
    vxorps      .Lsign_stage1(%rip), HF, %ymm4
    vaddps      %ymm4, %ymm5, %ymm4
    vshufps     $0x4E, %ymm4, %ymm4, %ymm5
    vxorps      .Lsign_stage2(%rip), %ymm4, %ymm4
    vaddps      %ymm4, %ymm5, %ymm4
    vperm2f128  $0x01, %ymm4, %ymm4, %ymm5
    vxorps      .Lsign_stage3(%rip), %ymm4, %ymm4
    vaddps      %ymm4, %ymm5, %ymm4

    // 6. wet outputs: row 1 is left, row 2 is right
    vmovshdup   %xmm4, %xmm5
    vmovss      %xmm5, (WET_L,FRAME,4)
    vmovhlps    %xmm4, %xmm4, %xmm5
    vmovss      %xmm5, (WET_R,FRAME,4)

    // 7. normalise, add the input, write back into the lines
    vmulps      .Lnorm(%rip), %ymm4, %ymm4
    vbroadcastss (DRY,FRAME,4), %ymm5
    vmulps      .Lsend(%rip), %ymm5, %ymm5
    vaddps      %ymm5, %ymm4, %ymm4
    vextractf128 $1, %ymm4, %xmm5
    mov     WPOS, %eax
    and     $16383, %eax
    cmp     $3, %eax
    lea     (BUF,%rax,4), %rax
    jae     .Lstore
    PUT     65536                       // keep the copy of the ring's start
.Lstore:
    PUT     0

    inc     WPOS
    inc     FRAME
    cmp     FRAMES, FRAME
    jb      .Lframe

    vmovups LEN, ARG_LEN(%rdi)
    vmovups LO, ARG_LO(%rdi)
    vmovups HF, ARG_HF(%rdi)
    vzeroupper
.Ldone:
    ret
    .size fdn_avx2,.-fdn_avx2
    .section .note.GNU-stack,"",@progbits
