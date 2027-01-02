# setjmp and longjmp that begin with the same four instructions as the game's library
    .globl guest_setjmp
    .type guest_setjmp,@function
guest_setjmp:
    addi 3,3,15
    rldicr 3,3,0,59
    std 1,0(3)
    std 2,8(3)
    .irp n,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    std \n,(\n-11)*8(3)
    stfd \n,(\n+9)*8(3)
    .endr
    mflr 0
    std 0,336(3)
    mfcr 0
    std 0,344(3)
    li 3,0
    blr
    .globl guest_longjmp
    .type guest_longjmp,@function
guest_longjmp:
    addi 3,3,15
    rldicr 3,3,0,59
    ld 1,0(3)
    ld 2,8(3)
    .irp n,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    ld \n,(\n-11)*8(3)
    lfd \n,(\n+9)*8(3)
    .endr
    ld 0,336(3)
    mtlr 0
    ld 0,344(3)
    mtcrf 255,0
    mr 3,4
    blr
# int guest_far(buffer, value): marks its place over the stub that the linker puts between two TOCs, jumps back to it with the value and returns that
    .globl guest_far
    .type guest_far,@function
guest_far:
    mflr 0
    std 0,16(1)
    std 30,-16(1)
    std 31,-8(1)
    stdu 1,-144(1)
    mr 31,3
    mr 30,4
    bl far_setjmp
    ld 2,40(1)
    cmpwi 3,0
    bne 1f
    mr 3,31
    mr 4,30
    li 30,0
    bl guest_longjmp
    nop
1:  add 3,3,30
    addi 1,1,144
    ld 31,-8(1)
    ld 30,-16(1)
    ld 0,16(1)
    mtlr 0
    blr
    .type far_setjmp,@function
far_setjmp:
    std 2,40(1)
    addis 2,2,1
    addi 2,2,-116
    b guest_setjmp

# u64 guest_odd(a, b): hands values over in registers in which no C compiler does: the fields of the condition register, the carry, r0, r11, r12, the counter, f0, v0, v1. prog.c has the same in C
    .globl guest_odd
    .type guest_odd,@function
guest_odd:
    mflr 0
    std 0,16(1)
    std 29,-24(1)
    std 30,-16(1)
    std 31,-8(1)
    stdu 1,-208(1)
    mr 30,3
    mr 31,4
# what a function leaves in them is read after it: no C function does that, a compiler's own helpers do
    bl odd_hands_back
    cmpdi 5,30,0
    add 29,30,31
    adde 29,29,30
    blt 0,1f
    addi 29,29,3
1:  bng 6,2f
    xori 29,29,0x55
2:  add 29,29,0
    add 29,29,11
    add 29,29,12
    mfctr 5
    xor 29,29,5
    addi 6,1,128
    stvx 0,0,6
    ld 5,128(1)
    add 29,29,5
    stvx 1,0,6
    ld 5,136(1)
    xor 29,29,5
    stfd 0,128(1)
    ld 5,128(1)
    add 29,29,5
# what it reads before it writes them, behind one that only hands them on and ends with a jump
    xori 0,30,1
    xori 11,31,2
    or 12,30,31
    mtctr 31
    cmpw 5,30,31
    cmpd 1,30,31
    bl odd_over
    mulli 29,29,31
    add 29,29,3
# the same through a pointer
    addis 5,2,odd_places@toc@ha
    addi 5,5,odd_places@toc@l
    ld 5,0(5)
    mtctr 5
    addi 11,31,5
    mr 3,30
    bctrl
    mulli 29,29,31
    add 29,29,3
# through a function that only calls another one and sets nothing for it
    addi 11,30,9
    mr 3,31
    bl odd_hands_on
    mulli 29,29,31
    add 29,29,3
# a loop on the counter around a call that leaves it alone
    andi. 5,30,7
    addi 5,5,1
    mtctr 5
    li 6,0
3:  bl odd_turns
    bdnz 3b
# ends with a jump through a pointer, and that function reads r11
    mr 3,30
    mr 4,31
    bl odd_jumps
    mulli 29,29,31
    add 29,29,3
# a bit set before a call and read after it, out of a copy of the whole register
    andi. 5,30,1
    bl odd_nothing
    mfcr 5
    rlwinm 5,5,3,31,31
    mulli 29,29,31
    mulli 5,5,101
    addi 5,5,101
    add 3,29,5
    addi 1,1,208
    ld 0,16(1)
    ld 29,-24(1)
    ld 30,-16(1)
    ld 31,-8(1)
    mtlr 0
    blr
    .type odd_hands_back,@function
odd_hands_back:
    b odd_gives
    .type odd_hands_on,@function
odd_hands_on:
    mflr 0
    std 0,16(1)
    stdu 1,-112(1)
    bl odd_chain
    addi 1,1,112
    ld 0,16(1)
    mtlr 0
    blr
    .type odd_gives,@function
odd_gives:
    xori 5,3,0x5A5A
    stw 5,-32(1)
    stw 5,-28(1)
    stw 5,-24(1)
    stw 5,-20(1)
    addi 6,1,-32
    lvx 0,0,6
    vor 1,0,0
    std 4,-40(1)
    lfd 0,-40(1)
    xor 0,3,4
    addi 11,3,7
    addi 12,4,9
    xor 11,11,12
    and 12,3,4
    mtctr 3
    cmpd 0,3,4
    cmpld 6,3,4
    addc 5,3,4
    blr
    .type odd_over,@function
odd_over:
    beq 1,odd_takes_two
    b odd_takes
    .type odd_takes,@function
odd_takes:
    li 5,0
    bng 1,6f
    li 5,7
6:  mulli 11,11,3
    add 3,0,11
    add 3,3,5
    add 3,3,12
4:  li 4,11
    blt 5,5f
    li 4,22
5:  add 3,3,4
    mfctr 4
    xor 3,3,4
    blr
    .type odd_takes_two,@function
odd_takes_two:
    subf 3,11,0
    b 4b
    .type odd_chain,@function
odd_chain:
    add 11,11,11
    add 3,3,11
    blr
    .type odd_chain_two,@function
odd_chain_two:
    xor 3,3,11
    blr
    .type odd_turns,@function
odd_turns:
    rotldi 29,29,1
    add 29,29,6
    addi 6,6,1
    blr
    .type odd_jumps,@function
odd_jumps:
    addis 5,2,odd_places@toc@ha
    addi 5,5,odd_places@toc@l
    ld 5,8(5)
    mtctr 5
    mulli 11,4,5
    bctr
    .type odd_nothing,@function
odd_nothing:
    nop
    blr
    .section .data.rel.ro,"aw"
    .balign 8
odd_places:
    .quad odd_chain
    .quad odd_chain_two
