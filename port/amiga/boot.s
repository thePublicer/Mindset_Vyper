| Boot block: loads the program to a fixed place and starts it.  Entry: a6 = exec, a1 = the disk request.
        .text
        .ascii  "DOS\0"
        .long   0                       | checksum, filled in by disk.py
        .long   880
start:  move.l  %a1,%a4
        lea     LOAD_AT,%a1
        move.l  #TOTAL,%d0
        jsr     -204(%a6)               | AllocAbs
        tst.l   %d0
        beq.s   fail
        move.l  %a4,%a1
        move.w  #2,28(%a1)              | CMD_READ
        move.l  #LENGTH,36(%a1)
        move.l  #LOAD_AT,40(%a1)
        move.l  #1024,44(%a1)
        jsr     -456(%a6)               | DoIO
        tst.l   %d0
        bne.s   fail
        move.l  %a4,%a1
        move.w  #9,28(%a1)              | TD_MOTOR off
        clr.l   36(%a1)
        jsr     -456(%a6)
        lea     LOAD_AT,%a5
        jsr     -30(%a6)                | Supervisor: the program sets its own interrupts
fail:   move.w  #0x0f00,0xdff180        | a red screen: no memory, or a bad disk
        bra.s   fail
