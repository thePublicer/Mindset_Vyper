| Vyper on an Amiga 500: a battle over one sector, repeated from a recording and timed, and then yours to fly.
| This is the hand-written half: start, test, scenery, and the Mindset's graphics calls on the blitter.  It holds no game data.
| The other half is the game's own flight code, turned into 68000 code by translate.py from your disk (game68.s).
|
| A page is 200 lines of two interleaved bit planes.  Each line of a plane is 44 bytes: the 40 you see, and a word on either side for what
| sticks out, so nothing has to be cut to the pixel.
        .equ    ROW,44                  | bytes from plane to plane
        .equ    LINE,88                 | and from line to line
        .equ    PAGE,200*LINE
        .equ    BOXES,198
        .equ    VIEW,150
        .equ    CACHE,0x20000           | bytes for sprites in Amiga form
| custom chips, from a6
        .equ    DMACONR,0x002
        .equ    JOY1DAT,0x00c
        .equ    INTREQR,0x01e
        .equ    BLTCON0,0x040
        .equ    BLTCON1,0x042
        .equ    BLTAFWM,0x044
        .equ    BLTCPT,0x048
        .equ    BLTBPT,0x04c
        .equ    BLTAPT,0x050
        .equ    BLTDPT,0x054
        .equ    BLTSIZE,0x058
        .equ    BLTCMOD,0x060
        .equ    BLTBMOD,0x062
        .equ    BLTAMOD,0x064
        .equ    BLTDMOD,0x066
        .equ    BLTBDAT,0x072
        .equ    BLTADAT,0x074
        .equ    COP1LC,0x080
        .equ    COPJMP1,0x088
        .equ    DMACON,0x096
        .equ    INTENA,0x09a
        .equ    INTREQ,0x09c
        .equ    ADKCON,0x09e
        .equ    AUD0,0x0a0              | address, length, period, volume; 16 bytes on, the next channel
| sound: BLOCKS stretches of 32 samples a time
        .equ    BLOCKS,5
        .equ    HOLD_LINE,72            | where "paused" is written
        .equ    VPOSR,0x004
        .equ    POTINP,0x016
        .equ    POTGO,0x034
| Paula's period in flight, 435 on PAL and 439 on NTSC: 8154 samples a second, as often as the Mindset's sound chip goes round its loop
        .equ    MASKED,0x1000           | the noise with some bits only, 16 times 2048 bytes
        .equ    waves,0x18000           | 65 loudnesses, 256 bytes each; then noise
        .equ    hiss,waves+65*256
        .equ    white,hiss+HISS
        .equ    LOOPS,0x10000           | eight loops of up to 4096 samples, below the program
        .equ    TITLE,0x9000            | from title.bin, while the title shows: colours, notes,
        .equ    CREDITS,TITLE+2048      | one bit plane,
        .equ    PICTURE,CREDITS+8000    | and four, in the memory of the loops
        .equ    HISS,4096               | (each_buffer counts on 4096)
| the game's tables of boxes, from wall_left
        .equ    W_Z,G_wall_z-G_wall_left
        .equ    W_SKIP,0x318
        .equ    W_LEFT_HI,G_wall_left_hi-G_wall_left
        .equ    W_RIGHT_HI,G_wall_right_hi-G_wall_left
        .equ    W_BOTTOM,G_wall_bottom-G_wall_left
        .equ    W_RIGHT,G_wall_right-G_wall_left
        .equ    W_HEIGHT,G_wall_height-G_wall_left
        .equ    W_FRONT,G_wall_color_front-G_wall_left
        .equ    W_SIDE,G_wall_color_side-G_wall_left

        .macro  blitwait
0:      btst    #6,DMACONR(%a6)
        bne.s   0b
        .endm
        .text
        .globl  _start
_start: lea     0xdff000,%a6
        move.w  #0x7fff,INTENA(%a6)
        move.w  #0x7fff,INTREQ(%a6)
        move.w  #0x7fff,DMACON(%a6)
        move.w  #0xff00,POTGO(%a6)      | the stick's second button can pull its line down
        lea     0x7fffc,%sp
        lea     bss,%a0
        lea     TITLE,%a1
        move.w  #(PICTURE+32000-TITLE)/4-1,%d0
1:      move.l  (%a0)+,(%a1)+
        dbra    %d0,1b
        lea     bss,%a0
        move.l  #(bss_end-bss)/4-1,%d0
1:      clr.l   (%a0)+
        subq.l  #1,%d0
        bpl.s   1b
        bsr     which_tv
        move.l  #zero_divide,0x14
        move.l  #each_field,0x6c
        move.l  #each_buffer,0x70
        move.w  #0xc020,INTENA(%a6)     | vertical blank
        move.w  #0x2000,%sr
        tst.w   skip_title
        bne.s   1f
        bsr     credits
1:      bsr     tables                  | these two take a while
        bsr     sound_start
        move.w  #0x8080,INTENA(%a6)     | first sound channel
        tst.w   skip_title
        bne.s   1f
        bsr     title
1:      tst.w   title_choice
        beq.s   3f
        lea     page_a,%a0              | a new game: no picture of the test before it
        move.w  #2*200-1,%d0
        moveq   #-1,%d2
        moveq   #0,%d3
1:      .rept   11
        move.l  %d2,(%a0)+
        .endr
        .rept   11
        move.l  %d3,(%a0)+
        .endr
        dbra    %d0,1b
3:      bsr     display
        move.b  #0xff,0xbfd400          | timer A of the second CIA runs free, timer B counts its turns
        move.b  #0xff,0xbfd500
        move.b  #0xff,0xbfd600
        move.b  #0xff,0xbfd700
        move.b  #0x11,0xbfde00
        move.b  #0x51,0xbfdf00
        move.w  #0xffff,BLTADAT(%a6)
        clr.w   BLTCON1(%a6)
        move.w  #-1,number
        move.w  #-1,stray_low
        lea     game_memory,%a4
        lea     0x7fff(%a4),%a5
        addq.l  #1,%a5
        move.l  %a4,%a1
        moveq   #0,%d3
        moveq   #0,%d4
        moveq   #0,%d5
        moveq   #0,%d6
        clr.w   fields
        move.w  title_choice,flying
        beq.s   1f
        move.w  #1,G_restart_request(%a4) | the game's own way to begin again
1:      jra     main_loop

| PAL or NTSC?  A PAL picture has 312 lines, an NTSC one 262.  Everything that counts fields or samples takes its number from rates.
which_tv:
        lea     rates_pal,%a0
1:      bsr.s   beam                    | wait for the last lines of a picture, and see how far they go
        cmp.w   #256,%d0
        bcs.s   1b
2:      move.w  %d0,%d1
        bsr.s   beam
        cmp.w   #256,%d0
        bcc.s   2b
        cmp.w   #290,%d1
        bcc.s   3f
        lea     rates_ntsc,%a0
3:      lea     rates,%a1
        moveq   #(rates_end-rates)/2-1,%d0
1:      move.w  (%a0)+,(%a1)+
        dbra    %d0,1b
        rts
beam:   move.l  VPOSR(%a6),%d0
        lsr.l   #8,%d0
        and.w   #0x1ff,%d0
        rts
|               flight tunnel sound credits extra period music last-line millis tenth
rates_pal:  .word 5,    4,4,  5,    150,  6,    435,   359,  0x138,    3547
            .long 70938
rates_ntsc: .word 6,    4,5,  6,    180,  0x7fff, 439, 362,  0x105,    3580
            .long 71591

| A division by zero looks like any other overflow: the V flag is set.
zero_divide:
        or.w    #2,(%sp)
        rte
| The game's own rule for an overflow, d7 / something, is in divide_error_isr.
divide_error:
        move.l  %d7,%d2
        swap    %d2
        add.w   %d2,%d2
        bcs.s   1f
        move.w  #0x7e00,%d0
        rts
1:      move.w  #0x8200,%d0
        rts
| A word at a0, which may be odd in the game's order of bytes: the low byte is at a0^1, the high one at (a0+1)^1.
odd_load:
        move.l  %a0,%d7
        btst    #0,%d7
        bne.s   1f
        move.w  (%a0),%d7
        rts
1:      move.b  2-0(%a0),-(%sp)
        move.w  (%sp)+,%d7
        move.b  -1(%a0),%d7
        rts
odd_store:
        move.l  %a2,-(%sp)
        move.l  %d0,-(%sp)
        move.l  %a0,%d0
        btst    #0,%d0
        bne.s   1f
        move.w  %d7,(%a0)
        bra.s   2f
1:      move.b  %d7,-1(%a0)
        lsr.w   #8,%d7
        move.b  %d7,2(%a0)
2:      move.l  (%sp)+,%d0
        move.l  (%sp)+,%a2
        rts

| ==== between two pictures ====
picture_done:
        movem.l %d0-%d6/%a1,-(%sp)
        blitwait
        tst.w   flying
        bne     your_turn
        bsr     clock
        sub.l   started,%d0
        neg.l   %d0                     | the timers count down, in 24 bits
        and.l   #0xffffff,%d0
        addq.w  #1,number
        beq     10f                     | nothing drawn yet
        add.l   %d0,ticks
        cmp.l   slowest,%d0
        bls.s   1f
        move.l  %d0,slowest
        move.w  number,slow_one
1:      cmp.l   rate_tenth,%d0          | a tenth of a second
        bls.s   1f
        addq.w  #1,late
1:      move.w  number,%d2
        add.w   %d2,%d2
        lea     times,%a0
        lsr.l   #3,%d0
        move.w  %d0,(%a0,%d2.w)
        move.l  page,%a0                | the sum of what was drawn, all 200 lines
        addq.l  #2,%a0
        moveq   #0,%d0
        moveq   #4,%d2
        move.w  #400-1,%d1
1:      .rept   10
        rol.l   #1,%d0
        add.l   (%a0)+,%d0
        .endr
        add.l   %d2,%a0
        dbra    %d1,1b
        move.w  number,%d1
        lsl.w   #2,%d1
        lea     sums-4,%a0
        cmp.l   (%a0,%d1.w),%d0
        beq.s   1f
        addq.w  #1,wrong
        tst.w   first_wrong
        bne.s   1f
        move.w  number,first_wrong
1:      .globl  checked
checked:
        bsr     swap
        move.w  number,%d0
        cmp.w   count,%d0
        bge     results
10:     move.w  number,%d0              | the stick for the next picture
        lea     track,%a0
        moveq   #0,%d1
        move.b  (%a0,%d0.w),%d1
        or.w    #0x3f00,%d1
        move.w  %d1,stick
        move.w  #2400,game_memory+G_fuel | the recording never runs dry either
        bsr     clock
        move.l  %d0,started
        movem.l (%sp)+,%d0-%d6/%a1
        rts

results:
        move.l  front,%a3
        addq.l  #2,%a3
        bsr     quiet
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
        lsr.l   #2,%d0
        divu    count,%d0
        bsr     millis
        lea     line4,%a0
        bsr     print
        move.l  slowest,%d0
        lsr.l   #2,%d0
        bsr     millis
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
        move.w  #0x8080,INTENA(%a6)
        move.w  #1,flying
        clr.w   fields
        move.l  #0x00400040,%d0
        bsr     volume
        bra     go_on

your_turn:
        .globl  arrived
arrived:
go_on:  movem.l (%sp)+,%d0-%d6/%a1
        rts
| At frame_begin: show the picture.  The Mindset manages about ten a second, so wait until a tenth of a second has passed: five fields, or six on NTSC.
| Nothing is shown when the game would not show it either: on the way into the tunnel and at the very end of a death.
present:
        tst.w   flying
        beq.s   9f                      | the test does it in picture_done
        movem.l %d0-%d6/%a0/%a1,-(%sp)
        cmp.w   #1,G_in_gateway(%a4)
        beq.s   2f
        cmp.w   #4,G_game_state(%a4)
        beq.s   2f
        blitwait
        bsr     show_drawn
2:      tst.w   flying
        bmi.s   3f                      | a journey, for run68.c, does not wait and has its own stick
1:      move.w  fields,%d0
        cmp.w   rate_flight,%d0
        blt.s   1b
        clr.w   fields
        bsr     take_stick
3:      movem.l (%sp)+,%d0-%d6/%a0/%a1
9:      rts

take_stick:
        tst.w   paused
        bne     hold
read_stick:                             | bits 0-5 low when pressed: up down left right, laser or missile, second button
        moveq   #0x3f,%d1
        move.w  JOY1DAT(%a6),%d0
        btst    #1,%d0
        beq.s   1f
        bclr    #3,%d1
1:      btst    #9,%d0
        beq.s   1f
        bclr    #2,%d1
1:      move.w  %d0,%d2
        lsr.w   #1,%d2
        eor.w   %d0,%d2
        btst    #0,%d2
        beq.s   1f
        bclr    #1,%d1
1:      btst    #8,%d2
        beq.s   1f
        bclr    #0,%d1
1:      btst    #7,0xbfe001
        bne.s   1f
        bclr    #4,%d1
1:      btst    #6,POTINP(%a6)          | bit 14
        beq.s   1f
        tst.l   throttle_key
        beq.s   2f
1:      bclr    #5,%d1
2:      or.w    #0x3f00,%d1
        move.w  %d1,stick
        rts

vblank: move.w  field_now,%d0
1:      cmp.w   field_now,%d0
        beq.s   1b
        rts
| 50 times a second, 60 on NTSC.  In flight the game's sound engine runs ten times a second, whatever the pictures do.
each_field:
        movem.l %d0-%d7/%a0-%a6,-(%sp)
        lea     0xdff000,%a6
        move.w  #0x0020,INTREQ(%a6)
        addq.w  #1,field_now
        addq.w  #1,fields
        bsr     move_picture
        tst.w   flying
        ble.s   1f
        bsr     keyboard
        bsr     pad
        tst.w   paused
        bne.s   1f
        subq.w  #1,sound_wait
        bgt.s   1f
        move.w  rate_sound,sound_wait
        lea     game_memory,%a4
        lea     0x7fff(%a4),%a5
        addq.l  #1,%a5
        moveq   #0,%d3
        moveq   #0,%d4
        moveq   #0,%d5
        moveq   #0,%d6
        move.w  #6,G_sound_divider(%a4)
        jbsr    sound_tick
1:      movem.l (%sp)+,%d0-%d7/%a0-%a6
        rte
| Shaking.  The game names a place for the whole picture: low half across, high half down, 0x8b in the middle.  A step is 3.7 dots or
| 2.67 lines.  By now the copper has passed the start of its list, so this counts from the next field.
move_picture:
        moveq   #0,%d0
        move.b  place,%d0
        cmp.b   placed,%d0
        beq     9f
        move.b  %d0,placed
        move.w  %d0,%d1
        lsr.w   #4,%d1
        subq.w  #8,%d1
        muls    #171,%d1
        add.w   #32,%d1
        asr.w   #6,%d1                  | lines down
        and.w   #15,%d0
        sub.w   #11,%d0
        muls    #237,%d0
        add.w   #32,%d0
        asr.w   #6,%d0                  | dots to the right, -41 to 15
        lea     copper,%a0
        move.w  #0x81,%d2
        add.w   %d0,%d2
        move.b  %d2,3(%a0)
        move.w  #0xc1,%d2
        add.w   %d0,%d2
        cmp.w   #0xc7,%d2               | there is no place further right
        bls.s   1f
        move.w  #0xc7,%d2
1:      move.b  %d2,7(%a0)
        moveq   #0x2c,%d2
        add.w   %d1,%d2
        move.b  %d2,2(%a0)
        move.w  #0xf4,%d2
        add.w   %d1,%d2
        cmp.w   rate_bottom,%d2         | an end below the last line would never come
        bls.s   1f
        move.w  rate_bottom,%d2
1:
        move.b  %d2,6(%a0)
        moveq   #15,%d2                 | up to 15 dots by delay, the rest by fetching earlier
        and.w   %d0,%d2
        mulu    #0x11,%d2
        move.w  %d2,22(%a0)
        asr.w   #4,%d0
        lsl.w   #3,%d0
        moveq   #0x38,%d2
        add.w   %d0,%d2
        move.w  %d2,10(%a0)
        add.w   #0xd0,%d0
        move.w  %d0,14(%a0)
9:      rts

| Pause: sound and game stop here, until any key or a new press of fire.
hold:   movem.l %d0-%d7/%a0-%a5,-(%sp)
        blitwait
        bsr     quiet
        move.l  front,%a0
        lea     HOLD_LINE*LINE(%a0),%a4
        move.l  %a4,%a0
        lea     under_text,%a5
        move.l  %a5,%a1
        move.w  #8*LINE/4-1,%d0
1:      move.l  (%a0)+,(%a1)+
        dbra    %d0,1b
        lea     2+9(%a4),%a3
        lea     line_hold,%a0
        bsr     print
        moveq   #0,%d7                  | has fire been let go?
1:      bsr     vblank
        tst.w   paused
        beq.s   2f
        btst    #7,0xbfe001
        beq.s   3f
        moveq   #1,%d7
        bra.s   1b
3:      tst.w   %d7
        beq.s   1b
        clr.w   paused
2:      bsr     vblank                  | the press that ends the pause is no shot
        btst    #7,0xbfe001
        beq.s   2b
        move.w  #8*LINE/4-1,%d0
1:      move.l  (%a5)+,(%a4)+
        dbra    %d0,1b
        moveq   #64,%d0
        bsr     volume
        bsr     hum
        move.w  #0x8080,INTENA(%a6)
        clr.w   fields
        movem.l (%sp)+,%d0-%d7/%a0-%a5
        bra     read_stick

fire:   btst    #6,0xbfe001             | mouse, then stick; Z set when pressed
        beq.s   1f
        btst    #7,0xbfe001
1:      rts
| time in d0: 709379 a second on a PAL Amiga, 715909 on an NTSC one, counting down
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
| show the page the game draws on, or the page just drawn
show_drawn:
        move.w  game_memory+G_draw_seg,%d0
        bsr     surface_of
        move.l  %a0,page
swap:   move.l  page,%d0
        move.l  %d0,front
        addq.l  #2,%d0
        lea     cop_planes,%a0
        move.w  %d0,6(%a0)
        swap    %d0
        move.w  %d0,2(%a0)
        swap    %d0
        add.l   #ROW,%d0
        move.w  %d0,14(%a0)
        swap    %d0
        move.w  %d0,10(%a0)
        rts

| ==== the scenery, with the enemies between the boxes ====
| It takes the place of the rest of project_walls and most of draw_scene.
| screen x = 160 + x/z, screen y = 90 - y/z.  Most boxes off the sides are found with a comparison and need no division.
scene:
        movem.l %a4/%a5,-(%sp)
        clr.w   special
        cmp.w   #1,G_in_gateway(%a4)
        bne.s   1f
        move.w  #-1,special             | through the gate: only count the layers
        lea     G_wall_left(%a4),%a3
        bra     6f
1:
        clr.w   G_rects_added(%a4)
        move.w  G_draw_page(%a4),%d0    | the page that flip will turn to, if it does
        moveq   #1,%d1
        cmp.w   #99,G_frame_sync(%a4)
        bne.s   1f
        moveq   #0,%d1
1:      eor.w   %d1,%d0
        bne.s   1f
        move.w  G_page2_seg(%a4),%d0
        bra.s   2f
1:      move.w  G_page1_seg(%a4),%d0
2:      bsr     surface_of
        move.l  %a0,page
        move.w  mode,mode_before
        clr.w   mode
        tst.w   stray_high
        beq.s   1f
        bsr     forget_stray
1:
        move.l  %a0,%a2
        lea     G_wall_left(%a4),%a3
        cmp.w   #99,G_frame_sync(%a4)   | the interrupt draws these two when it turns the page
        beq     5f
| sky and ground.  They cover whole words, so the blitter needs no old picture, only D.
        move.w  W_BOTTOM(%a3),%d0
        ext.l   %d0
        divs    #1000,%d0
        neg.w   %d0
        add.w   #90,%d0                 | the horizon
        bpl.s   1f
        moveq   #0,%d0
1:      cmp.w   #VIEW,%d0
        ble.s   1f
        move.w  #VIEW,%d0
1:      move.w  %d0,%d4
        moveq   #-1,%d1
        blitwait
        move.l  %d1,BLTAFWM(%a6)
        move.l  #0x01cc0000,BLTCON0(%a6)
        move.w  #LINE-40,BLTDMOD(%a6)
        lea     sky,%a0
        lea     2(%a2),%a1
        move.w  %d0,%d2
        tst.w   mode_before             | the first picture after a tunnel is still drawn without colour 0, and the sky is just that
        bne.s   1f
        bsr     band
1:      lea     ground,%a0
        move.w  %d4,%d0
        mulu    #LINE,%d0
        lea     2(%a2,%d0.l),%a1
        move.w  #VIEW,%d2
        sub.w   %d4,%d2
        bsr     band
5:      blitwait
| the ten lines on the ground; the game has moved them
        lea     G_ground_line_z(%a4),%a0
        move.w  W_BOTTOM(%a3),%d4
        ext.l   %d4
        lea     rows,%a5
        movem.l line_colour,%d2/%d3
        moveq   #9,%d7
1:      move.w  (%a0)+,%d1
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
        move.w  (%a5,%d5.w),%d5
        lea     2(%a2,%d5.w),%a1
        .rept   10
        move.l  %d2,(%a1)+
        .endr
        addq.l  #4,%a1
        .rept   10
        move.l  %d3,(%a1)+
        .endr
3:      dbra    %d7,1b
| the enemies, sorted by the game: the farthest first
        move.l  #game_memory+G_object_blits,next_sprite
6:      clr.w   layer_now
1:      move.w  G_layer(%a4),%d0        | after a tunnel the first picture begins with a later layer
        cmp.w   layer_now,%d0
        ble.s   1f
        movem.l %d7/%a3/%a4,-(%sp)
        bsr     sprites
        movem.l (%sp)+,%d7/%a3/%a4
        bra.s   1b
1:      bsr     threshold
| the boxes, far to near
        moveq   #0,%d0
        move.w  G_near_wall(%a4),%d0
        move.w  #BOXES,%d7
        move.w  %d0,%d1
        lsr.w   #1,%d1
        sub.w   %d1,%d7
        move.l  %a3,%a0
        add.w   %d0,%a0
        lea     colours_seen,%a3
        lsl.w   #3,%d0
        add.w   %d0,%a3
        lea     G_reciprocal(%a4),%a1
        lea     z160,%a2
        bsr.s   run                     | from the farthest to the end of the ring
        lea     game_memory+G_wall_left,%a0
        lea     colours_seen,%a3
        move.w  game_memory+G_near_wall,%d7
        lsr.w   #1,%d7
        beq.s   1f
        bsr.s   run                     | and round to the nearest
1:      movem.l (%sp)+,%a4/%a5
1:      move.w  layer_now,%d0           | what flies in front of every box
        cmp.w   G_object_last(%a4),%d0
        bgt.s   2f
        bsr     sprites
        bra.s   1b
2:      moveq   #0,%d3
        moveq   #0,%d4
        moveq   #0,%d5
        moveq   #0,%d6
        rts

band:   tst.w   %d2                     | d2 lines at a1 in the two patterns at a0
        ble.s   1f
        lsl.w   #6,%d2
        add.w   #20,%d2
        moveq   #1,%d3
2:      blitwait
        move.w  (%a0)+,BLTBDAT(%a6)
        addq.l  #2,%a0
        move.l  %a1,BLTDPT(%a6)
        move.w  %d2,BLTSIZE(%a6)
        lea     ROW(%a1),%a1
        dbra    %d3,2b
1:      rts

run:    subq.w  #1,%d7
        move.w  %d7,-(%sp)
box:    cmp.w   #0xe000,W_SKIP(%a0)     | the gate, hidden until all targets are gone
        beq     gated
plain_box:
        move.w  W_Z(%a0),%d7
        move.w  %d7,%d2
        add.w   %d2,%d2
        move.w  (%a1,%d2.w),%d3         | 65535/z
        add.w   %d2,%d2
        move.l  (%a2,%d2.w),%d4         | 160 z
        move.w  W_LEFT_HI(%a0),%d0
        swap    %d0
        move.w  (%a0),%d0
        cmp.l   %d4,%d0
        bge     next                    | off the right side
        move.w  W_RIGHT_HI(%a0),%d1
        swap    %d1
        move.w  W_RIGHT(%a0),%d1
        move.l  %d1,%d5
        add.l   %d4,%d5
        ble     next                    | off the left side
        cmp.w   layer_z,%d7             | does something fly behind this box?
        bge.s   2f
        movem.l %d0-%d4/%d7/%a0-%a3,-(%sp)
1:      bsr     sprites
        bsr     threshold
        cmp.w   layer_z,%d7
        blt.s   1b
        movem.l (%sp)+,%d0-%d4/%d7/%a0-%a3
2:      move.w  W_BOTTOM(%a0),%d5
        muls    %d3,%d5
        swap    %d5
        neg.w   %d5
        add.w   #90,%d5                 | lower edge
        move.w  W_HEIGHT(%a0),%d6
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
        move.l  %a3,%a5                 | the stripes depend on where the box begins
        move.w  W_FRONT(%a0),%d2
        btst    #0,%d0
        beq.s   1f
        addq.l  #8,%a5
        move.w  W_SIDE(%a0),%d2
1:      cmp.w   (%a5),%d2               | the game changes colours now and then
        beq.s   1f
        bsr     new_colour
1:      move.l  2(%a5),%d2
        move.l  page,%a4
        tst.w   special
        bne     special_box
        bsr     fill
next:   addq.l  #2,%a0
        lea     16(%a3),%a3
        subq.w  #1,(%sp)
        bpl     box
        addq.l  #2,%sp
        rts

| The exit gate.  Far away or close it is an opening with a way into the tunnel, in between one box, as in the original.
gated:  cmp.w   #-1,game_memory+G_targets_destroyed
        bne     next
        move.w  W_LEFT_HI(%a0),%d0
        beq.s   1f
        addq.w  #1,%d0
        bne     not_gate
        tst.w   (%a0)
        bpl     not_gate
        bra.s   2f
1:      tst.w   (%a0)
        bmi     not_gate
2:      move.w  W_Z(%a0),%d7
        move.w  %d7,%d2
        add.w   %d2,%d2
        move.w  (%a1,%d2.w),%d3
        cmp.w   #218,%d3
        bge.s   3f
        cmp.w   #93,%d3
        bgt     not_gate
3:      tst.w   special
        bmi     at_gate
        movem.l %d0-%d7/%a0-%a5,-(%sp)
1:      cmp.w   layer_z,%d7             | does something fly behind it?
        bge.s   2f
        move.l  %a0,-(%sp)
        bsr     sprites
        bsr     threshold
        move.l  (%sp)+,%a0
        bra.s   1b
2:      bsr.s   gate_place
        jbsr    project_gate            | the game's own; it ends in L18c5
        movem.l (%sp)+,%d0-%d7/%a0-%a5
        bra     next
not_gate:
        move.w  #1,game_memory+G_rects_added
        bra     plain_box
gate_place:                             | registers for the game: a0 is the box
        lea     game_memory,%a4
        lea     0x7fff(%a4),%a5
        addq.l  #1,%a5
        move.l  %a4,%a1
        moveq   #0,%d3
        moveq   #0,%d4
        moveq   #0,%d5
        moveq   #0,%d6
        sub.l   %a4,%a0
        move.w  %a0,%d3
        move.w  %d3,%d6
        add.w   #G_wall_bottom-G_wall_left,%d6
        move.w  #G_rect_list,%d4
        rts
at_gate:                                | through it: into the tunnel, and from there to main_loop
        lea     18(%sp),%sp             | count of boxes, return from run, a4 and a5, return from scene
        lea     game_memory,%a4
        move.w  layer_now,G_layer(%a4)
        clr.w   G_rects_added(%a4)
        lea     G_wall_left+18(%a4),%a0
        bsr.s   gate_place
        jra     project_gate
| The picture in which you reach the gate: the original counts one rectangle too few, so that each box is drawn where the next one
| belongs, and the last not at all.  The first to wait is the last of the gate's.
special_box:
        bmi     next
        subq.w  #1,special
        beq.s   1f
        movem.l pending,%d3/%d4/%d7/%a5
        movem.l %a0/%a1,-(%sp)
        move.w  pending+16,%a0
        move.w  %d6,pending+16
        movem.l %d0/%d1/%d2/%d5,pending
        move.l  %d3,%d0
        move.l  %d4,%d1
        move.l  %d7,%d2
        move.l  %a5,%d5
        move.w  %a0,%d6
        movem.l (%sp)+,%a0/%a1
        move.w  #2,special
        bsr     fill
        bra     next
1:      movem.l %d0/%d1/%d2/%d5,pending
        move.w  %d6,pending+16
        move.w  #2,special
        movem.l %d0-%d7/%a0-%a5,-(%sp)
        lea     game_memory+G_rect_list+800,%a0
        moveq   #1,%d1
        bsr     gate_rects
        movem.l (%sp)+,%d0-%d7/%a0-%a5
        bra     next
| the gate's rectangles are listed up to d4
L18c5:  lea     game_memory+G_rect_list,%a0
        moveq   #0,%d1
        move.w  %d4,%d1
        sub.w   #G_rect_list-10,%d1
        divu    #10,%d1
        cmp.w   game_memory+G_rects_added,%d1
        beq.s   gate_rects
        subq.w  #1,%d1
        move.w  #1,special
gate_rects:                             | d1 rectangles at a0, onto the page of the scenery
        movem.l clip_x0,%d4/%d5
        movem.l %d4/%d5,-(%sp)
        move.l  dest,-(%sp)
        move.l  page,dest
        clr.l   clip_x0
        move.l  #319*0x10000+VIEW-1,clip_x1
        clr.w   mode
        moveq   #0,%d4
        moveq   #0,%d5
        jbsr    gfx_09
        move.l  (%sp)+,dest
        movem.l (%sp)+,%d0/%d1
        movem.l %d0/%d1,clip_x0
        rts

| Fill a rectangle on the page at a4: d0 left, d1 right (not in it), d6 top, d5 lines, d2 pattern of plane 0 : plane 1.
| Uses d0-d6, a4, a5.
fill:   add.w   %d6,%d6
        lea     rows,%a5
        move.w  (%a5,%d6.w),%d6
        add.w   %d6,%a4                 | at most 17512
        subq.w  #1,%d1
        moveq   #15,%d6
        and.w   %d0,%d6
        add.w   %d6,%d6
        lea     left_mask,%a5
        move.w  (%a5,%d6.w),%d3
        swap    %d3
        moveq   #15,%d6
        and.w   %d1,%d6
        add.w   %d6,%d6
        move.w  right_mask-left_mask(%a5,%d6.w),%d3
        lsr.w   #4,%d0
        lsr.w   #4,%d1
        sub.w   %d0,%d1
        addq.w  #1,%d1                  | words
        add.w   %d0,%d0
        lea     2(%a4,%d0.w),%a4
        lsl.w   #6,%d5
        moveq   #LINE,%d4
        sub.w   %d1,%d4
        sub.w   %d1,%d4                 | modulo
        move.w  %d2,%d0
        swap    %d2
        cmp.w   %d0,%d2
        bne.s   two
| both planes alike: one blit, over twice the lines
        add.w   %d5,%d5
        add.w   %d1,%d5
        sub.w   #ROW,%d4
        blitwait
        move.l  #0x03ca0000,BLTCON0(%a6)
        move.l  %d3,BLTAFWM(%a6)
        move.l  #-1,BLTBDAT(%a6)        | and the A data, which a sprite may have changed
        move.w  %d2,BLTBDAT(%a6)
        move.w  %d4,BLTCMOD(%a6)
        move.w  %d4,BLTDMOD(%a6)
        move.l  %a4,BLTCPT(%a6)
        move.l  %a4,BLTDPT(%a6)
        move.w  %d5,BLTSIZE(%a6)
        rts
two:    add.w   %d1,%d5
        blitwait
        move.l  #0x03ca0000,BLTCON0(%a6)
        move.l  %d3,BLTAFWM(%a6)
        move.l  #-1,BLTBDAT(%a6)
        move.w  %d2,BLTBDAT(%a6)
        move.w  %d4,BLTCMOD(%a6)
        move.w  %d4,BLTDMOD(%a6)
        move.l  %a4,BLTCPT(%a6)
        move.l  %a4,BLTDPT(%a6)
        move.w  %d5,BLTSIZE(%a6)
        lea     ROW(%a4),%a4
        blitwait
        move.w  %d0,BLTBDAT(%a6)
        move.l  %a4,BLTCPT(%a6)
        move.l  %a4,BLTDPT(%a6)
        move.w  %d5,BLTSIZE(%a6)
        rts

| a colour word (8 pixels, the first in the low byte) in d2 to two plane patterns at a5: colour, plane 0, plane 1
new_colour:
        move.w  %d2,(%a5)
        movem.l %d0/%d1/%a0,-(%sp)
        lea     nibbles,%a0
        moveq   #0,%d0
        move.b  %d2,%d0
        move.b  (%a0,%d0.w),%d0         | plane 0 : plane 1 of the first four
        lsr.w   #8,%d2
        moveq   #0,%d1
        move.b  (%a0,%d2.w),%d1         | and of the other four
        moveq   #15,%d2
        and.w   %d0,%d2
        lsl.w   #4,%d2
        and.w   #0xf0,%d0
        ror.b   #4,%d1                  | plane 1 : plane 0
        move.w  %d0,-(%sp)
        moveq   #15,%d0
        and.w   %d1,%d0
        or.w    (%sp)+,%d0
        lsr.w   #4,%d1
        or.w    %d1,%d2
        move.b  %d0,2(%a5)
        move.b  %d0,3(%a5)
        move.b  %d2,4(%a5)
        move.b  %d2,5(%a5)
        movem.l (%sp)+,%d0/%d1/%a0
        rts

| the z of the next thing that flies, or one nothing is nearer than
threshold:
        lea     game_memory,%a0
        move.w  layer_now,%d0
        cmp.w   G_object_last(%a0),%d0
        bgt.s   1f
        and.l   #0xffff,%d0
        add.l   #G_sorted_z,%d0
        move.w  (%a0,%d0.l),layer_z
        rts
1:      move.w  #-32768,layer_z
        rts
| draw it: one picture, or two
sprites:
        tst.w   special
        bpl.s   3f
        addq.w  #2,layer_now
        rts
3:      lea     game_memory,%a0
        moveq   #0,%d0
        move.w  layer_now,%d0
        addq.w  #2,layer_now
        add.l   %d0,%a0
        move.l  #G_blit_flip,%d1
        move.w  (%a0,%d1.l),%d2
        move.l  #G_object_two_blits,%d1
        cmp.w   #1,(%a0,%d1.l)
        move.l  next_sprite,%a0
        bne.s   1f
        moveq   #2,%d1
        lea     40(%a0),%a0
        move.l  %a0,next_sprite
        lea     -40(%a0),%a0
        bra.s   2f
1:      moveq   #1,%d1
        lea     40(%a0),%a0
        move.l  %a0,next_sprite
        lea     -20(%a0),%a0
2:      move.l  dest,-(%sp)             | the scenery has its own idea of where it draws
        move.l  page,dest
        move.w  #0x100,mode
        movem.l clip_x0,%d4/%d5
        movem.l %d4/%d5,-(%sp)
        clr.l   clip_x0
        move.l  #319*0x10000+VIEW-1,clip_x1
        moveq   #0,%d4
        moveq   #0,%d5
        move.l  %d7,-(%sp)
        jbsr    gfx_08
        move.l  (%sp)+,%d7
        movem.l (%sp)+,%d4/%d5
        movem.l %d4/%d5,clip_x0
        move.l  (%sp)+,dest
        rts

| Clear pixel d0, d3 of the missile's outline.  The game does not check its numbers, and a missile close by can clear dots elsewhere,
| even in the pictures of the enemies: remember where, for their Amiga form.
plot:   move.w  %d3,%d7
        add.w   %d7,%d7
        lea     G_mask_row_ofs(%a4),%a0
        move.w  (%a0,%d7.w),%d6
        move.w  %d0,%d7
        lsr.w   #2,%d7
        add.w   %d7,%d6
        moveq   #3,%d7
        and.w   %d0,%d7
        move.b  1f(%pc,%d7.w),%d7
        cmp.w   #4000,%d6
        bcc.s   2f
        lea     G_missile_bitmap(%a4),%a0
        bchg    #0,%d6
        and.b   %d7,(%a0,%d6.l)
        rts
1:      .byte   0x7f,0xdf,0xf7,0xfd
2:      add.w   #G_missile_bitmap,%d6
        cmp.w   stray_low,%d6
        bcc.s   1f
        move.w  %d6,stray_low
1:      cmp.w   stray_high,%d6
        bls.s   1f
        move.w  %d6,stray_high
1:      bchg    #0,%d6
        and.b   %d7,(%a4,%d6.l)
        rts
| forget the pictures that have dots from stray_low to stray_high
forget_stray:
        movem.l %d0-%d3/%a0-%a2,-(%sp)
        move.w  stray_low,%d2
        move.w  stray_high,%d3
        lea     buckets,%a0
        move.w  #255,%d0
1:      move.l  %a0,%a1                 | what points to the entry
2:      move.l  (%a1),%d1
        beq.s   4f
        move.l  %d1,%a2
        cmp.w   #0x0a28,6(%a2)
        bne.s   3f
        cmp.w   4(%a2),%d3
        bcs.s   3f                      | begins behind
        move.w  12(%a2),%d1
        add.w   16(%a2),%d1
        mulu    8(%a2),%d1
        add.w   4(%a2),%d1
        cmp.w   %d1,%d2
        bcc.s   3f                      | ends before
        move.l  (%a2),(%a1)
        bra.s   2b
3:      move.l  %a2,%a1
        bra.s   2b
4:      addq.l  #4,%a0
        dbra    %d0,1b
        move.w  #-1,stray_low
        clr.w   stray_high
        movem.l (%sp)+,%d0-%d3/%a0-%a2
        rts

| Everywhere else the game waits for the display interrupt here.  Changes no registers.
wait_sync:
        cmp.w   #99,G_frame_sync(%a4)
        beq     9f
        movem.l %d0-%d7/%a0-%a3,-(%sp)
        blitwait
        .globl  waiting
waiting:
        tst.w   G_no_flip(%a4)
        bne.s   2f
        bsr     show_drawn
        tst.w   flying
        ble.s   1f
        bsr     vblank
3:      move.w  fields,%d0
        cmp.w   rate_tunnel,%d0
        blt.s   3b
        move.l  rate_tunnel,%d0         | the original needs four and a half NTSC fields: four and five in turn
        swap    %d0
        move.l  %d0,rate_tunnel
        clr.w   fields
1:      move.w  mode,-(%sp)
        bsr     turn
        tst.w   G_in_tunnel(%a4)
        beq.s   1f
        lea     game_memory+G_rect_tunnel_back,%a0
        moveq   #1,%d1
        moveq   #0,%d4
        moveq   #0,%d5
        jbsr    gfx_09
1:      move.w  (%sp)+,mode
        bra.s   4f
2:      tst.w   flying                  | only a wait of one field: five of ours are as long as six of the Mindset's
        ble.s   4f
        addq.w  #1,sixth
        move.w  sixth,%d0
        cmp.w   rate_extra,%d0
        blt.s   1f
        clr.w   sixth
        bra.s   4f
1:      bsr     vblank
4:      move.w  #99,G_frame_sync(%a4)
        tst.w   flying
        ble.s   1f
        bsr     take_stick              | the tunnel and the screens that wait for a button have only this place
1:      bsr.s   test_sound
        movem.l (%sp)+,%d0-%d7/%a0-%a3
9:      rts
| wait_flip, and what the display interrupt did: turn to the other page, run the sound engine once
flip:   cmp.w   #99,G_frame_sync(%a4)
        beq.s   9b
        move.w  #99,G_frame_sync(%a4)
        bsr.s   turn
test_sound:
        tst.w   flying
        bgt.s   1f
        move.w  #6,G_sound_divider(%a4) | in the test, once a picture
        movem.l %d0-%d6/%a1,-(%sp)
        jbsr    sound_tick
        movem.l (%sp)+,%d0-%d6/%a1
1:      rts
turn:   move.w  G_draw_page(%a4),%d0
        eor.w   #1,%d0
        move.w  %d0,G_draw_page(%a4)
        bne.s   1f
        move.w  G_page2_seg(%a4),%d0
        bra.s   2f
1:      move.w  G_page1_seg(%a4),%d0
2:      move.w  %d0,G_draw_seg(%a4)
        bsr     surface_of
        move.l  %a0,dest
        clr.l   clip_x0
        move.l  #319*0x10000+VIEW-1,clip_x1
        clr.w   mode
        rts

| ==== the Mindset's graphics calls ====
surface_of:                             | segment d0 to our page a0
        lea     page_a,%a0
        cmp.w   #0xb800,%d0
        beq.s   1f
        lea     page_b,%a0
1:      rts
gfx_02: move.w  %d3,mode
        rts
gfx_04: move.w  es_seg,%d7              | destination: a page, or the scanner's own picture
        cmp.w   #0xb800,%d7
        bhs.s   1f
        move.l  #scope,dest
        bra.s   2f
1:      move.l  %d0,-(%sp)
        move.w  %d7,%d0
        bsr.s   surface_of
        move.l  %a0,dest
        move.l  (%sp)+,%d0
2:      clr.l   clip_x0
        move.w  %d1,%d7                 | four pixels a byte
        lsl.w   #2,%d7
        subq.w  #1,%d7
        move.w  %d7,clip_x1
        move.w  %d2,%d7
        subq.w  #1,%d7
        move.w  %d7,clip_y1
        rts
gfx_14: move.w  %d4,clip_x0
        move.w  %d5,clip_x1
        move.w  %d1,clip_y0
        move.w  %d2,clip_y1
        rts
gfx_15: moveq   #0,%d4
        moveq   #0,%d5
        move.w  clip_x0,%d4
        move.w  clip_x1,%d5
        move.w  clip_y0,%d1
        move.w  clip_y1,%d2
        rts
gfx_11: movem.l %d0-%d7/%a0-%a3,-(%sp)
        blitwait
        bsr     show_drawn
        movem.l (%sp)+,%d0-%d7/%a0-%a3
        rts
gfx_0a: movem.l %d0-%d2/%a1,-(%sp)      | colours d2.. from a0, d1 of them
        lea     cop_colours+2,%a1
        tst.w   %d1
        ble.s   2f                      | the border only: here it is always colour 0
1:      cmp.w   #4,%d2
        bge.s   2f
        move.w  (%a0)+,%d0
        bsr.s   colour
        move.w  %d2,%d7
        lsl.w   #2,%d7
        move.w  %d0,(%a1,%d7.w)
        addq.w  #1,%d2
        subq.w  #1,%d1
        bgt.s   1b
2:      movem.l (%sp)+,%d0-%d2/%a1
        rts
colour: movem.l %d1/%d2,-(%sp)          | bits 0-2 red, 3-5 green, 6-8 blue to Amiga 4 bits each
        moveq   #0,%d2
        moveq   #2,%d7
1:      move.w  %d0,%d1
        and.w   #7,%d1
        lsl.w   #1,%d1
        btst    #3,%d1
        beq.s   2f
        addq.w  #1,%d1
2:      lsl.w   #4,%d2
        or.w    %d1,%d2
        lsr.w   #3,%d0
        dbra    %d7,1b
        move.w  %d2,%d0
        movem.l (%sp)+,%d1/%d2
        rts
gfx_1e: movem.l %d0-%d6/%a4/%a5,-(%sp)  | the whole picture in pattern bx
        lea     plain,%a5
        move.w  %d3,%d2
        cmp.w   (%a5),%d2
        beq.s   1f
        bsr     new_colour
1:      move.l  2(%a5),%d2
        moveq   #0,%d0
        moveq   #0,%d6
        move.w  clip_x1,%d1
        addq.w  #1,%d1
        move.w  clip_y1,%d5
        addq.w  #1,%d5
        move.l  dest,%a4
        bsr     fill
        movem.l (%sp)+,%d0-%d6/%a4/%a5
        rts

| ---- rectangles: d1 of them at a0 (colour, x, y, w, h), moved by d4, d5 ----
gfx_09: tst.w   %d1
        ble     9f
        movem.l %d0-%d6/%a3-%a5,-(%sp)
        move.l  %a0,%d0
        btst    #0,%d0
        beq.s   2f
        lea     odd_rects,%a3           | the panel's eight and one more are at odd addresses
        move.w  %d1,%d2
        mulu    #5,%d2
        subq.w  #1,%d2
1:      jbsr    odd_load
        move.w  %d7,(%a3)+
        addq.l  #2,%a0
        dbra    %d2,1b
        lea     odd_rects,%a0
2:
        move.l  %a0,%a3
        move.w  %d1,-(%sp)
        move.w  %d4,-(%sp)
        move.w  %d5,-(%sp)              | 0 y, 2 x, 4 count
1:      movem.w (%a3)+,%d2/%d3/%d4/%d5/%d6
        move.w  %d3,%d0
        add.w   2(%sp),%d0
        move.w  %d0,%d1
        add.w   %d5,%d1                 | right
        move.w  %d6,%d5
        move.w  %d4,%d6
        add.w   (%sp),%d6               | top
        add.w   %d6,%d5                 | bottom
        cmp.w   clip_x0,%d0
        bge.s   2f
        move.w  clip_x0,%d0
2:      cmp.w   clip_x1,%d1
        ble.s   2f
        move.w  clip_x1,%d1
        addq.w  #1,%d1
2:      cmp.w   clip_y0,%d6
        bge.s   2f
        move.w  clip_y0,%d6
2:      cmp.w   clip_y1,%d5
        ble.s   2f
        move.w  clip_y1,%d5
        addq.w  #1,%d5
2:      cmp.w   %d0,%d1
        ble.s   3f
        sub.w   %d6,%d5
        ble.s   3f
        lea     last_colour,%a5
        cmp.w   (%a5),%d2
        beq.s   2f
        bsr     new_colour
2:      move.l  2(%a5),%d2
        move.l  dest,%a4
        cmp.w   #0x100,mode
        bhs.s   4f
        bsr     fill
3:      subq.w  #1,4(%sp)
        bne     1b
        addq.l  #6,%sp
        movem.l (%sp)+,%d0-%d6/%a3-%a5
9:      rts
4:      bsr.s   odd_fill
        bra.s   3b
| The same with colour 0 left out, or with exclusive or: always two blits.
odd_fill:
        move.w  %d2,%d3
        swap    %d2
        or.w    %d2,%d3                 | the dots that are not colour 0
        swap    %d2
        move.w  %d3,odd_dots
        add.w   %d6,%d6
        lea     rows,%a5
        add.w   (%a5,%d6.w),%a4
        subq.w  #1,%d1
        moveq   #15,%d6
        and.w   %d0,%d6
        add.w   %d6,%d6
        lea     left_mask,%a5
        move.w  (%a5,%d6.w),%d3
        swap    %d3
        moveq   #15,%d6
        and.w   %d1,%d6
        add.w   %d6,%d6
        move.w  right_mask-left_mask(%a5,%d6.w),%d3
        lsr.w   #4,%d0
        lsr.w   #4,%d1
        sub.w   %d0,%d1
        addq.w  #1,%d1
        add.w   %d0,%d0
        lea     2(%a4,%d0.w),%a4
        lsl.w   #6,%d5
        add.w   %d1,%d5
        moveq   #LINE,%d4
        sub.w   %d1,%d4
        sub.w   %d1,%d4
        move.l  #0x03ca0000,%d1
        cmp.b   #3,mode+1
        bne.s   1f
        move.l  #0x036a0000,%d1
1:      moveq   #1,%d6
1:      swap    %d2
        blitwait
        move.l  %d1,BLTCON0(%a6)
        move.l  %d3,BLTAFWM(%a6)
        move.w  odd_dots,BLTADAT(%a6)
        move.w  %d2,BLTBDAT(%a6)
        move.w  %d4,BLTCMOD(%a6)
        move.w  %d4,BLTDMOD(%a6)
        move.l  %a4,BLTCPT(%a6)
        move.l  %a4,BLTDPT(%a6)
        move.w  %d5,BLTSIZE(%a6)
        lea     ROW(%a4),%a4
        dbra    %d6,1b
        rts

| ---- lines: d1 points at a0 (x, y), moved by d4, d5, in colour d2; the high byte of d2 is 2 for one line on to the next, 3 for pairs ----
gfx_0d: movem.l %d0-%d7/%a0-%a5,-(%sp)
        move.l  %a0,%a4
        move.w  %d2,%d3
        and.w   #3,%d3
        mulu    #0x5555,%d3
        move.w  %d3,one_rect
        move.w  %d4,line_move
        move.w  %d5,line_move+2
        moveq   #4,%d3
        btst    #8,%d2
        beq.s   1f
        moveq   #8,%d3
1:      move.w  %d3,line_step
        lsr.w   #2,%d3
        move.w  %d1,-(%sp)
2:      cmp.w   #2,(%sp)
        blt     9f
        movem.w (%a4),%d0-%d3
        add.w   line_step,%a4
        movem.w line_move,%d4/%d5
        add.w   %d4,%d0
        add.w   %d4,%d2
        add.w   %d5,%d1
        add.w   %d5,%d3
| all of it on one side of the window?
        cmp.w   clip_x0,%d0
        bge.s   3f
        cmp.w   clip_x0,%d2
        blt     8f
3:      cmp.w   clip_x1,%d0
        ble.s   3f
        cmp.w   clip_x1,%d2
        bgt     8f
3:      cmp.w   clip_y0,%d1
        bge.s   3f
        cmp.w   clip_y0,%d3
        blt     8f
3:      cmp.w   clip_y1,%d1
        ble.s   3f
        cmp.w   clip_y1,%d3
        bgt     8f
3:      cmp.w   %d0,%d2
        beq.s   4f
        cmp.w   %d1,%d3
        bne.s   slanted
4:      cmp.w   %d0,%d2                 | level or upright: a thin rectangle
        bge.s   3f
        exg     %d0,%d2
3:      cmp.w   %d1,%d3
        bge.s   3f
        exg     %d1,%d3
3:      sub.w   %d0,%d2
        addq.w  #1,%d2
        sub.w   %d1,%d3
        addq.w  #1,%d3
        lea     one_rect,%a0
        movem.w %d0-%d3,2(%a0)
        moveq   #1,%d1
        moveq   #0,%d4
        moveq   #0,%d5
        jbsr    gfx_09
8:      move.w  line_step,%d0
        lsr.w   #2,%d0
        sub.w   %d0,(%sp)
        bra     2b
9:      addq.l  #2,%sp
        movem.l (%sp)+,%d0-%d7/%a0-%a5
        rts
| dot by dot, by the same steps as the original's model
slanted:
        blitwait
        move.w  #1,%a2
        move.w  %d2,%d4
        ext.l   %d4
        move.w  %d0,%d7
        ext.l   %d7
        sub.l   %d7,%d4
        bpl.s   1f
        neg.l   %d4
        move.w  #-1,%a2
1:      move.w  #1,%a3
        move.w  %d3,%d5
        ext.l   %d5
        move.w  %d1,%d7
        ext.l   %d7
        sub.l   %d7,%d5
        bpl.s   1f
        neg.l   %d5
        move.w  #-1,%a3
1:      neg.l   %d5
        move.l  %d4,%d6
        add.l   %d5,%d6
1:      cmp.w   clip_x0,%d0
        blt.s   3f
        cmp.w   clip_x1,%d0
        bgt.s   3f
        cmp.w   clip_y0,%d1
        blt.s   3f
        cmp.w   clip_y1,%d1
        bgt.s   3f
        move.w  %d1,%d7
        add.w   %d7,%d7
        lea     rows,%a0
        move.w  (%a0,%d7.w),%d7
        move.l  dest,%a0
        lea     2(%a0,%d7.w),%a0
        move.w  %d0,%d7
        lsr.w   #3,%d7
        add.w   %d7,%a0
        move.w  %d0,%d7
        not.w   %d7
        bset    %d7,(%a0)
        btst    #0,one_rect+1
        bne.s   2f
        bclr    %d7,(%a0)
2:      bset    %d7,ROW(%a0)
        btst    #1,one_rect+1
        bne.s   3f
        bclr    %d7,ROW(%a0)
3:      cmp.w   %d0,%d2
        bne.s   3f
        cmp.w   %d1,%d3
        beq     8b
3:      move.l  %d6,%d7
        add.l   %d7,%d7
        cmp.l   %d5,%d7
        blt.s   3f
        add.l   %d5,%d6
        add.w   %a2,%d0
3:      cmp.l   %d4,%d7
        bgt.s   1b
        add.l   %d4,%d6
        add.w   %a3,%d1
        bra   1b

| ---- filled ellipses: d1 of them at a0 (x, y, half width, half height and four more), moved by d4, d5; one colour, the low byte of d2 ----
gfx_1a: movem.l %d0-%d7/%a0-%a5,-(%sp)
        and.w   #3,%d2
        mulu    #0x5555,%d2
        move.w  %d2,one_rect
        move.l  %a0,%a4
        move.w  %d1,-(%sp)
1:      lea     oval,%a5                | they are at odd addresses
        moveq   #3,%d2
        move.l  %a4,%a0
2:      jbsr    odd_load
        move.w  %d7,(%a5)+
        addq.l  #2,%a0
        dbra    %d2,2b
        movem.w oval,%d0-%d3
        lea     16(%a4),%a4
        add.w   %d4,%d0
        add.w   %d5,%d1
        movem.w %d0/%d1,oval
        move.w  %d3,%a3                 | the row, from the outermost
        add.w   %d2,%d2
        addq.w  #1,%d2                  | twice the width and one
        add.w   %d3,%d3
        addq.w  #1,%d3
        movem.w %d2/%d3,oval+4
        moveq   #0,%d6                  | half this row
2:      movem.w oval+4,%d2/%d3
        move.w  %a3,%d7                 | a dot x is in it while (2x h)2 <= (w h)2 - (2y w)2
        add.w   %d7,%d7
        mulu    %d2,%d7
        mulu    %d7,%d7
        move.w  %d2,%d0
        mulu    %d3,%d0
        mulu    %d0,%d0
        sub.l   %d7,%d0
3:      move.w  %d6,%d7
        addq.w  #1,%d7
        add.w   %d7,%d7
        mulu    %d3,%d7
        mulu    %d7,%d7
        cmp.l   %d0,%d7
        bhi.s   4f
        addq.w  #1,%d6
        bra.s   3b
4:      movem.w oval,%d0/%d1
        sub.w   %d6,%d0
        move.w  %d6,%d2
        add.w   %d2,%d2
        addq.w  #1,%d2
        sub.w   %a3,%d1
        moveq   #1,%d3
        lea     one_rect,%a0
        movem.w %d0-%d3,2(%a0)
        moveq   #1,%d1
        movem.l %d4/%d5,-(%sp)
        moveq   #0,%d4
        moveq   #0,%d5
        jbsr    gfx_09
        lea     one_rect,%a0
        move.w  oval+2,%d0
        add.w   %a3,%d0
        move.w  %d0,4(%a0)
        jbsr    gfx_09
        movem.l (%sp)+,%d4/%d5
        subq.w  #1,%a3
        move.w  %a3,%d0
        bpl.s   2b
        subq.w  #1,(%sp)
        bne     1b
        addq.l  #2,%sp
        movem.l (%sp)+,%d0-%d7/%a0-%a5
        rts

| ---- pictures: d1 of them at a0, moved by d4, d5; d2 bit 0 upside down ----
| 0 offset, 2 segment, 4 bytes a line, 6 x and 8 y in the source, 10 x, 12 y, 14 w, 16 h, 18 colour mask
gfx_08: tst.w   %d1
        ble     9f
        movem.l %d0-%d6/%a1-%a5,-(%sp)
        and.w   #1,%d2
        move.w  %d2,upside
        move.w  %d1,-(%sp)
        move.l  %a0,%a3
1:      tst.w   14(%a3)
        ble     8f
        tst.w   16(%a3)
        ble     8f
        movem.w %d4/%d5,-(%sp)
        bsr.s   sprite
        movem.w (%sp)+,%d4/%d5
8:      lea     20(%a3),%a3
        subq.w  #1,(%sp)
        bne.s   1b
        addq.l  #2,%sp
        movem.l (%sp)+,%d0-%d6/%a1-%a5
9:      rts

sprite: add.w   10(%a3),%d4             | screen x
        add.w   12(%a3),%d5             | screen y
        cmp.w   clip_x1,%d4
        bgt.s   9b
        cmp.w   clip_y1,%d5
        bgt.s   9b
        move.w  %d4,%d0
        add.w   14(%a3),%d0
        cmp.w   clip_x0,%d0
        ble.s   9b
        move.w  %d5,%d0
        add.w   16(%a3),%d0
        cmp.w   clip_y0,%d0
        ble.s   9b
        cmp.w   #G_scope_bitmap,(%a3)
        bne.s   1f
        cmp.w   #0x0a28,2(%a3)
        beq     copy_scope
| find it in Amiga form
1:      move.w  (%a3),%d0
        lsr.w   #1,%d0
        add.w   6(%a3),%d0
        move.w  8(%a3),%d1
        lsl.w   #2,%d1
        add.w   %d1,%d0
        move.w  14(%a3),%d1
        lsl.w   #3,%d1
        add.w   %d1,%d0
        and.w   #0xff,%d0
        lsl.w   #2,%d0
        lea     buckets,%a5
        add.w   %d0,%a5
        movem.l (%a3),%d0/%d1           | offset:segment, stride:sx
        move.w  8(%a3),%d2
        swap    %d2
        move.w  14(%a3),%d2             | sy:w
        move.w  16(%a3),%d3
        swap    %d3
        move.w  18(%a3),%d3             | h:mask
        move.w  upside,%d6
        swap    %d6
        move.w  mode,%d6
        clr.b   %d6                     | upside:transparent
        move.l  (%a5),%d7
1:      beq.s   3f
        move.l  %d7,%a4
        move.l  (%a4),%d7
        cmp.l   4(%a4),%d0
        bne.s   2f
        cmp.l   8(%a4),%d1
        bne.s   2f
        cmp.l   12(%a4),%d2
        bne.s   2f
        cmp.l   16(%a4),%d3
        bne.s   2f
        cmp.l   20(%a4),%d6
        beq.s   found
2:      tst.l   %d7
        bra.s   1b
3:      bsr     convert                 | makes the entry a4
| entry: 0 next, 4 key, 24 pixels to the left of the picture.w, 26 words a row.w, 28 lines.w, 30 bytes of picture.w, 32 picture, then masks
found:  move.w  28(%a4),%d3             | lines
        move.w  26(%a4),%d2             | words
        lea     32(%a4),%a0             | picture
        move.l  %a0,%a1
        add.w   30(%a4),%a1             | mask
        sub.w   24(%a4),%d4
        moveq   #0,%d6                  | to skip in the source
| cut above and below
        move.w  clip_y0,%d0
        sub.w   %d5,%d0
        ble.s   1f
        sub.w   %d0,%d3
        add.w   %d0,%d5
        mulu    %d2,%d0
        lsl.l   #2,%d0                  | two rows of words a line
        add.l   %d0,%a0
        add.l   %d0,%a1
1:      move.w  clip_y1,%d0
        addq.w  #1,%d0
        sub.w   %d5,%d0
        cmp.w   %d3,%d0
        bge.s   1f
        move.w  %d0,%d3
1:      tst.w   %d3
        ble     9f
| whole words left and right: one word may lie outside on either side
        moveq   #15,%d7
        and.w   %d4,%d7                 | shift
        asr.w   #4,%d4                  | first word, from -1
        moveq   #-1,%d1
        move.w  #21,past_word
        clr.w   edged
        tst.w   clip_x0
        bne.s   2f
        cmp.w   #319,clip_x1
        beq.s   3f
        cmp.l   #scope,dest             | too wide does no harm there
        beq.s   3f
2:      move.w  #1,edged                | a window: whole words here, single dots in keep_edges
        move.w  clip_x0,%d1
        lsr.w   #4,%d1
        subq.w  #1,%d1
        move.w  clip_x1,%d0
        lsr.w   #4,%d0
        addq.w  #1,%d0
        move.w  %d0,past_word
3:      moveq   #0,%d0                  | words left out of every row
        cmp.w   %d1,%d4
        bge.s   1f
        move.w  %d1,%d0
        sub.w   %d4,%d0
        move.w  %d1,%d4
        sub.w   %d0,%d2
        ble     9f
        add.w   %d0,%a0
        add.w   %d0,%a0
        add.w   %d0,%a1
        add.w   %d0,%a1
1:      move.w  past_word,%d1
        sub.w   %d4,%d1                 | words to the right guard
        cmp.w   %d2,%d1
        bge.s   1f
        add.w   %d2,%d0
        sub.w   %d1,%d0
        move.w  %d1,%d2
1:      tst.w   %d2
        ble     9f
        add.w   %d0,%d0                 | modulo of the source
        move.l  dest,%a2
        add.w   %d5,%d5
        lea     rows,%a5
        add.w   (%a5,%d5.w),%a2
        tst.w   edged
        beq.s   1f
        bsr     keep_edges
1:      add.w   %d4,%d4
        lea     2(%a2,%d4.w),%a2
        moveq   #ROW,%d1
        sub.w   %d2,%d1
        sub.w   %d2,%d1
        lsl.w   #7,%d3                  | two planes
        add.w   %d2,%d3
        moveq   #-1,%d6                 | the blitter shifts a line's last dots into the next line: when the
        lsl.w   %d7,%d6                 | right side is cut off, leave them out
        ror.w   #4,%d7
        move.w  %d7,%d4
        swap    %d7
        move.w  %d4,%d7                 | shift for B
        cmp.b   #3,mode+1
        beq.s   2f
        or.l    #0x0fca0000,%d7
        bra.s   3f
2:      or.l    #0x0f6a0000,%d7
3:      blitwait
        move.l  %d7,BLTCON0(%a6)
        move.l  %d6,BLTAFWM(%a6)
        move.w  %d0,BLTAMOD(%a6)
        move.w  %d0,BLTBMOD(%a6)
        move.w  %d1,BLTCMOD(%a6)
        move.w  %d1,BLTDMOD(%a6)
        move.l  %a1,BLTAPT(%a6)
        move.l  %a0,BLTBPT(%a6)
        move.l  %a2,BLTCPT(%a6)
        move.l  %a2,BLTDPT(%a6)
        move.w  %d3,BLTSIZE(%a6)
        tst.w   edged
        bne     give_edges
9:      rts
| Up to three columns of words around the window's sides are kept, d3 lines from line a2, and then the dots outside put back.
keep_edges:
        movem.l %d0-%d4/%d7/%a0-%a3,-(%sp)
        blitwait
        lea     edges,%a0
        add.w   %d3,%d3                 | planes
        move.w  %d3,(%a0)+
        lea     2(%a2),%a2
        lea     left_mask,%a3
        move.w  clip_x0,%d0
        beq.s   2f
        moveq   #15,%d1
        and.w   %d0,%d1
        add.w   %d1,%d1
        move.w  (%a3,%d1.w),%d1
        lsr.w   #4,%d0
        add.w   %d0,%d0
        beq.s   1f
        moveq   #-1,%d2
        subq.w  #2,%d0
        bsr.s   8f
        addq.w  #2,%d0
1:      move.w  %d1,%d2
        not.w   %d2
        bsr.s   8f
2:      move.w  clip_x1,%d0
        cmp.w   #319,%d0
        beq.s   3f
        moveq   #15,%d1
        and.w   %d0,%d1
        add.w   %d1,%d1
        move.w  right_mask-left_mask(%a3,%d1.w),%d2
        not.w   %d2
        lsr.w   #4,%d0
        add.w   %d0,%d0
        bsr.s   8f
3:      clr.l   (%a0)
        movem.l (%sp)+,%d0-%d4/%d7/%a0-%a3
        rts
8:      lea     (%a2,%d0.w),%a1         | one column: where, which dots, the words
        move.l  %a1,(%a0)+
        move.w  %d2,(%a0)+
        move.w  %d3,%d4
        subq.w  #1,%d4
9:      move.w  (%a1),%d7
        and.w   %d2,%d7
        move.w  %d7,(%a0)+
        lea     ROW(%a1),%a1
        dbra    %d4,9b
        rts
give_edges:
        blitwait
        lea     edges,%a0
        move.w  (%a0)+,%d3
        subq.w  #1,%d3
1:      move.l  (%a0)+,%d0
        beq.s   3f
        move.l  %d0,%a1
        move.w  (%a0)+,%d2
        not.w   %d2
        move.w  %d3,%d4
2:      move.w  (%a1),%d0
        and.w   %d2,%d0
        or.w    (%a0)+,%d0
        move.w  %d0,(%a1)
        lea     ROW(%a1),%a1
        dbra    %d4,2b
        bra.s   1b
3:      rts

| the scanner's picture is in Amiga form already: 80 x 40, onto the panel
copy_scope:
        moveq   #15,%d7
        and.w   %d4,%d7
        move.w  %d7,%d1
        lea     left_mask,%a5
        add.w   %d7,%d7
        move.w  (%a5,%d7.w),%d3
        swap    %d3
        add.w   #79,%d1                 | last pixel
        moveq   #15,%d2
        and.w   %d1,%d2
        add.w   %d2,%d2
        move.w  right_mask-left_mask(%a5,%d2.w),%d3
        lsr.w   #4,%d1
        addq.w  #1,%d1                  | words
        lsl.w   #8,%d7
        lsl.w   #3,%d7                  | shift << 12
        or.l    #0x07ca0000,%d7
        move.l  dest,%a2
        add.w   %d5,%d5
        lea     rows,%a5
        add.w   (%a5,%d5.w),%a2
        asr.w   #4,%d4
        add.w   %d4,%d4
        lea     2(%a2,%d4.w),%a2
        moveq   #ROW,%d0
        sub.w   %d1,%d0
        sub.w   %d1,%d0
        add.w   #80*64,%d1
        blitwait
        move.l  %d7,BLTCON0(%a6)
        move.l  %d3,BLTAFWM(%a6)
        move.w  #-1,BLTADAT(%a6)
        move.w  %d0,BLTBMOD(%a6)
        move.w  %d0,BLTCMOD(%a6)
        move.w  %d0,BLTDMOD(%a6)
        move.l  #scope+2,BLTBPT(%a6)
        move.l  %a2,BLTCPT(%a6)
        move.l  %a2,BLTDPT(%a6)
        move.w  %d1,BLTSIZE(%a6)
        rts

| Make a sprite's Amiga form: both planes line by line, then its mask twice a line.  Key in d0-d3/d6, bucket a5, answer a4.
| The oldest sprites make room for new ones.  The missile's outline is new every time and is not kept.
convert:
        movem.l %d0-%d7/%a0-%a3/%a5,-(%sp)
        move.w  %d1,%d4                 | sx: start on a word, up to 7 pixels early
        and.w   #7,%d4
        move.w  %d4,early
        move.w  14(%a3),%d5
        add.w   %d4,%d5                 | width with those
        move.w  %d5,%d7
        add.w   #15,%d7
        lsr.w   #4,%d7                  | words with dots
        move.w  %d7,dot_words
        addq.w  #1,%d7                  | and an empty one to shift into
        move.w  16(%a3),%d4
        mulu    %d7,%d4
        lsl.l   #2,%d4                  | bytes of picture; as many of mask
        move.w  %d4,picture_bytes
        lea     scratch,%a4
        cmp.w   #G_missile_bitmap,(%a3)
        bne.s   1f
        cmp.w   #0x0a28,2(%a3)
        bne.s   1f
        blitwait                        | the last one may still be on its way
        bra.s   2f
1:      add.l   %d4,%d4
        moveq   #32,%d5
        add.l   %d5,%d4
        bsr     room
2:      movem.l (%sp),%d0-%d3
        move.l  %d0,4(%a4)
        move.l  %d1,8(%a4)
        move.l  %d2,12(%a4)
        move.l  %d3,16(%a4)
        move.l  %d6,20(%a4)
        move.w  early,24(%a4)
        move.w  %d7,26(%a4)
        move.w  16(%a3),28(%a4)
        move.w  picture_bytes,30(%a4)
        cmp.l   #scratch,%a4
        beq.s   1f
        move.l  (%a5),(%a4)
        move.l  %a4,(%a5)
1:
| masks for the first and the last word
        move.w  early,%d0
        add.w   %d0,%d0
        lea     left_mask,%a0
        move.w  (%a0,%d0.w),first_mask
        move.w  14(%a3),%d0
        add.w   early,%d0
        subq.w  #1,%d0
        and.w   #15,%d0
        add.w   %d0,%d0
        move.w  right_mask-left_mask(%a0,%d0.w),last_mask
| the colour mask counts from the picture's first pixel
        move.w  18(%a3),%d2
        lea     tint,%a5
        bsr     new_colour
        move.w  early,%d1
        movem.w 2(%a5),%d2/%d3
        ror.w   %d1,%d2
        ror.w   %d1,%d3
        movem.w %d2/%d3,tint_now
| where it comes from
        moveq   #0,%d0
        move.w  2(%a3),%d0
        lsl.l   #4,%d0
        moveq   #0,%d1
        move.w  (%a3),%d1
        add.l   %d1,%d0
        sub.l   #0xa280,%d0
        add.l   #game_memory,%d0
        move.l  %d0,%a0
        move.w  8(%a3),%d1
        mulu    4(%a3),%d1
        add.l   %d1,%a0
        move.w  6(%a3),%d1
        lsr.w   #3,%d1
        add.w   %d1,%d1
        add.w   %d1,%a0
        move.w  4(%a3),%d6
        tst.w   upside
        beq.s   1f
        move.w  16(%a3),%d1
        subq.w  #1,%d1
        mulu    %d6,%d1
        add.l   %d1,%a0
        neg.w   %d6
1:      ext.l   %d6
        move.l  %d6,source_step
        lea     32(%a4),%a2             | picture
        move.l  %a2,%a3
        add.w   30(%a4),%a3             | mask
        move.w  26(%a4),%d7
        add.w   %d7,%d7
        move.w  28(%a4),lines_left
        lea     spread,%a5
        lea     tint_now,%a1
        move.w  %d7,%d6
line:   move.l  %a0,-(%sp)
        move.w  dot_words,%d7
        move.w  first_mask,%d5
1:      moveq   #0,%d2                  | sixteen pixels; the first four of a word are in its low byte, at the odd address
        move.b  1(%a0),%d2
        add.w   %d2,%d2
        move.w  (%a5,%d2.w),%d0         | plane 0 in the high byte, plane 1 in the low one
        lsl.w   #4,%d0
        moveq   #0,%d2
        move.b  (%a0)+,%d2
        addq.l  #1,%a0
        add.w   %d2,%d2
        or.w    (%a5,%d2.w),%d0
        moveq   #0,%d2
        move.b  1(%a0),%d2
        add.w   %d2,%d2
        move.w  (%a5,%d2.w),%d1
        lsl.w   #4,%d1
        moveq   #0,%d2
        move.b  (%a0)+,%d2
        addq.l  #1,%a0
        add.w   %d2,%d2
        or.w    (%a5,%d2.w),%d1
        move.b  %d0,%d3
        lsl.w   #8,%d3
        move.b  %d1,%d3                 | plane 1
        lsr.w   #8,%d1
        move.b  %d1,%d0                 | plane 0
        subq.w  #1,%d7
        bne.s   2f
        and.w   last_mask,%d5
2:      and.w   (%a1),%d0
        and.w   2(%a1),%d3
        and.w   %d5,%d0
        and.w   %d5,%d3
        tst.b   22(%a4)                 | transparent?
        beq.s   2f
        move.w  %d0,%d5
        or.w    %d3,%d5
2:      move.w  %d3,(%a2,%d6.w)
        move.w  %d0,(%a2)+
        move.w  %d5,(%a3,%d6.w)
        move.w  %d5,(%a3)+
        moveq   #-1,%d5
        tst.w   %d7
        bne.s   1b
        clr.w   (%a2,%d6.w)             | the empty word
        clr.w   (%a2)+
        clr.w   (%a3,%d6.w)
        clr.w   (%a3)+
        add.w   %d6,%a2
        add.w   %d6,%a3
        move.l  (%sp)+,%a0
        add.l   source_step,%a0
        subq.w  #1,lines_left
        bne     line
        movem.l (%sp)+,%d0-%d7/%a0-%a3/%a5
        rts

| d4 bytes in the cache: a4.  Starting over at the front forgets everything; that is rare enough to be simple.
room:   move.l  cache_next,%a4
        lea     (%a4,%d4.l),%a0
        cmp.l   #cache+CACHE,%a0
        bls.s   2f
        addq.w  #1,cache_turns
        blitwait
        lea     buckets,%a4
        moveq   #63,%d5
1:      clr.l   (%a4)+
        clr.l   (%a4)+
        clr.l   (%a4)+
        clr.l   (%a4)+
        dbra    %d5,1b
        lea     cache,%a4
        lea     (%a4,%d4.l),%a0
2:      move.l  %a0,cache_next
        rts

| ==== the Mindset's sound chip, mode 2: see port/csp.h ====
| The chip goes round one loop: a sample for each of three waves, then one of 32 slow jobs.  Here a buffer is BLOCKS times 32 samples;
| the slow jobs are done at the start of each 32.  Both Amiga channels play the same buffer, for one sound left and right.
sound_start:
        lea     sine,%a1                | a whole wave from the quarter
        lea     quarter,%a0
        moveq   #64,%d1
        moveq   #0,%d0
1:      move.b  (%a0,%d0.w),%d2
        move.b  %d2,(%a1,%d0.w)
        move.w  #128,%d3
        sub.w   %d0,%d3
        move.b  %d2,(%a1,%d3.w)
        not.b   %d2
        lea     128(%a1),%a2
        move.b  %d2,(%a2,%d0.w)
        move.w  #256,%d3
        sub.w   %d0,%d3
        cmp.w   #256,%d3
        beq.s   2f
        move.b  %d2,(%a1,%d3.w)
2:      addq.w  #1,%d0
        dbra    %d1,1b
        lea     waves,%a0               | the wave in 65 loudnesses
        moveq   #0,%d0
1:      move.w  %d0,%d1
        mulu    #141,%d1
        moveq   #0,%d2
2:      moveq   #0,%d3
        move.b  (%a1,%d2.w),%d3
        sub.w   #128,%d3
        muls    %d1,%d3
        add.l   #0x2000,%d3
        lsl.l   #2,%d3
        swap    %d3
        move.b  %d3,(%a0)+
        addq.b  #1,%d2
        bne.s   2b
        addq.w  #1,%d0
        cmp.w   #65,%d0
        bne.s   1b
        lea     share_22,%a0            | loudness of each volume: share of the loop, times 256
        lea     shares,%a2
        moveq   #3,%d3
1:      move.w  (%a2)+,%d0
        moveq   #0,%d1
2:      move.w  %d1,%d2
        mulu    %d0,%d2
        lsr.l   #8,%d2
        move.w  %d2,(%a0)+
        addq.b  #1,%d1
        bne.s   2b
        dbra    %d3,1b
        lea     hiss,%a0                | noise whose bits are not set equally often, as in the original
        move.w  #HISS-1,%d1
        move.l  #0x12345678,%d2
1:      lea     often,%a2
        moveq   #7,%d3
2:      move.l  %d2,%d4                 | a shift register of 31 bits, eight steps a time
        lsl.l   #3,%d4
        eor.l   %d2,%d4
        rol.l   #8,%d4
        lsl.l   #8,%d2
        move.b  %d4,%d2
        lsr.b   #1,%d0
        cmp.b   (%a2)+,%d4
        bcc.s   3f
        or.b    #0x80,%d0
3:      dbra    %d3,2b
        move.b  %d0,(%a0)+
        dbra    %d1,1b
        lea     hiss,%a0                | all the places added up: noise without any pitch left
        lea     white,%a2
        move.w  #HISS-1,%d1
        moveq   #0,%d0
1:      add.b   (%a0)+,%d0
        move.b  %d0,(%a2)+
        dbra    %d1,1b
        move.w  #-1,hum_place
        move.w  #-1,hum_plays
        lea     chip,%a0
        move.w  #0xffff,20(%a0)
        move.w  #0x1234,random
        move.w  #0x00ff,ADKCON(%a6)
        move.l  #buffers,%d0
        move.l  %d0,playing
        move.l  %d0,AUD0(%a6)
        move.l  %d0,AUD0+16(%a6)
        move.l  #BLOCKS*16*0x10000,%d0
        move.w  rate_period,%d0
        move.l  %d0,AUD0+4(%a6)
        move.l  %d0,AUD0+20(%a6)
        moveq   #64,%d0
        move.w  %d0,AUD0+8(%a6)
        move.w  %d0,AUD0+24(%a6)
        move.w  #0x8203,DMACON(%a6)
        rts
quiet:  moveq   #0,%d0
        move.w  %d0,AUD0+40(%a6)
        move.w  %d0,AUD0+56(%a6)
        move.w  #0x0080,INTENA(%a6)     | nothing more to fill
volume: move.w  %d0,AUD0+8(%a6)
        move.w  %d0,AUD0+24(%a6)
        rts

| The game sets registers: d3 has a bit for each group, a0 is where they are.
sound_write:
        movem.l %d0-%d4/%a1/%a2,-(%sp)
        lea     chip,%a1
        lea     groups,%a2
        moveq   #0,%d4
1:      moveq   #0,%d0
        move.b  (%a2,%d4.w),%d0
        moveq   #0,%d1
        move.b  1(%a2,%d4.w),%d1
        lsr.w   #1,%d3
        bcc.s   3f
2:      move.w  %d0,%d2                 | the bytes of each word are swapped in the game's memory
        eor.w   #1,%d2
        move.b  (%a0,%d2.w),(%a1,%d0.w)
        addq.w  #1,%d0
        cmp.w   %d1,%d0
        bne.s   2b
        cmp.w   #9,%d4
        bcc.s   3f
        cmp.w   #6,%d4
        bcc.s   4f
        cmp.w   #5,%d4
        beq.s   3f
        subq.w  #2,%d4
        bcc.s   5f
        addq.w  #2,%d4
        bne.s   3f
        move.b  (%a1),GO(%a1)
        bra.s   3f
5:      add.w   %d4,%d4                 | a pitch: low byte first
        move.b  2(%a1,%d4.w),FREQ+1(%a1,%d4.w)
        move.b  3(%a1,%d4.w),FREQ(%a1,%d4.w)
        lsr.w   #1,%d4
        addq.w  #2,%d4
        bra.s   3f
4:      move.b  4(%a1,%d4.w),VOLUME-6(%a1,%d4.w)
3:      addq.w  #1,%d4
        tst.w   %d3
        bne.s   1b
        movem.l (%sp)+,%d0-%d4/%a1/%a2
        rts

| ==== the title: credits for three seconds, then the picture with its music ====
| Fire or any key: fly.  Left mouse button: the battle test.
pressed:                                | fire, mouse, or a key going down: Z set.  Changes d0, d1.
        btst    #3,0xbfed01             | has the keyboard sent something?
        beq     any_button
        move.b  0xbfec01,%d1
        or.b    #0x40,0xbfee01          | say that it was read, for at least 85 microseconds
        move.w  #150,%d0
1:      dbra    %d0,1b
        and.b   #0xbf,0xbfee01
        btst    #0,%d1                  | the bits come upside down, "key let go" last; so do the two codes sent at power on
        beq     any_button
        moveq   #0,%d0
        rts
any_button:                             | fire, or anything on a CD32 pad
        bsr     fire
        beq.s   9f
        move.l  %d2,-(%sp)
        bsr     read_pad
        move.l  (%sp)+,%d2
        tst.w   %d0
        sle     %d0                     | none, or no pad: Z clear
        tst.b   %d0
9:      rts
credits:
        move.w  TITLE,%d0
        bsr     colour
        move.w  %d0,title_colours+2
        move.w  TITLE+8,%d0             | colour 4, here the only plane's
        bsr     colour
        move.w  %d0,title_colours+6
        move.l  #CREDITS,%d0
        move.w  %d0,title_planes+6
        swap    %d0
        move.w  %d0,title_planes+2
        bsr     vblank
        move.l  #title_copper,COP1LC(%a6)
        move.w  %d0,COPJMP1(%a6)
        move.w  #0x8380,DMACON(%a6)
        rts
title:
1:      bsr     vblank
        bsr     pressed
        beq.s   2f
        move.w  fields,%d0
        cmp.w   rate_credits,%d0
        blt.s   1b
2:      bsr     vblank
        move.w  #0x4200,title_depth
        lea     TITLE,%a0
        lea     title_colours+2,%a1
        moveq   #15,%d3
1:      move.w  (%a0)+,%d0
        bsr     colour
        move.w  %d0,(%a1)
        addq.l  #4,%a1
        dbra    %d3,1b
        lea     title_planes+2,%a1
        move.l  #PICTURE,%d1
        moveq   #3,%d3
1:      move.w  %d1,4(%a1)
        swap    %d1
        move.w  %d1,(%a1)
        swap    %d1
        add.l   #8000,%d1
        addq.l  #8,%a1
        dbra    %d3,1b
        move.w  #0x0080,INTENA(%a6)     | the sound chip's music mode, with the title's registers
        lea     chip,%a1
        lea     TITLE+34,%a0
        moveq   #25,%d0
1:      move.b  (%a0)+,(%a1)+
        dbra    %d0,1b
        lea     chip,%a1
        move.b  (%a1),GO(%a1)
        move.b  10(%a1),VOLUME(%a1)
        move.b  11(%a1),VOLUME+1(%a1)
        move.b  12(%a1),VOLUME+2(%a1)
        move.w  TITLE+32,beat_left
        move.w  #1,music
        move.w  rate_music,%d0
        move.w  %d0,AUD0+6(%a6)
        move.w  %d0,AUD0+22(%a6)
        move.w  #0x8080,INTENA(%a6)
        .globl  music_on
music_on:
1:      bsr     vblank                  | let go of a button pressed for the credits
        bsr     fire
        beq.s   1b
2:      bsr     vblank
        bsr     pressed
        bne.s   2b
        btst    #6,0xbfe001
        beq.s   1f
        move.w  #1,title_choice
1:      move.w  #0x0080,INTENA(%a6)     | the chip as it is for the flight
        clr.w   music
        lea     chip,%a0
        moveq   #22,%d0
1:      clr.w   (%a0)+
        dbra    %d0,1b
        move.w  #0xffff,chip+20
        lea     buffers,%a0
        moveq   #BLOCKS*16-1,%d0
1:      clr.l   (%a0)+
        dbra    %d0,1b
        move.w  rate_period,%d0
        move.w  %d0,AUD0+6(%a6)
        move.w  %d0,AUD0+22(%a6)
        move.w  #0x8080,INTENA(%a6)
        move.w  #0x0100,DMACON(%a6)     | a dark screen until the flight has one
1:      bsr     vblank
        bsr     fire
        beq.s   1b
        rts

| Once in 32 samples: is it time for the next beat?  A pattern is 96 bytes, three voices of eight notes (pitch, beats); 9999 ends the tune.
music_tick:
        sub.w   #256,beat_left
        bgt     9f
        move.w  TITLE+32,%d0
        add.w   %d0,beat_left
        movem.l %d3-%d5/%a0-%a3,-(%sp)
        lea     tune,%a3                | pattern, then of each voice: place, beats left
        lea     TITLE+60,%a2
        tst.w   4(%a3)
        bne.s   3f
        cmp.w   #32,2(%a3)
        blt.s   1f
        add.w   #96,(%a3)
        bra.s   2f
1:      move.w  (%a3),%d3
        add.w   2(%a3),%d3
        cmp.w   #9999,(%a2,%d3.w)
        bne.s   3f
        clr.w   (%a3)
2:      clr.w   2(%a3)
        clr.w   6(%a3)
        clr.w   10(%a3)
        move.w  (%a3),%d3
        cmp.w   #9999,(%a2,%d3.w)
        bne.s   3f
        clr.w   (%a3)
3:      move.w  (%a3)+,%d3
        lea     FREQ(%a5),%a1
        moveq   #2,%d4
4:      tst.w   2(%a3)
        beq.s   5f
        subq.w  #1,2(%a3)
        bra.s   7f
5:      move.w  %d3,%d5
        add.w   (%a3),%d5
        move.w  (%a2,%d5.w),(%a1)
        move.b  (%a5),GO(%a5)           | a note in one voice starts the envelopes of all
        move.w  2(%a2,%d5.w),%d5
        subq.w  #1,%d5
        bpl.s   6f
        moveq   #0,%d5
6:      move.w  %d5,2(%a3)
        lsl.w   #2,%d5
        addq.w  #4,%d5
        add.w   %d5,(%a3)
7:      addq.l  #4,%a3
        addq.l  #2,%a1
        add.w   #32,%d3
        dbra    %d4,4b
        movem.l (%sp)+,%d3-%d5/%a0-%a3
9:      rts

| A buffer has begun to play: fill the other one.
each_buffer:
        movem.l %d0-%d7/%a0-%a6,-(%sp)
        lea     0xdff000,%a6
        move.w  #0x0080,INTREQ(%a6)
        move.l  #buffers,%d0
        cmp.l   playing,%d0
        bne.s   1f
        add.l   #BLOCKS*32,%d0
1:      move.l  %d0,playing
        move.l  %d0,AUD0(%a6)
        move.l  %d0,AUD0+16(%a6)
        move.l  %d0,%a1
        lea     chip,%a5
        bsr     hum
        move.w  random,%d0              | where to begin in the noise
        mulu    #25173,%d0
        add.w   #13849,%d0
        move.w  %d0,random
        lsr.w   #5,%d0
        cmp.w   #HISS/2-BLOCKS*32,%d0
        bls.s   1f
        sub.w   #BLOCKS*32,%d0
1:      lea     hiss,%a2
        add.w   %d0,%a2                 | the same for both noisy voices
        moveq   #BLOCKS-1,%d7
block:  move.w  %d7,-(%sp)
        tst.w   music
        beq.s   1f
        bsr     music_tick
| the slow jobs
1:
        move.b  ENV(%a5),%d1
        moveq   #0x15,%d0
        and.b   GO(%a5),%d0             | begin a rise
        beq.s   1f
        clr.b   GO(%a5)
        or.b    %d0,%d1
        add.b   %d0,%d0
        not.b   %d0
        and.b   %d0,%d1
1:      move.b  1(%a5),%d2
        beq     no_mod
        bpl.s   1f                      | sweeps
        move.b  25(%a5),%d0
        lsl.w   #8,%d0
        move.b  24(%a5),%d0
        add.w   %d0,FREQ+2(%a5)
1:      btst    #6,%d2
        beq.s   1f
        move.b  23(%a5),%d0
        lsl.w   #8,%d0
        move.b  22(%a5),%d0
        add.w   %d0,FREQ(%a5)
1:      lea     sine,%a0                | wobbling pitch
        moveq   #0,%d0
        btst    #5,%d2
        beq.s   1f
        move.b  24(%a5),%d0
        add.b   25(%a5),%d0
        move.b  %d0,25(%a5)
        move.b  (%a0,%d0.w),FREQ+3(%a5)
1:      btst    #4,%d2
        beq.s   1f
        move.b  22(%a5),%d0
        add.b   23(%a5),%d0
        move.b  %d0,23(%a5)
        move.b  (%a0,%d0.w),FREQ+1(%a5)
1:      moveq   #7,%d0
        and.b   %d2,%d0
        beq.s   no_mod
        .irp    k,2,1,0                 | wobbling loudness
        btst    #\k,%d2
        beq.s   1f
        moveq   #0,%d0
        move.b  14+2*\k(%a5),%d0
        add.b   15+2*\k(%a5),%d0
        move.b  %d0,15+2*\k(%a5)
        move.b  (%a0,%d0.w),%d0
        lsr.b   #1,%d0
        move.b  %d0,VOLUME+\k(%a5)
1:
        .endr
no_mod: tst.b   %d1
        beq     env_done
        .irp    k,2,1,0                 | rise and fall
        btst    #2*\k,%d1
        beq.s   1f
        move.b  14+2*\k(%a5),%d0
        add.b   %d0,VOLUME+\k(%a5)
        bcc.s   3f
        sub.b   %d0,VOLUME+\k(%a5)
        eor.b   #3<<(2*\k),%d1
        bra.s   3f
1:      btst    #2*\k+1,%d1
        beq.s   3f
        move.b  VOLUME+\k(%a5),%d0
        sub.b   15+2*\k(%a5),%d0
        bcs.s   2f
        subq.b  #1,%d0
        bcs.s   2f
        move.b  %d0,VOLUME+\k(%a5)
        bra.s   3f
2:      bclr    #2*\k+1,%d1
3:
        .endr
env_done:
        move.b  %d1,ENV(%a5)
| 32 samples.  A voice's loudness is its share of the loop, and a little of the voice before it.
| A voice without a volume of its own still has that little in the original; it is left out here, for it costs as much time as a loud one.
        moveq   #0,%d6                  | nothing in the buffer yet
        tst.w   music
        bne     tones
        .macro  voice k,before,share,play
        .if     \k-2
        cmp.w   #\k,hum_voice           | played by the other two channels
        beq.s   1f
        .endif
        moveq   #0,%d0
        move.b  VOLUME+\k(%a5),%d0
        beq.s   1f
        moveq   #0,%d1
        move.b  VOLUME+\before(%a5),%d1
        add.w   %d0,%d0
        add.w   %d1,%d1
        lea     \share,%a3
        move.w  (%a3,%d0.w),%d0
        lea     share_3,%a3
        add.w   (%a3,%d1.w),%d0
        and.w   #0xff00,%d0
        beq.s   1f
        lea     waves,%a3
        add.w   %d0,%a3
        lea     \k(%a5),%a4
        bsr     \play
1:
        .endm
        voice   0,2,share_22,noisy_voice
        voice   1,0,share_16,noisy_voice
        voice   2,1,share_51,clean_voice
voices_done:
        lea     32(%a2),%a2
        tst.w   %d6
        bne.s   1f
        .rept   8
        clr.l   (%a1)+
        .endr
        bra.s   2f
1:      lea     32(%a1),%a1
2:      move.w  (%sp)+,%d7
        dbra    %d7,block
        moveq   #0,%d0                  | how loud the hum is to be when this buffer begins to play
        move.w  hum_voice,%d1
        bmi.s   2f
        bne.s   1f
        move.b  VOLUME(%a5),%d0
        mulu    #22*336,%d0
        bra.s   2f
1:      move.b  VOLUME+1(%a5),%d0
        mulu    #16*336,%d0
2:      add.l   #0x8000,%d0
        swap    %d0
        move.w  %d0,hum_volume
        tst.w   hum_plays
        bmi.s   1f
        move.w  #0x820c,DMACON(%a6)
1:
        movem.l (%sp)+,%d0-%d7/%a0-%a6
        rte

| Music: three clean tones.  The fourth voice of this mode never sounds in the title.
        .macro  tone k,before,share
        moveq   #0,%d0
        move.b  VOLUME+\k(%a5),%d0
        beq.s   1f
        mulu    #\share*369,%d0
        .if     \before-3
        moveq   #0,%d1
        move.b  VOLUME+\before(%a5),%d1
        .else
        move.w  #255,%d1
        .endif
        mulu    #3*369,%d1
        add.l   %d1,%d0
        lsr.l   #8,%d0
        and.w   #0xff00,%d0
        beq.s   1f
        lea     waves,%a3
        add.w   %d0,%a3
        moveq   #\k,%d0
        bsr     clean_tone
1:
        .endm
tones:  tone    0,1,15
        tone    2,0,14
        tone    1,3,25
        bra     voices_done

| The engine's hum is a noisy tone that stays the same for seconds, and so are parts of other sounds.  Such a voice is made once, as a
| loop of about half a second, 128 samples at each buffer, and from then on the other two channels play it by themselves.
hum:    move.w  hum_volume,%d0
        move.w  %d0,AUD0+40(%a6)
        move.w  %d0,AUD0+56(%a6)
        move.w  #-1,hum_voice
        moveq   #0,%d6
1:      moveq   #0x50,%d0               | sweep or wobble of this voice
        lsl.b   %d6,%d0
        and.b   1(%a5),%d0
        bne     2f
        move.w  %d6,%d1
        add.w   %d1,%d1
        move.w  FREQ(%a5,%d1.w),%d0
        swap    %d0
        move.b  8(%a5,%d6.w),%d0        | noise
        beq     2f
        cmp.b   #0xff,%d0
        beq     2f
        lsl.w   #8,%d0
        move.b  20(%a5,%d6.w),%d0
        tst.b   VOLUME(%a5,%d6.w)
        beq     2f
        lea     hum_keys,%a0
        moveq   #0,%d2
3:      cmp.l   (%a0)+,%d0
        beq     ready
        addq.w  #1,%d2
        cmp.w   #8,%d2
        bne     3b
        tst.w   hum_place
        bpl     2f                      | one is being made
        cmp.l   hum_next,%d0
        beq     5f
        move.l  %d0,hum_next
        clr.w   hum_seen
5:      addq.w  #1,hum_seen
        cmp.w   #8,hum_seen
        bcs     2f
        move.l  %d0,hum_key
        clr.w   hum_place
        clr.w   PLACE(%a5)
        move.w  hum_slot,%d1            | in place of the oldest
        addq.w  #1,%d1
        and.w   #7,%d1
        move.w  %d1,hum_slot
        cmp.w   hum_plays,%d1
        bne     3f
        move.w  #-1,hum_plays
        move.w  #0x000c,DMACON(%a6)
3:      lsl.w   #2,%d1
        lea     hum_keys,%a0
        clr.l   (%a0,%d1.w)
        bra     4f
2:      addq.w  #1,%d6
        cmp.w   #2,%d6
        bne     1b
4:      move.w  hum_place,%d6
        bmi     9f
        move.w  hum_slot,%d0            | the next 128 samples
        bsr     loop_at
        add.w   %d6,%a0
        lea     hiss,%a2
        add.w   %d6,%a2
        lea     sine,%a3
        move.l  hum_key,%d1
        move.b  %d1,%d7                 | the bits of the place that count
        move.w  %d1,%d2
        lsr.w   #8,%d2                  | the bits that are noise
        swap    %d1
        move.b  %d1,%d5
        lsr.w   #8,%d1
        moveq   #0,%d3
        move.b  PLACE(%a5),%d3
        move.b  PLACE+1(%a5),%d4
        moveq   #0,%d0
        move.w  hum_place,%a4
        move.w  #127,%d6
6:      add.b   %d5,%d4
        move.b  (%a2)+,%d0
        and.b   %d2,%d0
        eor.b   %d1,%d0
        addx.b  %d0,%d3
        move.b  %d3,%d0
        and.b   %d7,%d0
        move.b  (%a3,%d0.w),%d0
        sub.b   #128,%d0
        asr.b   #1,%d0
        move.b  %d0,(%a0)+
        cmp.w   #HISS-256,%a4
        blt     7f
        move.b  %d3,%d0                 | in the last part, stop where the wave is back at its beginning
        addq.b  #3,%d0
        cmp.b   #6,%d0
        bhi     7f
        btst    #0,%d6
        beq     8f                      | an even number of samples
7:      dbra    %d6,6b
        add.w   #128,hum_place
        cmp.w   #HISS,hum_place
        beq     8f
        move.b  %d3,PLACE(%a5)
        move.b  %d4,PLACE+1(%a5)
9:      rts
8:      move.w  hum_slot,%d1
        move.l  %a0,%d2
        and.w   #0x0fff,%d2             | its length; 0 is all of it
        bne     1f
        move.w  #HISS,%d2
1:      lsr.w   #1,%d2
        lsl.w   #2,%d1
        lea     hum_words,%a0
        move.w  %d2,(%a0,%d1.w)
        lea     hum_keys,%a0
        move.l  hum_key,(%a0,%d1.w)
        move.w  #-1,hum_place
        rts
loop_at:
        ext.l   %d0
        lsl.l   #8,%d0
        lsl.l   #4,%d0
        add.l   #LOOPS,%d0
        move.l  %d0,%a0
        rts
| Voice d6 has loop d2.  A channel can only change to another loop by stopping: it is started again when this buffer has been filled.
ready:  move.w  %d6,hum_voice
        cmp.w   hum_plays,%d2
        beq     4b
        move.w  %d2,hum_plays
        move.w  #0x000c,DMACON(%a6)
        move.w  %d2,%d0
        bsr     loop_at
        move.l  %d0,AUD0+32(%a6)
        move.l  %d0,AUD0+48(%a6)
        lsl.w   #2,%d2
        lea     hum_words,%a0
        move.w  (%a0,%d2.w),%d0
        move.w  %d0,AUD0+36(%a6)
        move.w  %d0,AUD0+52(%a6)
        move.w  rate_period,%d0
        move.w  %d0,AUD0+38(%a6)
        move.w  %d0,AUD0+54(%a6)
        bra     4b

| Voice a4 - a5 at a1, in the wave at a3.  d6: something is there already.
| d1 step, d5 its fraction; d3 place in the wave, d4 fraction
        .macro  sample noise,mask,more
        .if     \noise-2
        add.b   %d5,%d4
        .endif
        .if     \noise-2
        .if     \noise
        move.b  (%a2)+,%d0
        eor.b   %d1,%d0
        addx.b  %d0,%d3
        .else
        addx.b  %d1,%d3
        .endif
        .else
        move.b  (%a2)+,%d3
        .endif
        .if     \mask
        move.w  %d3,%d6
        and.w   %d7,%d6
        .if     \more
        move.b  (%a3,%d6.w),%d0
        add.b   %d0,(%a0)+
        .else
        move.b  (%a3,%d6.w),(%a0)+
        .endif
        .else
        .if     \more
        move.b  (%a3,%d3.w),%d0
        add.b   %d0,(%a0)+
        .else
        move.b  (%a3,%d3.w),(%a0)+
        .endif
        .endif
        .endm
        .macro  samples noise,mask,more
        .rept   32
        sample  \noise,\mask,\more
        .endr
        bra     voice_done
        .endm

noisy_voice:
        move.w  %a4,%d0                 | 0 or 1
        sub.w   %a5,%d0
        moveq   #0,%d7
        move.b  20(%a4),%d7             | the bits of the place that count
        move.b  8(%a4),%d2              | the bits of the step that are noise
        bsr     voice_ready
        move.l  %a2,-(%sp)
        cmp.b   #0xff,%d7
        bne     2f
        tst.b   %d2
        beq     clean
        cmp.b   #0xff,%d2
        beq     pure_noise
        bsr     masked
        tst.w   %d6
        bne     1f
        samples 1,0,0
1:      samples 1,0,1
2:      bsr     masked
        tst.w   %d6
        bne     1f
        samples 1,1,0
1:      samples 1,1,1
| a2 goes to the same place of the noise with only the bits d2, which is made the first time.
masked: move.l  %d1,-(%sp)
        and.w   #0xff,%d2
        lea     mask_slot,%a4
        moveq   #0,%d1
        move.b  (%a4,%d2.w),%d1
        bne.s   2f
        move.w  mask_last,%d1           | in place of the oldest
        and.w   #15,%d1
        addq.w  #1,%d1
        move.w  %d1,mask_last
        lea     slot_mask,%a4
        moveq   #0,%d0
        move.b  (%a4,%d1.w),%d0
        move.b  %d2,(%a4,%d1.w)
        lea     mask_slot,%a4
        clr.b   (%a4,%d0.w)
        move.b  %d1,(%a4,%d2.w)
        movem.l %d1-%d3/%a0,-(%sp)
        move.b  %d2,%d0
        lsl.w   #8,%d2
        move.b  %d0,%d2
        move.w  %d2,%d0
        swap    %d2
        move.w  %d0,%d2
        bsr.s   3f
        lea     hiss,%a0
        move.w  #HISS/8-1,%d3
1:      move.l  (%a0)+,%d0
        and.l   %d2,%d0
        move.l  %d0,(%a4)+
        dbra    %d3,1b
        movem.l (%sp)+,%d1-%d3/%a0
2:      bsr.s   3f
        sub.l   #hiss,%a2
        add.l   %a4,%a2
        move.l  (%sp)+,%d1
        lea     (%a5),%a4               | a4 again as voice_ready left it
        move.w  voice_at,%d0
        add.w   %d0,%a4
        moveq   #0,%d0
        rts
3:      subq.w  #1,%d1
        ext.l   %d1
        lsl.l   #8,%d1
        lsl.l   #3,%d1
        add.l   #MASKED,%d1
        move.l  %d1,%a4
        rts
pure_noise:
        lea     HISS(%a2),%a2
        cmp.l   %a5,%a4
        beq.s   1f
        lea     HISS/2(%a2),%a2         | other noise for the second voice
1:      tst.w   %d6
        bne     1f
        samples 2,0,0
1:      samples 2,0,1
clean_voice:
        moveq   #2,%d0
clean_tone:
        bsr     voice_ready
        move.l  %a2,-(%sp)
clean:  tst.w   %d6
        bne     1f
        samples 0,0,0
1:      samples 0,0,1
voice_ready:
        add.w   %d0,%d0
        move.w  %d0,voice_at
        lea     (%a5,%d0.w),%a4
        moveq   #0,%d1
        move.b  FREQ(%a4),%d1
        move.b  FREQ+1(%a4),%d5
        moveq   #0,%d3
        move.b  PHASE(%a4),%d3
        move.b  PHASE+1(%a4),%d4
        move.l  %a1,%a0
        rts
voice_done:
        move.b  %d3,PHASE(%a4)
        move.b  %d4,PHASE+1(%a4)
        move.l  (%sp)+,%a2
        moveq   #1,%d6
        rts
| in `chip`: the 26 registers, then
        .equ    FREQ,26
        .equ    PHASE,32
        .equ    VOLUME,38
        .equ    ENV,41
        .equ    GO,42
        .equ    PLACE,44                | of the hum being made
shares: .word   22*305,16*305,51*305,3*305
groups: .byte   0,1,2,4,6,8,10,11,12,13,14,16,18,20,22,24,26
often:  .byte   79,67,110,69,121,111,134,114
quarter:
        .byte   128,131,134,137,140,143,146,149,152,155,158,161,164,167,170,173
        .byte   176,179,182,185,188,190,193,196,198,201,203,206,208,211,213,215
        .byte   218,220,222,224,226,228,230,232,233,235,237,238,240,241,243,244
        .byte   245,246,247,248,249,250,251,252,252,253,254,254,254,255,255,255
        .byte   255
        .even

| ==== setting up ====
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
        lea     nibbles,%a0             | four pixels of two bits to plane 0 : plane 1
        moveq   #0,%d0
1:      move.b  %d0,%d1
        moveq   #0,%d2
        moveq   #3,%d3
2:      add.b   %d1,%d1                 | bit 1 of a pixel comes first: plane 1
        roxl.b  #1,%d4
        add.b   %d1,%d1
        roxl.b  #1,%d2
        dbra    %d3,2b
        lsl.b   #4,%d2
        and.b   #15,%d4
        or.b    %d4,%d2
        move.b  %d2,(%a0)+
        addq.b  #1,%d0
        bne.s   1b
        lea     nibbles,%a0             | the same with a byte for each plane
        lea     spread,%a1
        move.w  #255,%d1
1:      moveq   #0,%d0
        move.b  (%a0)+,%d0
        lsl.w   #4,%d0
        lsr.b   #4,%d0
        move.w  %d0,(%a1)+
        dbra    %d1,1b
        move.l  #cache,cache_next
        lea     game_memory,%a4
        move.w  G_sky_ground_rects(%a4),%d2
        lea     ground_colour,%a5
        bsr     new_colour
        move.w  2(%a5),ground
        move.w  4(%a5),ground+4
        move.w  G_sky_ground_rects+10(%a4),%d2
        bsr     new_colour
        move.w  2(%a5),sky
        move.w  4(%a5),sky+4
        move.w  G_ground_line_rects(%a4),%d2
        bsr     new_colour
        move.w  2(%a5),%d0
        move.w  %d0,line_colour
        move.w  %d0,line_colour+2
        move.w  4(%a5),%d0
        move.w  %d0,line_colour+4
        move.w  %d0,line_colour+6
| both pages as the game left them
        lea     pages,%a0
        lea     page_a,%a1
        moveq   #1,%d3
3:      move.w  #400-1,%d1
1:      addq.l  #2,%a1
        moveq   #9,%d2
2:      move.l  (%a0)+,(%a1)+
        dbra    %d2,2b
        addq.l  #2,%a1
        dbra    %d1,1b
        lea     page_b,%a1
        dbra    %d3,3b
        move.l  #page_a,page
        move.l  #page_a,dest
        rts

display:
        lea     first_colours,%a0
        moveq   #0,%d2
        moveq   #4,%d1
        bsr     gfx_0a
        bsr     swap
        bsr     vblank
        move.l  #copper,COP1LC(%a6)
        move.w  %d0,COPJMP1(%a6)
        move.w  #0x83c0,DMACON(%a6)     | copper, bit planes, blitter
        rts

| the game went somewhere the translation does not cover: d0 says where
stopped:
        move.w  %d0,-(%sp)
        bsr     quiet
        blitwait
        move.l  front,%a3
        addq.l  #2,%a3
        lea     line_stop,%a0
        bsr     print
        move.w  (%sp)+,%d0
        bsr     decimal
        .globl  halted
halted: bra.s   halted

| ---- text ----
| the Mindset's: set the cursor (d2: row, column) on a page; write the letter d0 in colour d3
text_02:
        move.w  %d2,cursor
        rts
text_0e:
        movem.l %d0-%d4/%a0-%a2,-(%sp)
        blitwait
        lea     page_a,%a1
        move.w  %d3,%d4
        lsr.w   #8,%d4
        cmp.w   #3,%d4
        bne.s   1f
        lea     page_b,%a1
1:      moveq   #0,%d1
        move.b  cursor,%d1
        mulu    #8*LINE,%d1
        add.l   %d1,%a1
        moveq   #0,%d1
        move.b  cursor+1,%d1
        lea     2(%a1,%d1.w),%a1
        addq.b  #1,cursor+1
        and.w   #0x7f,%d0
        sub.w   #32,%d0
        lsl.w   #3,%d0
        lea     font,%a0
        add.w   %d0,%a0
        moveq   #7,%d0
1:      move.b  (%a0)+,%d1
        moveq   #0,%d2
        btst    #0,%d3
        beq.s   2f
        move.b  %d1,%d2
2:      move.b  %d2,(%a1)
        moveq   #0,%d2
        btst    #1,%d3
        beq.s   2f
        move.b  %d1,%d2
2:      move.b  %d2,ROW(%a1)
        lea     LINE(%a1),%a1
        dbra    %d0,1b
        movem.l (%sp)+,%d0-%d4/%a0-%a2
        rts
| Take one dot from the page in segment d3 to the page in d6: x d0, y d1 is d2.  Changes nothing else.
merge:  movem.l %d0-%d3/%a0/%a1,-(%sp)
        lea     rows,%a0
        add.w   %d2,%d2
        move.w  (%a0,%d2.w),%d2
        move.w  %d0,%d1
        lsr.w   #3,%d1
        add.w   %d1,%d2
        addq.w  #2,%d2
        not.w   %d0
        cmp.w   #0xb800,%d3
        beq.s   1f
        lea     page_b,%a0
        lea     page_a,%a1
        bra.s   2f
1:      lea     page_a,%a0
        lea     page_b,%a1
2:      add.w   %d2,%a0
        add.w   %d2,%a1
        moveq   #1,%d1
1:      btst    %d0,(%a0)
        beq.s   2f
        bset    %d0,(%a1)
        bra.s   3f
2:      bclr    %d0,(%a1)
3:      lea     ROW(%a0),%a0
        lea     ROW(%a1),%a1
        dbra    %d1,1b
        movem.l (%sp)+,%d0-%d3/%a0/%a1
        rts

| ---- keys in the game: Esc starts again, space changes the weapon, Return the scanner, P the crosshair ----
key_peek:                               | Z set: none
        move.w  key_char,%d0
        rts
key_get:
        move.w  key_char,%d0
        beq.s   key_get
        clr.w   key_char
        rts
keyboard:
        btst    #3,0xbfed01
        beq   9f
        move.b  0xbfec01,%d1
        or.b    #0x40,0xbfee01          | say that it was read, for at least 85 microseconds
        move.w  #150,%d0
1:      dbra    %d0,1b
        and.b   #0xbf,0xbfee01
        not.b   %d1
        ror.b   #1,%d1                  | bit 7: let go
        moveq   #0x7f,%d0
        and.b   %d1,%d0
        lea     throttle_key,%a0        | X and the two shifts: held, they are the stick's second button
        cmp.b   #0x32,%d0
        beq.s   1f
        addq.l  #1,%a0
        lsr.b   #1,%d0
        cmp.b   #0x30,%d0
        bne.s   2f
1:      tst.b   %d1
        spl     (%a0)
2:      tst.b   %d1
        bmi.s   9f
        cmp.b   #0x78,%d1
        bcc.s   9f
        tst.w   paused
        beq.s   1f
        clr.w   paused                  | any key goes on
        rts
1:      cmp.b   #0x42,%d1               | Tab
        bne.s   1f
        move.w  #1,paused
        rts
1:
        lea     game_keys,%a0
1:      move.b  (%a0)+,%d0
        beq.s   2f
        cmp.b   (%a0)+,%d1
        bne.s   1b
2:      and.w   #0xff,%d0
        bne.s   3f
        moveq   #46,%d0                 | any other key
3:      move.w  %d0,key_char
9:      rts
| ==== the CD32 pad in port 2 ====
| With pin 5 held low its buttons come one by one on the second button's line, and the fire line is the clock.  After the seven buttons
| comes a 1 and then a 0; a joystick has nothing that would answer so.
| d0: what is pressed, from bit 6: blue, red, yellow, green, right shoulder, left shoulder, play; -1 no pad.  Changes d1, d2.
read_pad:
        bclr    #7,0xbfe001
        bset    #7,0xbfe201
        move.w  #0x6f00,POTGO(%a6)
        moveq   #0,%d0
        moveq   #9-1,%d1
1:      tst.b   0xbfe001                | time for the pad to answer
        tst.b   0xbfe001
        tst.b   0xbfe001
        tst.b   0xbfe001
        move.w  POTINP(%a6),%d2
        bset    #7,0xbfe001
        bclr    #7,0xbfe001
        add.w   %d2,%d2
        add.w   %d2,%d2                 | bit 14
        addx.w  %d0,%d0
        dbra    %d1,1b
        bclr    #7,0xbfe201
        move.w  #0xff00,POTGO(%a6)      | an ordinary stick again: red is fire, blue the second button
        moveq   #3,%d1
        and.w   %d0,%d1
        subq.w  #2,%d1
        bne.s   1f
        not.w   %d0
        lsr.w   #2,%d0
        and.w   #0x7f,%d0
        rts
1:      moveq   #-1,%d0
        rts
| 50 times a second when there is a pad; without one it looks about once a second
pad:    tst.w   pad_seen
        bne.s   1f
        moveq   #63,%d0
        and.w   field_now,%d0
        bne   9f
1:      bsr     read_pad
        tst.w   %d0
        bpl.s   1f
        clr.w   pad_seen
        clr.b   throttle_key+2
        rts
1:      move.w  pad_last,%d1
        move.w  %d0,pad_last
        tst.w   pad_seen
        bne.s   1f
        move.w  #1,pad_seen
        move.w  %d0,%d1                 | what is held already is no press
1:      btst    #2,%d0                  | right shoulder: throttle, like blue
        sne     throttle_key+2
        not.w   %d1
        and.w   %d0,%d1
        beq.s   9f
        tst.w   paused
        beq.s   1f
        clr.w   paused
        rts
1:      btst    #0,%d1                  | play: pause; with both shoulders: start again
        beq.s   2f
        not.w   %d0
        and.w   #6,%d0
        bne.s   1f
        moveq   #0x1b,%d0
        bra.s   4f
1:      move.w  #1,paused
        rts
2:      moveq   #0x20,%d0               | green: laser or missile
        btst    #3,%d1
        bne.s   4f
        moveq   #0x0d,%d0               | yellow: scanner
        btst    #4,%d1
        bne.s   4f
        moveq   #0x70,%d0               | left shoulder: crosshair
        btst    #1,%d1
        beq.s   9f
4:      move.w  %d0,key_char
9:      rts

game_keys: .byte 0x20,0x40,0x70,0x19,0x0d,0x44,0x1b,0x45,0,0

print:  move.b  (%a0)+,%d0              | a line starts with its row; text goes on at a3
        beq.s   3f
        cmp.b   #10,%d0
        bne.s   1f
        moveq   #0,%d0
        move.b  (%a0)+,%d0
        mulu    #LINE,%d0
        add.l   front,%d0
        addq.l  #2,%d0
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
        move.b  (%a0)+,ROW(%a1)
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
millis:                            | d0.w, a quarter of the ticks: a tenth of a millisecond is 17.735 of them
        mulu    #200,%d0
        divu    rate_millis,%d0
        and.l   #0xffff,%d0
        divu    #10,%d0
        move.l  %d0,-(%sp)
        bsr.s   decimal
        moveq   #46,%d0
        bsr     letter
        move.l  (%sp)+,%d0
        swap    %d0
        bra.s   decimal

line1:  .ascii  "\n\004VYPER: AMIGA 500 BATTLE TEST\0"
line2:  .ascii  "\n\020PICTURES \0"
line2b: .ascii  "   WRONG \0"
line2c: .ascii  "   FIRST \0"
line3:  .ascii  "\n\032AVERAGE \0"
line4:  .ascii  " MS\n\044SLOWEST \0"
line4b: .ascii  " MS, PICTURE \0"
line5:  .ascii  "\n\056OVER 100 MS: \0"
line6:  .ascii  "\n\074PRESS FIRE TO FLY\0"
line_hold: .ascii "PAUSED - PRESS ANY KEY\0"
line_stop: .ascii "\n\004STOPPED: PART \0"
        .even
        .include "game68.s"
        .data
        .balign 4
copper: .word   0x008e,0x2c81,0x0090,0xf4c1,0x0092,0x0038,0x0094,0x00d0
        .word   0x0100,0x2200,0x0102,0x0000,0x0104,0x0000,0x0108,LINE-40,0x010a,LINE-40
cop_colours:
        .word   0x0180,0,0x0182,0,0x0184,0,0x0186,0
cop_planes:
        .word   0x00e0,0,0x00e2,0,0x00e4,0,0x00e6,0
        .word   0xffff,0xfffe
title_copper:
        .word   0x008e,0x2c81,0x0090,0xf4c1,0x0092,0x0038,0x0094,0x00d0
        .word   0x0100
title_depth: .word 0x1200
        .word   0x0102,0x0000,0x0104,0x0000,0x0108,0,0x010a,0
title_colours:
        .set    c,0x0180
        .rept   16
        .word   c,0
        .set    c,c+2
        .endr
title_planes:
        .set    c,0x00e0
        .rept   8
        .word   c,0
        .set    c,c+2
        .endr
        .word   0xffff,0xfffe
        .globl  skip_title
skip_title: .word 0                     | 1: straight to the battle test, for run68.c
stick:  .word   0x3f3f
place:  .byte   0x8b
placed: .byte   0x8b
| ---- battle.bin, made by capture.c from your disk ----
        .equ    MOST,400                | pictures
count:  .incbin "battle.bin"
        .equ    first_colours,count+2
        .equ    track,count+10
        .equ    sums,track+MOST
        .equ    font,sums+MOST*4
        .equ    pages,font+768
        .equ    game_memory,pages+32000
        .balign 4
        .bss
        .balign 4
bss:
        .space  LINE
page_a: .space  PAGE
page_b: .space  PAGE
scope:  .space  40*LINE
page:   .space  4
front:  .space  4
dest:   .space  4
clip_x0: .space 2
clip_y0: .space 2
clip_x1: .space 2
clip_y1: .space 2
started: .space 4
ticks:  .space  4
slowest: .space 4
next_sprite: .space 4
cache_next: .space 4
source_step: .space 4
sky:    .space  8
ground: .space  8
line_colour: .space 8
z160:   .space  1002*4
rows:   .space  400
left_mask: .space 32
right_mask: .space 32
nibbles: .space 256
spread: .space  512
buckets: .space 1024
colours_seen: .space BOXES*16
times:  .space  MOST*2+2
        .globl  times,wrong,number,cache_turns,page
plain:  .space  6
last_colour: .space 6
ground_colour: .space 6
tint:   .space  6
tint_now: .space 4
mode:   .space  2
es_seg: .space  2
upside: .space  2
layer_now: .space 2
layer_z: .space 2
number: .space  2
wrong:  .space  2
first_wrong: .space 2
slow_one: .space 2
late:   .space  2
fields: .space  2
flying: .space  2
cache_turns: .space 2
field_now: .space 2
sound_wait: .space 2
random: .space  2
playing: .space 4
chip:   .space  46
music:  .space  2
beat_left: .space 2
tune:   .space  14
title_choice: .space 2
hum_key: .space 4                       | pitch, noise, bits of the place
hum_next: .space 4
hum_seen: .space 2
hum_slot: .space 2                      | the loop made last
hum_plays: .space 2
hum_keys: .space 32
hum_words: .space 32                    | length of each, in the first word of four bytes
hum_place: .space 2                     | how much is made; -1 all
hum_voice: .space 2
hum_volume: .space 2
sine:   .space  256
share_22: .space 512
share_16: .space 512
share_51: .space 512
share_3: .space 512
mask_slot: .space 256                   | of each set of bits, 1 to 16
slot_mask: .space 18
mask_last: .space 2
voice_at: .space 2
stray_low: .space 2
stray_high: .space 2
early:  .space  2
dot_words: .space 2
lines_left: .space 2
picture_bytes: .space 2
first_mask: .space 2
last_mask: .space 2
odd_dots: .space 2
one_rect: .space 10
odd_rects: .space 80
line_move: .space 4
line_step: .space 2
past_word: .space 2
edged:  .space  2
mode_before: .space 2
oval:   .space  8
pending: .space 18
special: .space 2                       | -1 count layers only, 1 and 2 boxes one place late
cursor: .space  2
paused: .space  2
throttle_key: .space 4                  | X, shift, right shoulder of a pad
pad_seen: .space 2
pad_last: .space 2
under_text: .space 8*LINE
key_char: .space 2
        .globl  key_char,stick,front,cop_colours
sixth:  .space  2
rates:
rate_flight: .space 2
rate_tunnel: .space 4                   | this time, next time
rate_sound: .space 2
rate_credits: .space 2
rate_extra: .space 2
rate_period: .space 2
rate_music: .space 2
rate_bottom: .space 2
rate_millis: .space 2
rate_tenth: .space 4
rates_end:
edges:  .space  3*(6+2*2*150)+6
        .balign 4
buffers: .space BLOCKS*64
        .balign 4
scratch: .space 12000
cache:  .space  CACHE
bss_end:
        .globl  bss_end
