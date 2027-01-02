// 8-line delay network, SSE2. rdi = FdnArgs. Lines 0-3 and 4-7 in separate registers.
#define STRIDE 65548
    .section .rodata
    .p2align 4
alt:  .long 0,0x80000000,0,0x80000000
two:  .long 0,0,0x80000000,0x80000000
sgn:  .long 0,0x80000000,0x80000000,0
sgn2: .long 0x80000000,0x80000000,0,0x80000000
mask: .long 16383,16383,16383,16383
c3:   .float 3,3,3,3
c4:   .float 4,4,4,4
c5:   .float 5,5,5,5
half: .float 0.5,0.5,0.5,0.5
norm: .float 0.35355339,0.35355339,0.35355339,0.35355339
send: .float 0.35
    .p2align 4
one:  .long 1,1,1,1
    .text

.macro LOAD i, r
    movl -24+4*\i(%rsp), %eax
    movups (\i)*STRIDE(%rbx,%rax,4), %\r
.endm

// base = first line of this half; off = byte offset of its gains; out = result
.macro HALF base, off, len, lo, hf, out
    lea \base*STRIDE(%rsi), %rbx
    addps 32+\off(%rdi), %\len
    cvttps2dq %\len, %xmm7
    cvtdq2ps %xmm7, %xmm6
    movaps %\len, %xmm11
    subps %xmm6, %xmm11                 // u
    movdqa -64(%rsp), %xmm6
    psubd %xmm7, %xmm6
    pand mask(%rip), %xmm6
    movdqu %xmm6, -24(%rsp)
    LOAD 0, xmm6
    LOAD 1, xmm7
    LOAD 2, xmm8
    LOAD 3, xmm9
    movaps %xmm6, %xmm10
    unpcklps %xmm7, %xmm6
    unpckhps %xmm7, %xmm10
    movaps %xmm8, %xmm7
    unpcklps %xmm9, %xmm8
    unpckhps %xmm9, %xmm7
    movaps %xmm6, %xmm9
    movlhps %xmm8, %xmm6                // e
    shufps $0xEE, %xmm8, %xmm9          // c
    movaps %xmm10, %xmm8
    movlhps %xmm7, %xmm10               // p
    shufps $0xEE, %xmm7, %xmm8          // a
    movaps %xmm10, %xmm7
    subps %xmm9, %xmm7
    mulps c3(%rip), %xmm7
    addps %xmm6, %xmm7
    subps %xmm8, %xmm7                  // 3(p-c) + e - a
    mulps %xmm11, %xmm7
    movaps %xmm8, %xmm12
    addps %xmm12, %xmm12
    movaps %xmm10, %xmm13
    mulps c5(%rip), %xmm13
    subps %xmm13, %xmm12
    movaps %xmm9, %xmm13
    mulps c4(%rip), %xmm13
    addps %xmm13, %xmm12
    subps %xmm6, %xmm12
    addps %xmm12, %xmm7
    mulps %xmm11, %xmm7
    subps %xmm8, %xmm9
    addps %xmm9, %xmm7
    mulps half(%rip), %xmm11
    mulps %xmm11, %xmm7
    addps %xmm7, %xmm10                 // o
    movaps %xmm10, %xmm6
    subps %\lo, %xmm6
    mulps %xmm14, %xmm6
    addps %xmm6, %\lo
    movaps %xmm10, %xmm6
    subps %\lo, %xmm6
    mulps 160+\off(%rdi), %xmm6
    movaps %\lo, %xmm7
    mulps 128+\off(%rdi), %xmm7
    addps %xmm7, %xmm6
    subps %\hf, %xmm6
    mulps %xmm15, %xmm6
    addps %xmm6, %\hf
    movaps %\hf, %\out
.endm

.macro MIX o                            // first two Hadamard stages within a half
    pshufd $0xB1, %\o, %xmm6
    xorps alt(%rip), %\o
    addps %xmm6, %\o
    pshufd $0x4E, %\o, %xmm6
    xorps two(%rip), %\o
    addps %xmm6, %\o
.endm

.macro PUT r, base, off
    movss %\r, (\base)*STRIDE+\off(%rax)
    pshufd $0x39, %\r, %\r
    movss %\r, (\base+1)*STRIDE+\off(%rax)
    pshufd $0x39, %\r, %\r
    movss %\r, (\base+2)*STRIDE+\off(%rax)
    pshufd $0x39, %\r, %\r
    movss %\r, (\base+3)*STRIDE+\off(%rax)
    pshufd $0x39, %\r, %\r              // back in order
.endm

    .globl fdn_sse2
    .type fdn_sse2,@function
    .p2align 5
fdn_sse2:
    movslq 236(%rdi), %r11
    test %r11, %r11
    jle 9f
    push %rbx
    mov 200(%rdi), %rsi
    mov 208(%rdi), %rdx
    mov 216(%rdi), %rcx
    mov 224(%rdi), %r8
    mov 232(%rdi), %r9d
    xor %r10d, %r10d
    movaps 0(%rdi), %xmm0               // len
    movaps 16(%rdi), %xmm1
    movaps 64(%rdi), %xmm2              // lo
    movaps 80(%rdi), %xmm3
    movaps 96(%rdi), %xmm4              // hf
    movaps 112(%rdi), %xmm5
    movss 192(%rdi), %xmm14
    shufps $0, %xmm14, %xmm14
    movss 196(%rdi), %xmm15
    shufps $0, %xmm15, %xmm15
    lea -2(%r9), %eax
    movd %eax, %xmm6
    pshufd $0, %xmm6, %xmm6
    movdqa %xmm6, -64(%rsp)             // read position
    .p2align 4
1:  HALF 0, 0, xmm0, xmm2, xmm4, xmm6
    movaps %xmm6, -48(%rsp)
    HALF 4, 16, xmm1, xmm3, xmm5, xmm13
    movaps -48(%rsp), %xmm12
    movdqa -64(%rsp), %xmm6
    paddd one(%rip), %xmm6
    movdqa %xmm6, -64(%rsp)
    MIX xmm12
    MIX xmm13
    movaps %xmm12, %xmm6
    addps %xmm13, %xmm12
    subps %xmm13, %xmm6
    movaps %xmm6, %xmm13
    pshufd $0x55, %xmm12, %xmm6         // row 1 of the mix is the left wet sum
    movss %xmm6, (%rcx,%r10,4)
    movhlps %xmm12, %xmm6               // row 2 is the right
    movss %xmm6, (%r8,%r10,4)
    mulps norm(%rip), %xmm12
    mulps norm(%rip), %xmm13
    movss (%rdx,%r10,4), %xmm6
    mulss send(%rip), %xmm6
    shufps $0, %xmm6, %xmm6
    movaps %xmm6, %xmm7
    xorps sgn(%rip), %xmm6
    xorps sgn2(%rip), %xmm7
    addps %xmm6, %xmm12
    addps %xmm7, %xmm13
    mov %r9d, %eax
    and $16383, %eax
    cmp $3, %eax
    lea (%rsi,%rax,4), %rax
    jae 2f
    PUT xmm12, 0, 65536
    PUT xmm13, 4, 65536
2:  PUT xmm12, 0, 0
    PUT xmm13, 4, 0
    inc %r9d
    inc %r10
    cmp %r11, %r10
    jb 1b
    movaps %xmm0, 0(%rdi)
    movaps %xmm1, 16(%rdi)
    movaps %xmm2, 64(%rdi)
    movaps %xmm3, 80(%rdi)
    movaps %xmm4, 96(%rdi)
    movaps %xmm5, 112(%rdi)
    pop %rbx
9:  ret
    .size fdn_sse2,.-fdn_sse2
    .section .note.GNU-stack,"",@progbits
