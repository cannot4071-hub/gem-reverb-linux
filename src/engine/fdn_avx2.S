// 8-line delay network, AVX2+FMA. rdi = FdnArgs. One ymm holds all 8 lines.
#define STRIDE 65548            /* (16384 + 3) floats per line */
    .section .rodata
    .p2align 5
alt:  .long 0,0x80000000,0,0x80000000,0,0x80000000,0,0x80000000
two:  .long 0,0,0x80000000,0x80000000,0,0,0x80000000,0x80000000
four: .long 0,0,0,0,0x80000000,0x80000000,0x80000000,0x80000000
sgn:  .long 0,0x80000000,0x80000000,0,0x80000000,0x80000000,0,0x80000000
c3:   .float 3.0
c4:   .float 4.0
c5:   .float 5.0
half: .float 0.5
norm: .float 0.35355339
send: .float 0.35
    .p2align 5
mask: .long 16383,16383,16383,16383,16383,16383,16383,16383
one:  .long 1,1,1,1,1,1,1,1
    .text

.macro PAIR i, j, x, y          // line i in the low lane, line j in the high lane
    movl -32+4*\i(%rsp), %eax
    vmovups \i*STRIDE(%rsi,%rax,4), %\x
    movl -32+4*\j(%rsp), %eax
    vinsertf128 $1, \j*STRIDE(%rsi,%rax,4), %\y, %\y
.endm

.macro PUT off                  // store the 8 outputs at rax + off
    vmovss %xmm4, \off(%rax)
    vextractps $1, %xmm4, STRIDE+\off(%rax)
    vextractps $2, %xmm4, 2*STRIDE+\off(%rax)
    vextractps $3, %xmm4, 3*STRIDE+\off(%rax)
    vmovss %xmm5, 4*STRIDE+\off(%rax)
    vextractps $1, %xmm5, 5*STRIDE+\off(%rax)
    vextractps $2, %xmm5, 6*STRIDE+\off(%rax)
    vextractps $3, %xmm5, 7*STRIDE+\off(%rax)
.endm

    .globl fdn_avx2
    .type fdn_avx2,@function
    .p2align 5
fdn_avx2:
    movslq 236(%rdi), %r11              // n
    test %r11, %r11
    jle 9f
    mov 200(%rdi), %rsi                 // fdn
    mov 208(%rdi), %rdx                 // d
    mov 216(%rdi), %rcx                 // wl
    mov 224(%rdi), %r8                  // wr
    mov 232(%rdi), %r9d                 // write position
    xor %r10d, %r10d
    vmovups 0(%rdi), %ymm0              // len
    vmovups 32(%rdi), %ymm1             // step
    vmovups 64(%rdi), %ymm2             // lo
    vmovups 96(%rdi), %ymm3             // hf
    vbroadcastss 192(%rdi), %ymm14      // ax
    vbroadcastss 196(%rdi), %ymm15      // ad
    lea -2(%r9), %eax
    vmovd %eax, %xmm13
    vpbroadcastd %xmm13, %ymm13           // read position, +1 per frame
    .p2align 4
1:  vaddps %ymm1, %ymm0, %ymm0
    vcvttps2dq %ymm0, %ymm5
    vcvtdq2ps %ymm5, %ymm4
    vsubps %ymm4, %ymm0, %ymm4          // u = fraction
    vpsubd %ymm5, %ymm13, %ymm6
    vpaddd one(%rip), %ymm13, %ymm13
    vpand mask(%rip), %ymm6, %ymm6
    vmovdqu %ymm6, -32(%rsp)
    PAIR 0, 4, xmm5, ymm5
    PAIR 1, 5, xmm6, ymm6
    PAIR 2, 6, xmm7, ymm7
    PAIR 3, 7, xmm8, ymm8
    vunpcklps %ymm6, %ymm5, %ymm9       // transpose to e, c, p, a
    vunpckhps %ymm6, %ymm5, %ymm10
    vunpcklps %ymm8, %ymm7, %ymm11
    vunpckhps %ymm8, %ymm7, %ymm12
    vshufps $0x44, %ymm11, %ymm9, %ymm5   // e
    vshufps $0xEE, %ymm11, %ymm9, %ymm6   // c
    vshufps $0x44, %ymm12, %ymm10, %ymm7  // p
    vshufps $0xEE, %ymm12, %ymm10, %ymm8  // a
    // Hermite interpolation
    vsubps %ymm6, %ymm7, %ymm9
    vbroadcastss c3(%rip), %ymm10
    vmulps %ymm10, %ymm9, %ymm9
    vaddps %ymm5, %ymm9, %ymm9
    vsubps %ymm8, %ymm9, %ymm9          // 3(p-c) + e - a
    vaddps %ymm8, %ymm8, %ymm10
    vbroadcastss c5(%rip), %ymm11
    vfnmadd231ps %ymm11, %ymm7, %ymm10
    vbroadcastss c4(%rip), %ymm11
    vfmadd231ps %ymm11, %ymm6, %ymm10
    vsubps %ymm5, %ymm10, %ymm10
    vfmadd231ps %ymm9, %ymm4, %ymm10
    vsubps %ymm8, %ymm6, %ymm11
    vfmadd231ps %ymm10, %ymm4, %ymm11
    vbroadcastss half(%rip), %ymm12
    vmulps %ymm12, %ymm4, %ymm12
    vfmadd231ps %ymm11, %ymm12, %ymm7   // ymm7 = o
    // bass shelf, then high damping
    vsubps %ymm2, %ymm7, %ymm5
    vfmadd231ps %ymm5, %ymm14, %ymm2
    vsubps %ymm2, %ymm7, %ymm5
    vmulps 160(%rdi), %ymm5, %ymm7
    vfmadd231ps 128(%rdi), %ymm2, %ymm7
    vsubps %ymm3, %ymm7, %ymm5
    vfmadd231ps %ymm5, %ymm15, %ymm3
    // Hadamard feedback
    vshufps $0xB1, %ymm3, %ymm3, %ymm5
    vxorps alt(%rip), %ymm3, %ymm4
    vaddps %ymm4, %ymm5, %ymm4
    vshufps $0x4E, %ymm4, %ymm4, %ymm5
    vxorps two(%rip), %ymm4, %ymm4
    vaddps %ymm4, %ymm5, %ymm4
    vperm2f128 $0x01, %ymm4, %ymm4, %ymm5
    vxorps four(%rip), %ymm4, %ymm4
    vaddps %ymm4, %ymm5, %ymm4
    vmovshdup %xmm4, %xmm5              // row 1 of the mix is the left wet sum
    vmovss %xmm5, (%rcx,%r10,4)
    vmovhlps %xmm4, %xmm4, %xmm5        // row 2 is the right
    vmovss %xmm5, (%r8,%r10,4)
    vbroadcastss norm(%rip), %ymm5
    vmulps %ymm5, %ymm4, %ymm4
    vbroadcastss (%rdx,%r10,4), %ymm5
    vbroadcastss send(%rip), %ymm6
    vmulps %ymm6, %ymm5, %ymm5
    vxorps sgn(%rip), %ymm5, %ymm5
    vaddps %ymm5, %ymm4, %ymm4
    vextractf128 $1, %ymm4, %xmm5
    mov %r9d, %eax
    and $16383, %eax
    cmp $3, %eax
    lea (%rsi,%rax,4), %rax
    jae 2f
    PUT 65536                           // keep the copy of the ring's start
2:  PUT 0
    inc %r9d
    inc %r10
    cmp %r11, %r10
    jb 1b
    vmovups %ymm0, 0(%rdi)
    vmovups %ymm2, 64(%rdi)
    vmovups %ymm3, 96(%rdi)
    vzeroupper
9:  ret
    .size fdn_avx2,.-fdn_avx2
    .section .note.GNU-stack,"",@progbits
