    .section .rodata
.Lrx_fmt:
    .asciz "%d"
.Lrx_fmtln:
    .asciz "%d\n"

    .text
    .globl get_i32
get_i32:
    addi sp, sp, -16
    sw ra, 12(sp)

    lui a0, %hi(.Lrx_fmt)
    addi a0, a0, %lo(.Lrx_fmt)
    addi a1, sp, 8
    call scanf

    lw a0, 8(sp)
    lw ra, 12(sp)
    addi sp, sp, 16
    ret


    .globl print_i32
print_i32:
    addi a1, a0, 0
    lui a0, %hi(.Lrx_fmt)
    addi a0, a0, %lo(.Lrx_fmt)
    j .Lrx_print


    .globl println_i32
println_i32:
    addi a1, a0, 0
    lui a0, %hi(.Lrx_fmtln)
    addi a0, a0, %lo(.Lrx_fmtln)

.Lrx_print:
    addi sp, sp, -16
    sw ra, 12(sp)
    call printf
    lw ra, 12(sp)
    addi sp, sp, 16
    ret


    .globl __rx_alloc
__rx_alloc:
    addi sp, sp, -16
    sw ra, 12(sp)
    call malloc
    lw ra, 12(sp)
    addi sp, sp, 16
    ret