// 8-line delay network, SSE2. Lines 0-3 and 4-7 sit in separate registers.
// void fdn_sse2(FdnArgs *) : rdi = args. The layout is fixed by static_assert in kernels.h.
#define STRIDE 65548            /* bytes per line: (16384 + 3) floats */

#define ARG_LEN    0
#define ARG_STEP  32            /* +16 for lines 4-7, same for LO, HF, GL, GH */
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

#define AX      %xmm14
#define AD      %xmm15

// Red zone. rsp is 8 mod 16 on entry, so both slots are 16-byte aligned.
#define IDX     -24             /* 4 read indices */
#define RPOS    -40             /* read position x4, +1 per frame */

    .section .rodata
    .p2align 4
// sign masks for the first two Hadamard stages
.Lsign_stage1:     .long 0,0x80000000,0,0x80000000
.Lsign_stage2:     .long 0,0,0x80000000,0x80000000
// input send (0.35) with each line's sign built in
.Lsend_lo: .float 0.35,-0.35,-0.35,0.35        // lines 0-3
.Lsend_hi: .float -0.35,-0.35,0.35,-0.35       // lines 4-7
.Lmask:    .long 16383,16383,16383,16383
.Lone:     .long 1,1,1,1
.Lthree:   .float 3,3,3,3
.Lfour:    .float 4,4,4,4
.Lfive:    .float 5,5,5,5
.Lhalf:    .float 0.5,0.5,0.5,0.5
.Lnorm:    .float 0.35355339,0.35355339,0.35355339,0.35355339
    .text

// load 4 samples of one line; slot picks its read index
.macro LOAD slot, line, reg
    movl    IDX+4*\slot(%rsp), %eax
    movups  (\line)*STRIDE(BUF,%rax,4), \reg
.endm

// Read, interpolate and filter 4 lines. base = first line, off = byte offset of
// this half in FdnArgs. The filtered output is left in \hf.
.macro HALF base, off, len, lo, hf
    // read positions: glide the lengths, split into integer and fraction (xmm11)
    addps     ARG_STEP+\off(%rdi), \len
    cvttps2dq \len, %xmm7
    cvtdq2ps  %xmm7, %xmm6
    movaps    \len, %xmm11
    subps     %xmm6, %xmm11
    movdqa    RPOS(%rsp), %xmm6
    psubd     %xmm7, %xmm6
    pand      .Lmask(%rip), %xmm6
    movdqa    %xmm6, IDX(%rsp)
    LOAD 0, \base+0, %xmm6
    LOAD 1, \base+1, %xmm7
    LOAD 2, \base+2, %xmm8
    LOAD 3, \base+3, %xmm9
    // transpose: xmm6 = e, xmm9 = c, xmm10 = p, xmm8 = a
    movaps    %xmm6, %xmm10
    unpcklps  %xmm7, %xmm6
    unpckhps  %xmm7, %xmm10
    movaps    %xmm8, %xmm7
    unpcklps  %xmm9, %xmm8
    unpckhps  %xmm9, %xmm7
    movaps    %xmm6, %xmm9
    movlhps   %xmm8, %xmm6
    shufps    $0xEE, %xmm8, %xmm9
    movaps    %xmm10, %xmm8
    movlhps   %xmm7, %xmm10
    shufps    $0xEE, %xmm7, %xmm8
    // Hermite: c3 = 3(p-c) + e - a
    movaps    %xmm10, %xmm7
    subps     %xmm9, %xmm7
    mulps     .Lthree(%rip), %xmm7
    addps     %xmm6, %xmm7
    subps     %xmm8, %xmm7
    mulps     %xmm11, %xmm7
    // c2 = 2a - 5p + 4c - e + u*c3
    movaps    %xmm8, %xmm12
    addps     %xmm12, %xmm12
    movaps    %xmm10, %xmm13
    mulps     .Lfive(%rip), %xmm13
    subps     %xmm13, %xmm12
    movaps    %xmm9, %xmm13
    mulps     .Lfour(%rip), %xmm13
    addps     %xmm13, %xmm12
    subps     %xmm6, %xmm12
    addps     %xmm12, %xmm7
    // out = p + u/2 * (c - a + u*c2)
    mulps     %xmm11, %xmm7
    subps     %xmm8, %xmm9
    addps     %xmm9, %xmm7
    mulps     .Lhalf(%rip), %xmm11
    mulps     %xmm11, %xmm7
    addps     %xmm7, %xmm10
    // bass shelf: lo += ax*(x - lo), y = gl*lo + gh*(x - lo)
    movaps    %xmm10, %xmm6
    subps     \lo, %xmm6
    mulps     AX, %xmm6
    addps     %xmm6, \lo
    movaps    %xmm10, %xmm6
    subps     \lo, %xmm6
    mulps     ARG_GH+\off(%rdi), %xmm6
    movaps    \lo, %xmm7
    mulps     ARG_GL+\off(%rdi), %xmm7
    addps     %xmm7, %xmm6
    // high damping: hf += ad*(y - hf)
    subps     \hf, %xmm6
    mulps     AD, %xmm6
    addps     %xmm6, \hf
.endm

// first two Hadamard stages within a half
.macro MIX reg
    pshufd  $0xB1, \reg, %xmm7
    xorps   .Lsign_stage1(%rip), \reg
    addps   %xmm7, \reg
    pshufd  $0x4E, \reg, %xmm7
    xorps   .Lsign_stage2(%rip), \reg
    addps   %xmm7, \reg
.endm

// store 4 outputs at rax + off; \reg is not modified, xmm7 is scratch
.macro PUT reg, base, off
    movss   \reg, (\base)*STRIDE+\off(%rax)
    pshufd  $0x55, \reg, %xmm7
    movss   %xmm7, (\base+1)*STRIDE+\off(%rax)
    pshufd  $0xAA, \reg, %xmm7
    movss   %xmm7, (\base+2)*STRIDE+\off(%rax)
    pshufd  $0xFF, \reg, %xmm7
    movss   %xmm7, (\base+3)*STRIDE+\off(%rax)
.endm

    .globl fdn_sse2
    .type fdn_sse2,@function
    .p2align 5
fdn_sse2:
    movslq  ARG_N(%rdi), FRAMES
    test    FRAMES, FRAMES
    jle     .Ldone
    mov     ARG_FDN(%rdi), BUF
    mov     ARG_D(%rdi), DRY
    mov     ARG_WL(%rdi), WET_L
    mov     ARG_WR(%rdi), WET_R
    mov     ARG_W(%rdi), WPOS
    xor     %r10d, %r10d                // FRAME = 0
    movaps  ARG_LEN(%rdi), %xmm0
    movaps  ARG_LEN+16(%rdi), %xmm1
    movaps  ARG_LO(%rdi), %xmm2
    movaps  ARG_LO+16(%rdi), %xmm3
    movaps  ARG_HF(%rdi), %xmm4
    movaps  ARG_HF+16(%rdi), %xmm5
    movss   ARG_AX(%rdi), AX
    shufps  $0, AX, AX
    movss   ARG_AD(%rdi), AD
    shufps  $0, AD, AD
    lea     -2(%r9), %eax
    movd    %eax, %xmm6
    pshufd  $0, %xmm6, %xmm6
    movdqa  %xmm6, RPOS(%rsp)

    .p2align 4
.Lframe:
    HALF 0, 0,  %xmm0, %xmm2, %xmm4
    HALF 4, 16, %xmm1, %xmm3, %xmm5
    movdqa  RPOS(%rsp), %xmm6
    paddd   .Lone(%rip), %xmm6
    movdqa  %xmm6, RPOS(%rsp)

    // Hadamard feedback: xmm12 = lines 0-3, xmm6 = lines 4-7
    movaps  %xmm4, %xmm12
    movaps  %xmm5, %xmm13
    MIX %xmm12
    MIX %xmm13
    movaps  %xmm12, %xmm6
    addps   %xmm13, %xmm12
    subps   %xmm13, %xmm6

    // wet outputs: row 1 is left, row 2 is right
    pshufd  $0x55, %xmm12, %xmm7
    movss   %xmm7, (WET_L,FRAME,4)
    movhlps %xmm12, %xmm7
    movss   %xmm7, (WET_R,FRAME,4)

    // normalise, add the input, write back into the lines
    mulps   .Lnorm(%rip), %xmm12
    mulps   .Lnorm(%rip), %xmm6
    movss   (DRY,FRAME,4), %xmm7
    shufps  $0, %xmm7, %xmm7
    movaps  %xmm7, %xmm13
    mulps   .Lsend_lo(%rip), %xmm7
    mulps   .Lsend_hi(%rip), %xmm13
    addps   %xmm7, %xmm12
    addps   %xmm13, %xmm6
    mov     WPOS, %eax
    and     $16383, %eax
    cmp     $3, %eax
    lea     (BUF,%rax,4), %rax
    jae     .Lstore
    PUT     %xmm12, 0, 65536            // keep the copy of the ring's start
    PUT     %xmm6, 4, 65536
.Lstore:
    PUT     %xmm12, 0, 0
    PUT     %xmm6, 4, 0

    inc     WPOS
    inc     FRAME
    cmp     FRAMES, FRAME
    jb      .Lframe

    movaps  %xmm0, ARG_LEN(%rdi)
    movaps  %xmm1, ARG_LEN+16(%rdi)
    movaps  %xmm2, ARG_LO(%rdi)
    movaps  %xmm3, ARG_LO+16(%rdi)
    movaps  %xmm4, ARG_HF(%rdi)
    movaps  %xmm5, ARG_HF+16(%rdi)
.Ldone:
    ret
    .size fdn_sse2,.-fdn_sse2
    .section .note.GNU-stack,"",@progbits
