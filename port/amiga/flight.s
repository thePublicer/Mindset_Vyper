| Vyper on an Amiga 500: a speed test.  It flies over one sector as the game does, with no enemies and no sound, then lets you steer.
| The sector, the flight and the sum of every picture come from your own disk (capture.c); this file holds no game data.
|
| Both bit planes are interleaved: a line is 40 bytes of plane 0, then 40 of plane 1.
        .equ    LINE,80
        .equ    BOXES,198
        .equ    BOX,32
        .equ    VIEW,150                | lines of flight; the panel is below
| custom chips, from a5
        .equ    DMACONR,0x002
        .equ    VPOSR,0x004
        .equ    JOY1DAT,0x00c
        .equ    INTREQR,0x01e
        .equ    BLTCON0,0x040
        .equ    BLTAFWM,0x044
        .equ    BLTCPT,0x048
        .equ    BLTDPT,0x054
        .equ    BLTSIZE,0x058
        .equ    BLTCMOD,0x060
        .equ    BLTDMOD,0x066
        .equ    BLTBDAT,0x072
        .equ    BLTADAT,0x074
        .equ    COP1LC,0x080
        .equ    COPJMP1,0x088
        .equ    DMACON,0x096
        .equ    INTENA,0x09a
        .equ    INTREQ,0x09c
| a box: z.w, skip.w, left.l, right.l, bottom.w, height.w, front pattern 2.w, side pattern 2.w, 8 bytes spare
        .equ    Z,0
        .equ    SKIP,2
        .equ    LEFT,4
        .equ    RIGHT,8
        .equ    BOTTOM,12
        .equ    HEIGHT,14
        .equ    FRONT,16
        .equ    SIDE,20

        .macro  blitwait
0:      btst    #6,DMACONR(%a5)
        bne.s   0b
        .endm

        .text
        .globl  _start
_start: lea     0xdff000,%a5
        move.w  #0x7fff,INTENA(%a5)
        move.w  #0x7fff,INTREQ(%a5)
        move.w  #0x7fff,DMACON(%a5)
        lea     bss,%a0
        move.l  #(bss_end-bss)/4-1,%d0
1:      clr.l   (%a0)+
        subq.l  #1,%d0
        bpl.s   1b
        bsr     tables
        bsr     display
        move.b  #0xff,0xbfd400          | timer A of the second CIA runs free, timer B counts its turns
        move.b  #0xff,0xbfd500
        move.b  #0xff,0xbfd600
        move.b  #0xff,0xbfd700
        move.b  #0x11,0xbfde00
        move.b  #0x51,0xbfdf00
        move.w  #0xffff,BLTADAT(%a5)
        clr.w   BLTCON0+2(%a5)

| ---- the recorded flight, as fast as it goes ----
        lea     track,%a4
test:   move.l  %a4,-(%sp)
        bsr     clock
        move.l  %d0,-(%sp)
        move.w  (%a4)+,speed
        move.w  (%a4)+,%d0
        ext.l   %d0
        add.l   %d0,x_ofs
        move.w  (%a4)+,%d0
        add.w   %d0,y_ofs
        bsr     picture
        blitwait
        bsr     clock
        sub.l   (%sp)+,%d0
        neg.l   %d0                     | the timers count down
        add.l   %d0,ticks
        cmp.l   slowest,%d0
        bls.s   1f
        move.l  %d0,slowest
        move.w  number,slow_one
1:      cmp.l   #70938,%d0              | a tenth of a second, PAL
        bls.s   1f
        addq.w  #1,late
1:      move.l  back,%a0                | the sum of what was drawn
        moveq   #0,%d0
        move.w  #VIEW*LINE/4-1,%d1
1:      rol.l   #1,%d0
        add.l   (%a0)+,%d0
        dbra    %d1,1b
        move.w  number,%d1
        lsl.w   #2,%d1
        lea     sums,%a0
        cmp.l   (%a0,%d1.w),%d0
        beq.s   1f
        addq.w  #1,wrong
        tst.w   first_wrong
        bne.s   1f
        move.w  number,first_wrong
1:      bsr     swap
        move.l  (%sp)+,%a4
        addq.l  #8,%a4
        addq.w  #1,number
        move.w  number,%d0
        cmp.w   count,%d0
        blt     test

| ---- the results, over the last picture ----
        move.l  front,%a3
        lea     line1,%a0
        bsr     print
        lea     line2,%a0
        bsr     print
        move.w  count,%d0
        bsr     decimal
        lea     line2b,%a0
        bsr     print
        move.w  wrong,%d0
        bsr     decimal
        tst.w   wrong
        beq.s   1f
        lea     line2c,%a0
        bsr     print
        move.w  first_wrong,%d0
        bsr     decimal
1:      lea     line3,%a0
        bsr     print
        move.l  ticks,%d0
        lsr.l   #1,%d0
        divu    count,%d0
        bsr     half_millis
        lea     line4,%a0
        bsr     print
        move.l  slowest,%d0
        lsr.l   #1,%d0
        bsr     half_millis
        lea     line4b,%a0
        bsr     print
        move.w  slow_one,%d0
        bsr     decimal
        lea     line5,%a0
        bsr     print
        move.w  late,%d0
        bsr     decimal
        lea     line6,%a0
        bsr     print
1:      bsr     vblank
        bsr     fire
        bne.s   1b

| ---- your turn: about ten pictures a second, like the Mindset ----
        move.w  track+8,speed
fly:    clr.w   fields
        bsr     controls
        bsr     picture
        blitwait
        bsr     swap
1:      bsr     vblank
        addq.w  #1,fields
        cmp.w   #5,fields
        blt.s   1b
        bra.s   fly

| Z of the blitter's flag, vertical blank and buttons
vblank: move.w  #0x0020,INTREQ(%a5)
1:      btst    #5,INTREQR+1(%a5)
        beq.s   1b
        rts
fire:   btst    #6,0xbfe001             | mouse, then stick; Z set when pressed
        beq.s   1f
        btst    #7,0xbfe001
1:      rts

| time in d0: 709379 a second on a PAL Amiga, counting down
clock:  move.b  0xbfd600,%d1
        move.b  0xbfd500,%d2
        move.b  0xbfd400,%d3
        cmp.b   0xbfd500,%d2
        bne.s   clock
        cmp.b   0xbfd600,%d1
        bne.s   clock
        moveq   #0,%d0
        move.b  %d1,%d0
        lsl.l   #8,%d0
        move.b  %d2,%d0
        lsl.l   #8,%d0
        move.b  %d3,%d0
        rts

swap:   move.l  back,%d0
        move.l  front,back
        move.l  %d0,front
        lea     cop_planes,%a0
        move.w  %d0,6(%a0)
        swap    %d0
        move.w  %d0,2(%a0)
        swap    %d0
        add.l   #40,%d0
        move.w  %d0,14(%a0)
        swap    %d0
        move.w  %d0,10(%a0)
        rts

| ---- one picture ----
picture:
        move.l  back,%a4
| sky and ground.  They cover whole words, so the blitter needs no old picture, only D.
        moveq   #0,%d0
        move.w  boxes+BOTTOM,%d0
        add.w   y_ofs,%d0
        ext.l   %d0
        divs    #1000,%d0
        neg.w   %d0
        add.w   #90,%d0                 | the horizon
        move.w  %d0,%d4
        moveq   #-1,%d1
        move.l  %d1,BLTAFWM(%a5)
        move.w  #0x01cc,BLTCON0(%a5)
        move.w  #40,BLTDMOD(%a5)
        lea     sky,%a0
        move.l  %a4,%a1
        move.w  %d0,%d2
        bsr     band
        lea     ground,%a0
        move.w  %d4,%d0
        mulu    #LINE,%d0
        lea     (%a4,%d0.l),%a1
        move.w  #VIEW,%d2
        sub.w   %d4,%d2
        bsr     band

| Bring the boxes closer.  z wraps at 1000, so the city repeats; the first box to wrap is now the farthest.
        lea     boxes,%a0
        move.w  speed,%d0
        moveq   #1,%d2
        moveq   #BOX,%d3
        moveq   #0,%d5
        move.w  #BOXES-1,%d7
1:      move.w  (%a0),%d1
        sub.w   %d0,%d1
        cmp.w   %d2,%d1
        ble.s   3f
2:      move.w  %d1,(%a0)
        add.w   %d3,%a0
        dbra    %d7,1b
        bra.s   4f
3:      add.w   #1000,%d1
        tst.w   %d5
        bne.s   2b
        moveq   #1,%d5
        move.w  #BOXES-1,%d6
        sub.w   %d7,%d6
        move.w  %d6,near
        bra.s   2b
4:
| the ten lines on the ground
        blitwait
        lea     ground_z,%a0
        move.w  boxes+BOTTOM,%d4
        add.w   y_ofs,%d4
        ext.l   %d4
        lea     rows,%a2
        movem.w line_colour,%d2/%d3
        move.w  %d2,%d1
        swap    %d2
        move.w  %d1,%d2
        move.w  %d3,%d1
        swap    %d3
        move.w  %d1,%d3
        moveq   #9,%d7
1:      move.w  (%a0),%d1
        sub.w   %d0,%d1
        cmp.w   #1,%d1
        bgt.s   2f
        add.w   #1000,%d1
2:      move.w  %d1,(%a0)+
        move.l  %d4,%d5
        divs    %d1,%d5
        bvs.s   3f
        neg.w   %d5
        cmp.w   #VIEW-90,%d5
        bge.s   3f
        tst.w   %d5
        blt.s   3f
        add.w   #90,%d5
        add.w   %d5,%d5
        move.w  (%a2,%d5.w),%d5
        lea     (%a4,%d5.w),%a1
        .rept   10
        move.l  %d2,(%a1)+
        .endr
        .rept   10
        move.l  %d3,(%a1)+
        .endr
3:      dbra    %d7,1b

| ---- the boxes, far to near ----
| screen x = 160 + x/z, screen y = 90 - y/z.  Most boxes off the sides are found with a comparison and need no division.
        move.w  near,%d0
        move.w  #BOXES,%d7
        sub.w   %d0,%d7
        lsl.w   #5,%d0
        lea     boxes,%a0
        add.w   %d0,%a0
        lea     reciprocal,%a1
        lea     z160,%a2
        move.l  x_ofs,%a3
        bsr.s   run                     | from the farthest to the end of the ring
        lea     boxes,%a0
        move.w  near,%d7
        beq.s   1f
        bsr.s   run                     | and round to the nearest
1:      rts

band:   tst.w   %d2                     | d2 lines at a1 in the two patterns at a0
        ble.s   1f
        lsl.w   #6,%d2
        add.w   #20,%d2
        moveq   #1,%d3
2:      blitwait
        move.w  (%a0)+,BLTBDAT(%a5)
        move.l  %a1,BLTDPT(%a5)
        move.w  %d2,BLTSIZE(%a5)
        lea     40(%a1),%a1
        dbra    %d3,2b
1:      rts

run:    subq.w  #1,%d7
        move.w  %d7,-(%sp)
box:    tst.w   SKIP(%a0)
        bne     next
        move.w  (%a0),%d7
        move.w  %d7,%d2
        add.w   %d2,%d2
        move.w  (%a1,%d2.w),%d3         | 65535/z
        add.w   %d2,%d2
        move.l  (%a2,%d2.w),%d4         | 160 z
        move.l  LEFT(%a0),%d0
        add.l   %a3,%d0
        cmp.l   %d4,%d0
        bge     next                    | off the right side
        move.l  RIGHT(%a0),%d1
        add.l   %a3,%d1
        move.l  %d1,%d5
        add.l   %d4,%d5
        ble     next                    | off the left side
        move.w  BOTTOM(%a0),%d5
        add.w   y_ofs,%d5
        muls    %d3,%d5
        swap    %d5
        neg.w   %d5
        add.w   #90,%d5                 | lower edge
        move.w  HEIGHT(%a0),%d6
        muls    %d3,%d6
        swap    %d6
        tst.w   %d6                     | swap's own flags are about all 32 bits
        ble     next                    | no height
        neg.w   %d6
        add.w   %d5,%d6                 | upper edge
        cmp.w   #VIEW,%d5
        ble.s   1f
        move.w  #VIEW,%d5
1:      tst.w   %d6
        bge.s   1f
        moveq   #0,%d6
1:      sub.w   %d6,%d5                 | lines
        ble     next
        cmp.l   %d4,%d1
        bge.s   1f
        divs    %d7,%d1
        add.w   #160,%d1
        bra.s   2f
1:      move.w  #320,%d1
2:      add.l   %d0,%d4
        bgt.s   1f
        moveq   #0,%d0
        bra.s   2f
1:      divs    %d7,%d0
        add.w   #160,%d0
2:      cmp.w   %d0,%d1
        ble     next                    | no width
        lea     FRONT(%a0),%a6          | the stripes depend on where the box begins
        btst    #0,%d0
        beq.s   1f
        addq.l  #4,%a6
1:
| d0 left, d1 right (not in the box), d6 top, d5 lines, a6 pattern: into blitter values
        add.w   %d6,%d6
        lea     rows,%a4
        move.w  (%a4,%d6.w),%d6
        ext.l   %d6
        add.l   back,%d6
        subq.w  #1,%d1
        moveq   #15,%d2
        and.w   %d0,%d2
        add.w   %d2,%d2
        lea     left_mask,%a4
        move.w  (%a4,%d2.w),%d3
        swap    %d3
        moveq   #15,%d2
        and.w   %d1,%d2
        add.w   %d2,%d2
        move.w  right_mask-left_mask(%a4,%d2.w),%d3
        lsr.w   #4,%d0
        lsr.w   #4,%d1
        sub.w   %d0,%d1
        addq.w  #1,%d1                  | words
        add.w   %d0,%d0
        ext.l   %d0
        add.l   %d0,%d6
        lsl.w   #6,%d5
        moveq   #LINE,%d4
        sub.w   %d1,%d4
        sub.w   %d1,%d4                 | modulo
        move.l  (%a6),%d2
        move.w  %d2,%d0
        swap    %d2
        cmp.w   %d0,%d2
        bne.s   two
| both planes alike: one blit, over twice the lines
        add.w   %d5,%d5
        add.w   %d1,%d5
        sub.w   #40,%d4
        blitwait
        move.w  #0x03ca,BLTCON0(%a5)
        move.l  %d3,BLTAFWM(%a5)
        move.w  %d2,BLTBDAT(%a5)
        move.w  %d4,BLTCMOD(%a5)
        move.w  %d4,BLTDMOD(%a5)
        move.l  %d6,BLTCPT(%a5)
        move.l  %d6,BLTDPT(%a5)
        move.w  %d5,BLTSIZE(%a5)
        bra.s   next
two:    add.w   %d1,%d5
        blitwait
        move.w  #0x03ca,BLTCON0(%a5)
        move.l  %d3,BLTAFWM(%a5)
        move.w  %d2,BLTBDAT(%a5)
        move.w  %d4,BLTCMOD(%a5)
        move.w  %d4,BLTDMOD(%a5)
        move.l  %d6,BLTCPT(%a5)
        move.l  %d6,BLTDPT(%a5)
        move.w  %d5,BLTSIZE(%a5)
        moveq   #40,%d1
        add.l   %d1,%d6
        blitwait
        move.w  %d0,BLTBDAT(%a5)
        move.l  %d6,BLTCPT(%a5)
        move.l  %d6,BLTDPT(%a5)
        move.w  %d5,BLTSIZE(%a5)
next:   lea     BOX(%a0),%a0
        subq.w  #1,(%sp)
        bpl     box
        addq.l  #2,%sp
        rts

| ---- steering: the game's ramps, without its crashes ----
controls:
        move.w  JOY1DAT(%a5),%d0
        moveq   #0,%d1                  | -1 left, 1 right
        moveq   #0,%d2                  | -1 forward, 1 back
        btst    #1,%d0
        beq.s   1f
        moveq   #1,%d1
1:      btst    #9,%d0
        beq.s   1f
        moveq   #-1,%d1
1:      move.w  %d0,%d3
        lsr.w   #1,%d3
        eor.w   %d0,%d3
        btst    #0,%d3
        beq.s   1f
        moveq   #1,%d2
1:      btst    #8,%d3
        beq.s   1f
        moveq   #-1,%d2
1:      move.w  %d2,-(%sp)
        lea     steer,%a0
        lea     steer_steps,%a1
        bsr.s   ramp
        ext.l   %d0
        add.l   x_ofs,%d0
        move.l  boxes+189*BOX+RIGHT,%d1 | the walls at the sides of the city
        add.l   %d0,%d1
        cmp.l   #-0x800,%d1
        ble.s   1f
        move.l  boxes+190*BOX+LEFT,%d1
        add.l   %d0,%d1
        cmp.l   #0x800,%d1
        bgt.s   1f
        move.l  %d0,x_ofs
1:      move.w  (%sp)+,%d1
        lea     climb,%a0
        lea     climb_steps,%a1
        bsr.s   ramp
        add.w   y_ofs,%d0
        move.w  boxes+BOTTOM,%d1
        add.w   %d0,%d1
        cmp.w   #-256,%d1
        bgt.s   1f
        cmp.w   #-20000,%d1
        blt.s   1f
        move.w  %d0,y_ofs
1:      rts
| a0: direction.w, step.w; a1: eight steps, the fourth 0; d1 stick.  Movement in d0, against the stick, as the world moves.
ramp:   move.w  2(%a0),%d2
        tst.w   %d1
        bne.s   2f
        move.w  (%a0),%d1
        cmp.w   #3,%d2
        beq.s   5f
        blt.s   4f
        subq.w  #1,%d2
        bra.s   5f
2:      move.w  %d1,%d0
        add.w   (%a0),%d0
        bne.s   4f
        cmp.w   #7,%d2                  | the other way now
        bne.s   3f
        moveq   #0,%d2
        bra.s   5f
3:      neg.w   %d2
        addq.w  #6,%d2
        bpl.s   5f
        moveq   #0,%d2
        bra.s   5f
4:      cmp.w   #7,%d2
        beq.s   5f
        addq.w  #1,%d2
5:      move.w  %d1,(%a0)
        move.w  %d2,2(%a0)
        moveq   #0,%d0
        tst.w   %d1
        beq.s   6f
        add.w   %d2,%d2
        move.w  (%a1,%d2.w),%d0
        tst.w   %d1
        bmi.s   6f
        neg.w   %d0
6:      rts

| ---- setting up ----
tables: lea     z160,%a0
        moveq   #0,%d0
        move.w  #1001,%d1
1:      move.l  %d0,(%a0)+
        add.l   #160,%d0
        dbra    %d1,1b
        lea     rows,%a0
        moveq   #0,%d0
        move.w  #199,%d1
1:      move.w  %d0,(%a0)+
        add.w   #LINE,%d0
        dbra    %d1,1b
        lea     left_mask,%a0
        moveq   #-1,%d0
        moveq   #15,%d1
1:      move.w  %d0,(%a0)+
        lsr.w   #1,%d0
        dbra    %d1,1b
        move.w  #0x8000,%d0
        moveq   #15,%d1
1:      move.w  %d0,(%a0)+              | right_mask follows left_mask
        asr.w   #1,%d0
        dbra    %d1,1b
        move.l  #page1,back
        move.l  #page2,front
        lea     panel,%a0
        lea     page1+VIEW*LINE,%a1
        lea     page2+VIEW*LINE,%a2
        move.w  #50*LINE/4-1,%d1
1:      move.l  (%a0),(%a1)+
        move.l  (%a0)+,(%a2)+
        dbra    %d1,1b
        move.w  #3,steer+2
        move.w  #3,climb+2
        rts

display:
        lea     cop_colours+2,%a0
        lea     colours,%a1
        moveq   #3,%d0
1:      move.w  (%a1)+,(%a0)
        addq.l  #4,%a0
        dbra    %d0,1b
        bsr     swap
        bsr     vblank
        move.l  #copper,COP1LC(%a5)
        move.w  %d0,COPJMP1(%a5)
        move.w  #0x83c0,DMACON(%a5)     | copper, bit planes, blitter
        rts

| ---- text ----
print:  move.b  (%a0)+,%d0              | a line starts with its row; text goes on at a3
        beq.s   3f
        cmp.b   #10,%d0
        bne.s   1f
        moveq   #0,%d0
        move.b  (%a0)+,%d0
        mulu    #LINE,%d0
        add.l   front,%d0
        move.l  %d0,%a3
        bra.s   print
1:      bsr.s   letter
        bra.s   print
3:      rts
letter: move.l  %a0,-(%sp)
        and.w   #0xff,%d0
        sub.w   #32,%d0
        lsl.w   #3,%d0
        lea     font,%a0
        add.w   %d0,%a0
        move.l  %a3,%a1
        moveq   #7,%d0
1:      move.b  (%a0),(%a1)
        move.b  (%a0)+,40(%a1)
        lea     LINE(%a1),%a1
        dbra    %d0,1b
        addq.l  #1,%a3
        move.l  (%sp)+,%a0
        rts
decimal:                                | d0.w
        and.l   #0xffff,%d0
        divu    #10,%d0
        move.l  %d0,-(%sp)
        tst.w   %d0
        beq.s   1f
        bsr.s   decimal
1:      move.l  (%sp)+,%d0
        swap    %d0
        add.w   #48,%d0
        bra.s   letter
half_millis:                            | d0.w, half the ticks: a tenth of a millisecond is 35.47 of them
        mulu    #100,%d0
        divu    #3547,%d0
        and.l   #0xffff,%d0
        divu    #10,%d0
        move.l  %d0,-(%sp)
        bsr.s   decimal
        moveq   #46,%d0
        bsr     letter
        move.l  (%sp)+,%d0
        swap    %d0
        bra.s   decimal

line1:  .ascii  "\n\004VYPER: AMIGA 500 SPEED TEST\0"
line2:  .ascii  "\n\020PICTURES \0"
line2b: .ascii  "   WRONG \0"
line2c: .ascii  "   FIRST \0"
line3:  .ascii  "\n\032AVERAGE \0"
line4:  .ascii  " MS\n\044SLOWEST \0"
line4b: .ascii  " MS, PICTURE \0"
line5:  .ascii  "\n\056OVER 100 MS: \0"
line6:  .ascii  "\n\074PRESS FIRE TO FLY\0"
        .even
        .data
copper: .word   0x008e,0x2c81,0x0090,0xf4c1,0x0092,0x0038,0x0094,0x00d0
        .word   0x0100,0x2200,0x0102,0x0000,0x0104,0x0000,0x0108,40,0x010a,40
cop_colours:
        .word   0x0180,0,0x0182,0,0x0184,0,0x0186,0
cop_planes:
        .word   0x00e0,0,0x00e2,0,0x00e4,0,0x00e6,0
        .word   0xffff,0xfffe
        .even
| ---- flight.bin, made by capture.c from your disk ----
count:  .incbin "flight.bin"
        .equ    near,count+2
        .equ    colours,count+4
        .equ    ground,count+12
        .equ    sky,count+16
        .equ    line_colour,count+20
        .equ    ground_z,count+24
        .equ    steer_steps,count+44
        .equ    climb_steps,count+60
        .equ    reciprocal,count+76
        .equ    boxes,count+2080
        .equ    track,count+8416
        .equ    sums,count+10016
        .equ    font,count+10816
        .equ    panel,count+11328
        .bss
        .even
bss:
page1:  .space  200*LINE
page2:  .space  200*LINE
back:   .space  4
front:  .space  4
x_ofs:  .space  4
ticks:  .space  4
slowest: .space 4
z160:   .space  1002*4
rows:   .space  400
left_mask: .space 32
right_mask: .space 32
steer:  .space  4
climb:  .space  4
y_ofs:  .space  2
speed:  .space  2
number: .space  2
wrong:  .space  2
first_wrong: .space 2
slow_one: .space 2
late:   .space  2
fields: .space  2
        .balign 4
bss_end:
        .globl  bss_end
