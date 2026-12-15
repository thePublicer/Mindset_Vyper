# DOS start-up, interrupt entry points and the copy to VGA.  Needs a 386: built as a .COM (everything of ours in one segment).
        .intel_syntax noprefix
        .code16
# near call to and return from compiled code, which uses 32-bit return addresses
        .macro  ccall to
        .byte   0x66, 0xe8
        .long   \to - . - 4
        .endm
        .section .start,"ax"
        .globl _start
_start: mov     esp, offset stack_top
        mov     bx, offset image_end + 15       # give back the memory above us
        shr     bx, 4
        mov     ah, 0x4a
        int     0x21
        cld
        mov     di, offset __bss_start
        mov     cx, offset image_end
        sub     cx, di
        xor     ax, ax
        rep stosb
        ccall   dos_main
        mov     ah, 0x4c
        int     0x21

        .text
# void enter_game(u16 seg, u16 stack_seg)
        .globl enter_game
enter_game:
        mov     ax, [esp+4]
        mov     dx, [esp+8]
        mov     cs:[jump+2], ax
        mov     word ptr cs:[jump], 0
        cli
        mov     ss, dx
        mov     sp, 0x800
        sti
        mov     es, ax
        mov     dx, ax
        mov     ax, 0x9090
        xor     bx, bx
        xor     cx, cx
        ljmp    cs:[jump]
jump:   .long 0

# Graphics and text calls.  Interrupts stay off, so the saved registers and the stack here are used by one call at a time.
        .macro  entry name, handler
        .globl \name
\name:  mov     cs:[regs+0], ax
        mov     cs:[regs+2], bx
        mov     cs:[regs+4], cx
        mov     cs:[regs+6], dx
        mov     cs:[regs+8], si
        mov     cs:[regs+10], di
        mov     cs:[regs+12], es
        mov     cs:[save_ds], ds
        mov     cs:[save_ss], ss
        mov     cs:[save_esp], esp
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        mov     ss, ax
        mov     esp, offset call_stack_top
        mov     [save_ebp], ebp
        push    eax
        push    ebx
        push    ecx
        push    edx
        push    esi
        push    edi
        cld
        ccall   \handler
        pop     edi
        pop     esi
        pop     edx
        pop     ecx
        pop     ebx
        pop     eax
        mov     ebp, [save_ebp]
        lss     esp, cs:[save_esp]
        mov     ax, cs:[regs+0]
        mov     bx, cs:[regs+2]
        mov     cx, cs:[regs+4]
        mov     dx, cs:[regs+6]
        mov     si, cs:[regs+8]
        mov     di, cs:[regs+10]
        mov     es, cs:[regs+12]
        mov     ds, cs:[save_ds]
        iret
        .endm
        entry   int_ef, on_graphics
        entry   int_ee, on_system
        entry   int_10, on_text
        entry   int_f1, on_hook

# Division overflow, which the game counts on: its own handler puts in a limit value.  The Mindset's 80186 returns to the
# instruction after the division; a 286 or later returns to the division itself, and would do it again.  All are 2 bytes long.
        .globl int_00
int_00: push    bp
        mov     bp, sp
        add     word ptr [bp+2], 2
        pop     bp
        inc     word ptr cs:[overflows]
        ljmp    cs:[game_00]

# 60 times a second.  Runs the game's own display interrupt on a stack of ours, then shows a finished picture.
        .globl int_08
int_08: push    ds
        push    cs
        pop     ds
        inc     dword ptr [ticks]
        sub     word ptr [dos_clock], 19886     # keep DOS's 18.2 Hz clock right
        pop     ds
        jae     1f
        pushf
        lcall   cs:[old_08]
        jmp     2f
1:      push    ax
        mov     al, 0x20
        out     0x20, al
        pop     ax
2:      cmp     byte ptr cs:[in_tick], 0
        jne     9f
        cmp     word ptr cs:[ready], 0
        je      9f
        mov     byte ptr cs:[in_tick], 1
        mov     cs:[tick_ss], ss
        mov     cs:[tick_esp], esp
        push    bp                              # which program was interrupted (for leaving safely)
        mov     bp, sp
        mov     bp, [bp+4]
        mov     cs:[under], bp
        pop     bp
        push    cs
        pop     ss
        mov     esp, offset tick_stack_top
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        cld
        ccall   before_tick
        sti
        lcall   cs:[game_isr]                   # it saves and restores every register it uses
        cli
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        cld
        ccall   after_tick
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        lss     esp, cs:[tick_esp]
        mov     byte ptr cs:[in_tick], 0
9:      iret

# The Sound Blaster wants more samples.
        .globl int_sb
int_sb: mov     cs:[sb_ss], ss
        mov     cs:[sb_esp], esp
        push    cs
        pop     ss
        mov     esp, offset sb_stack_top
        pushad
        push    ds
        push    es
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        cld
        ccall   on_blaster
        pop     es
        pop     ds
        popad
        lss     esp, cs:[sb_esp]
        iret

# Keyboard: the steering and fire keys are ours, the rest goes to the BIOS.
        .globl int_09
int_09: push    ds
        pushad
        mov     ax, cs
        mov     ds, ax
        push    es
        push    fs
        push    gs
        mov     es, ax
        in      al, 0x60
        movzx   eax, al
        mov     cs:[key_ss], ss
        mov     cs:[key_esp], esp
        mov     cx, cs
        mov     ss, cx
        mov     esp, offset key_stack_top
        push    eax
        cld
        ccall   on_key
        lss     esp, cs:[key_esp]
        pop     gs
        pop     fs
        pop     es
        test    al, al
        popad
        pop     ds
        jz      1f
        push    ax
        in      al, 0x61
        mov     ah, al
        or      al, 0x80
        out     0x61, al
        mov     al, ah
        out     0x61, al
        mov     al, 0x20
        out     0x20, al
        pop     ax
        iret
1:      ljmp    cs:[old_09]

# void show_four(u16 page_seg): 16,000 bytes of four-colour pixels to mode 13h
        .globl show_four
show_four:
        push    ebp
        push    ebx
        push    esi
        push    edi
        push    es
        push    fs
        mov     ax, [esp+24]
        mov     fs, ax
        mov     ax, 0xa000
        mov     es, ax
        xor     esi, esi
        xor     edi, edi
        xor     ebx, ebx
        mov     cx, 8000
1:      mov     dx, fs:[si]
        add     si, 2
        mov     bl, dl
        mov     eax, [ebx*4+four_table]
        stosd
        mov     bl, dh
        mov     eax, [ebx*4+four_table]
        stosd
        dec     cx
        jnz     1b
        pop     fs
        pop     es
        pop     edi
        pop     esi
        pop     ebx
        pop     ebp
        .byte   0x66, 0xc3

# void show_part(u32 page_seg, u32 from, u32 to, u32 bytes): part of one row, 4 pixels a byte, to mode 13h
        .globl show_part
show_part:
        push    ebx
        push    esi
        push    edi
        push    es
        push    fs
        mov     ax, [esp+20]
        mov     fs, ax
        mov     ax, 0xa000
        mov     es, ax
        mov     esi, [esp+24]
        mov     edi, [esp+28]
        mov     ecx, [esp+32]
        xor     ebx, ebx
1:      mov     bl, fs:[si]
        inc     si
        mov     eax, [ebx*4+four_table]
        stosd
        dec     cx
        jnz     1b
        pop     fs
        pop     es
        pop     edi
        pop     esi
        pop     ebx
        .byte   0x66, 0xc3

        .bss
        .balign 4
        .globl regs, old_08, old_09, ticks, dos_clock, game_isr, ready, in_tick, under, four_table, save_ds, save_esp, game_00, overflows
regs:       .skip 16
# each _ss must directly follow its _esp: LSS loads the two together
save_esp:   .skip 4
save_ss:    .skip 4
save_ds:    .skip 4
save_ebp:   .skip 4
tick_esp:   .skip 4
tick_ss:    .skip 4
key_esp:    .skip 4
key_ss:     .skip 4
sb_esp:     .skip 4
sb_ss:      .skip 4
old_08:     .skip 4
game_00:    .skip 4
overflows:  .skip 4
old_09:     .skip 4
game_isr:   .skip 4
ticks:      .skip 4
dos_clock:  .skip 4
ready:      .skip 2
under:      .skip 2
in_tick:    .skip 4
four_table: .skip 1024
        .skip 1024
call_stack_top:
        .skip 2048
tick_stack_top:
        .skip 1024
key_stack_top:
        .skip 1024
sb_stack_top:
        .skip 2048
stack_top:
