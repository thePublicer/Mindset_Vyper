| For testing without a system ROM: a 256 KB ROM that copies the program to memory and starts it.  It contains no system.
        .text
        .word   0x1114                  | what every Amiga ROM starts with; as an address, the first stack
        .word   0x4ef9
        .long   start
        .globl  start
start:  move.b  #3,0xbfe201             | take the ROM away from address 0
        move.b  #2,0xbfe001
        lea     0xdff000,%a5
        move.w  #0x7fff,0x9a(%a5)
        move.w  #0x7fff,0x96(%a5)
        lea     0x7fffc,%sp
        lea     program(%pc),%a0
        lea     LOAD_AT,%a1
        move.w  #LENGTH/4-1,%d0
1:      move.l  (%a0)+,(%a1)+
        dbra    %d0,1b
        jmp     LOAD_AT
        .balign 4
program:
        .incbin "vyper.prg"
        .org    0x3fff0                 | in an interrupt the processor reads the vector's number here
        .word   24,25,26,27,28,29,30,31
