.const N, 0b10101
.func main() -> i
    .regs i, i, i, i, i, i, i, i, d, d, d
    iconst r1, N
    iconst r2, '\x15'
    call r3, sum, r1
    iconst r4, table
    load32 r5, r4, 0
    calli r6, r5, r1, sum
    bne r3, r6, fail
    iconst r4, scratch
    store32 r6, r4, 4
    load16 r5, r4, 4
    store16 r5, r4, 8
    load16s r6, r4, 8
    store8 r6, r4, 0
    load8s r6, r4, 0
    iconst r7, numbers+8
    loadf64 r9, r7, -8
    dconst r10, 0xc004000000000000
    bne r9, r10, fail
    storef64 r10, r4, 16
    iconst r7, bytes
    load8 r8, r7, 0
    bne r6, r8, fail
    mov r5, r6
    sub r7, r6, r1
    mul r7, r7, r1
    div r7, r7, r1
    rem r7, r7, r1
    band r7, r6, r1
    bor r7, r6, r1
    bxor r7, r6, r1
    shl r7, r6, r1
    shr r7, r6, r1
    sar r7, r6, r1
    addi r7, r6, -2147483648
    muli r7, r6, -1
    andi r7, r6, 0xffffffff
    shli r7, r6, 1
    shri r7, r6, 2
    sari r7, r6, 3
    udiv r7, r6, r1
    urem r7, r6, r1
    mulh r7, r6, r1
    mulhu r7, r6, r1
    itod r9, r3
    dtoi r7, r9
    dadd r11, r9, r10
    dsub r11, r9, r10
    dmul r11, r9, r10
    ddiv r11, r9, r10
    sqrt r11, r9
    fround r11, r9
    fbits r7, r11
    fvalue r11, r7
    sin r11, r10
    cos r11, r10
    tan r11, r10
    atan r11, r10
    floor r11, r10
    ceil r11, r10
    atan2 r11, r9, r10
    pow r11, r9, r10
    fill r4, r1, r2
    move r4, r4, r2
    blt r9, r10, fail
    bge r10, r9, fail
    bltu r3, r1, fail
    bgeu r1, r3, fail
    jmp resume
fail:
    trap 2
    ; Check device operands without performing I/O.
    sys r1, 2, r3
    out r1
    halt r1
resume:
    iconst r2, context
    capture r1, r2
    beq r1, r3, done
    unwind r2, r3
done:
    ret r1
.end

.func sum(i, i) -> i
    add r1, r1, r2
    jmp @3
done: ret r1
.end

.local table
.i32 table, sum, text+2, @heap, @space, @limit
.string text, "D2; \"test\"\n"
.byte bytes, '*', 0xff, 0
.f64 numbers, -2.5e0, 0.125
.zero scratch, 32
.zero context, 528
.local context
