# masm.inc - reproduce the instruction encodings chosen by the original 1984
# assembler, so that the rebuilt binary is byte-identical.
#
#   op.r  dst, src   register,register ALU/mov in the "load" direction
#                    (opcode bit 1 set).  Modern assemblers use the other one.
#   op.w  dst, imm   16-bit immediate kept as a full word although it would
#                    fit in a sign-extended byte.
# The meaning is exactly that of the plain instruction.
r_ax=0; r_cx=1; r_dx=2; r_bx=3; r_sp=4; r_bp=5; r_si=6; r_di=7
r_al=0; r_cl=1; r_dl=2; r_bl=3; r_ah=4; r_ch=5; r_dh=6; r_bh=7
w_ax=1; w_cx=1; w_dx=1; w_bx=1; w_sp=1; w_bp=1; w_si=1; w_di=1
w_al=0; w_cl=0; w_dl=0; w_bl=0; w_ah=0; w_ch=0; w_dh=0; w_bh=0
.macro  DEFALU name, n
.macro  \name\().r d, s
        .byte   (\n*8+2)|w_\d, 0xc0|(r_\d*8)|r_\s
.endm
.macro  \name\().w d, i
        .ifc    \d,ax
        .byte   \n*8+5
        .else
        .byte   0x81, 0xc0|(\n*8)|r_\d
        .endif
        .word   \i
.endm
.macro  \name\().mw m, i                 # op word ptr [m], imm16
        .byte   0x81, 0x06|(\n*8)
        .word   \m, \i
.endm
.endm
        DEFALU  add, 0
        DEFALU  or,  1
        DEFALU  adc, 2
        DEFALU  sbb, 3
        DEFALU  and, 4
        DEFALU  sub, 5
        DEFALU  xor, 6
        DEFALU  cmp, 7
.macro  mov.r d, s
        .byte   0x8a|w_\d, 0xc0|(r_\d*8)|r_\s
.endm
.macro  jmp.n target                     # near jump where a short one would do
        .byte   0xe9
        .word   \target - . - 2
.endm
.macro  retn                             # near return (16-bit)
        .byte   0xc3
.endm
.macro  retfar                           # far return (16-bit)
        .byte   0xcb
.endm
.macro  ljmp16 seg, ofs                  # jmp far seg:ofs
        .byte   0xea
        .word   \ofs, \seg
.endm
.macro  calln target                     # near call (16-bit displacement)
        .byte   0xe8
        .word   \target - . - 2
.endm
