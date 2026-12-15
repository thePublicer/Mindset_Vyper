"""Names and notes for the Vyper game module, recovered by reading the code.

The original symbol names are lost; every name here is ours.
D = offsets in the main data segment (0A28), X = the second data segment
(18F3), C = code (0110).  C values: (label, header comment or None).
"""

def table(t):
    r = {}
    for l in t.strip().splitlines():
        a, n, *c = l.split(None, 2)
        r[int(a, 16)] = (n, c[0] if c else "")
    return r

D = table("""
0000 victory_text       ending text: {col,row,chars...,C7h}... FFh
0172 rect_0172
0326 mask_row_ofs       start offset of each row in missile_bitmap
03f0 pixel_keep_masks   2bpp AND mask for pixel x&3 (new page)
03f4 pixel_drop_masks   complementary mask (old page)
03f8 pixel_clear_masks  clears pixel x&3 in missile_bitmap
03fc bmp_crosshair
0456 blit_crosshair
046a rect_score_back
0474 engine_pitch_tab   engine sound frequency for each speed
048e blit_lamp_panel
04a2 bmp_lamp_panel
060a rect_lamp_laser
0614 rect_lamp_enemy
061e rect_lamp_missile
0628 rect_lamp_targets
0632 rect_lamp_damage
063c blit_lamp_laser
0650 blit_lamp_enemy
0664 blit_lamp_missile
0678 blit_lamp_targets
068c blit_lamp_damage
06a0 blit_digit         score digit; src x = digit*16 patched at run time
06b4 digit_cache        {digit, redraw count} for 6 score digits
06cc blit_captions
071c bmp_caption_a_shadow
07b6 bmp_caption_a
07ec bmp_caption_b_shadow
0832 bmp_caption_b
0844 bmp_sector_icons   nine 16x9 sector symbols
0988 blit_sector_icons  9 blocks, 3x3 grid
0a3c blit_scope_ship
0a50 blit_scope_ship_side
0a74 target_hit         one flag per target: 1 = flashing, a missile can destroy it
0a94 target_flash_time  per sector
0aa6 target_flash_left
0ac6 scope_dots         fill rectangles for the scanner
0b7a scope_bitmap       80x40 off-screen scanner image
0e9a blit_scope
0eae steer_steps        sideways speed ramp, rebuilt from speed
0ebe climb_steps        vertical speed ramp, rebuilt from speed
0ece bounce_recovery
0fae throttle_steps
0fe4 reciprocal         reciprocal[n] = 65535/n, used for perspective
17cc target_colors      8 boxes x 8 sectors
185c ground_line_z      z of the 10 horizontal ground lines
1870 death_palettes     4 palettes x 5 words
1898 sector_palettes    9 palettes x 5 words (colours 0-3 + border)
18f2 hit_palettes
194c ground_line_rects
19b0 sky_ground_rects
19c4 wall_left          low word of x, 198 boxes
1b50 wall_z
1e68 wall_left_hi
1ff4 wall_right_hi
2180 wall_bottom
230c wall_right         width until init adds wall_left
2498 wall_height
2624 wall_color_front
27b0 wall_color_side
293c rect_list          10-byte fill rectangles built every frame
3938 missile_frames     36 rotation steps of the 4-corner missile box
4428 missile_verts
44a0 missile_outline
4518 missile_bitmap     1-frame software-rasterised missile
54b8 no_flip            1 = do not swap buffers at vertical blank
54ba is_monitor
54bc in_tunnel
54be sound_divider
54c0 restart_request
54c2 score_wrapped
54c4 final_countdown
54c6 death_timer
54c8 victory
54ca target_points
54cc target_flash_init
54ce fuel_divider
54d0 game_state         0 play, 1-4 dying, 5 dead, 23h restart, 3E7h start, 270Fh attract
54d2 palette_ofs        sector * 10
54d4 laser_damaged
54d6 scope_damaged
54d8 scope_static
54da scope_static_time
54dc lamp_laser_on
54de lamp_laser_draws
54e0 lamp_damage_on
54e2 lamp_damage_draws
54e4 lamp_enemy_on
54e6 lamp_targets_on
54e8 lamp_missile_on
54ea lamp_enemy_draws
54ec lamp_targets_draws
54ee lamp_missile_draws
54f0 target_motion      0 up/down, 1 sideways, 3 none
54f2 target_low
54f4 target_high
54f6 target_core        offset of the moving box in each target
54f8 muzzle_frame
54fa gauge_ofs
54fc gauge_blink
54fe fuel               starts at 2400, gauge shows fuel/100
5500 gauge_shown
5502 targets_destroyed  bit mask, FFFFh opens the gate
5504 in_gateway
5506 gate_rect_count
5508 wipe_line
550a save_bp
550c path_pos
550e gate_steps
5510 clip_l
5512 clip_r
5514 clip_t
5516 clip_b
5518 save_si
551a save_cx
551c rects_added
551e score              32 bit, shown modulo 100000
5520 score_hi
5528 scope_sweep
552a scope_trace_1
552c scope_trace_2
552e scope_side_view    CR toggles plan / side view
5530 crosshair_on       P toggles
5532 frame_sync         1 = frame ready, 2 = flip pending, 63h = done
5534 throttle_dir
5538 button2            held: stick changes speed
553a page2_seg
553c page1_seg
553e draw_page
5540 loop_ofs
5542 climb_dir
5544 steer_dir
5546 stick_x            -1 left, 1 right
5548 stick_x_old
554a throttle_index
554c throttle_hold
554e climb_index
5550 stick_y            -1 up, 1 down
5552 stick_y_old
5554 button1            fire
5556 bouncing           1 = hit a wall, flying backwards
5558 bounce_time
555a near_wall          ring offset of the nearest wall box
555c speed              7..19
555e recovery_index
5560 recovery_ptr
5562 speed_now
5564 steer_amount
5566 climb_amount
5568 steer_index
556a sector             0..8
556c save_bx
556e save_di
5570 wiping_in
5574 draw_seg
5576 gate_top
5578 gate_y
557a gate_x
557c layer
557e missile_sx
5580 missile_sy
5582 missile_w
5584 missile_h
5586 missile_stride
558a temp
558c missile_spin
558e missile_x
5590 missile_y
5592 missile_z
5594 missile_speed
5596 missile_edges
5598 missile_active
559a missile_wall
559c missile_hit
559e wall_z_seen
55a0 missile_wall_z
55a2 missile_clamped
55a4 enemies_alive      bit per enemy
55a6 engine_pitch
55a8 shot_near
55aa shot_volume
55ac enemy_near
55ae enemy_volume
55b0 csp_mask           which sound registers to update
55b2 voice1_sound
55b4 voice2_sound
55b6 voice1_step
55b8 voice2_step
55ba voice3_step
55bc voice1_time
55be voice2_time
55c0 voice3_time
55c2 voice1_mask
55c4 voice2_mask
55c6 voice1_mask_hi
55c8 voice2_mask_hi
55ca sound_request      bits 0-15 of the sound request mask
55cc sound_request_hi   bits 16-23
55ce sound_scan
55d0 sound_scan_hi
55d2 sound_voice
55d4 enemy_hum_volume
55d6 shot_hum_fm
55d8 csp_control
55e0 emblem_draws
55e2 attract_draws
55e4 emblem_step
55e6 angle
55e8 path_step
55ea path_half_step
55ec missile_box
55fc sine_table         sin(0..90) * 10000
56b2 press_text
56c1 panel_rects
5711 panel_ellipse_1
5721 panel_ellipse_2
5731 tunnel_path_x      40 steps x 8 sectors: 1, 2, 3 = direction
5a51 tunnel_path_y
5d71 target_phase
5e71 target_x
5f91 target_z
60b1 target_box_left    8 boxes x 9 sectors
6141 target_box_bottom
61d1 target_box_z
6261 target_box_width
62f1 target_box_height
6390 laser_selected     space toggles laser / missile
6392 object_last
6394 weapon_objects
6396 bolt1_hit
6398 bolt2_hit
639a bolt1_far
639c bolt2_far
639e bolt1_near
63a0 bolt2_near
63a2 laser_state
63a4 bolt_x
63a6 bolt_y
63a8 bolt_z
63aa bolt1_wall
63ac bolt2_wall
63c2 bolt1_frames
6432 bolt2_frames
64a2 bolt_path
d2ec object_blits       two 20-byte BLT COPY blocks per object
d60c hitbox_x
d69a hitbox_top
d728 hitbox_bottom
d7b6 firing_order
d806 explosion_frame
d84e enemy_targets
d86e blit_flip
d89a shot_active
d8aa formation_x
d8ba formation_y
d8ca formation_z_in
d8da formation_z_out
d8ea wobble_x
d91a wobble_y
d94a wobble_z
d99a enemy_turned
d9aa enemy_vx
d9ba enemy_vx_hi
d9ca enemy_vy
d9da enemy_vz
d9ea enemy_dodge_time
d9fa shot_vx
da0a shot_vy
da1a shot_vz
da2a shot_spin
da3a shot_hit_wall
da4a shot_wall
da5a enemy_wall
da6a enemy_heading
da7a dodge_left
dc06 dodge_right
dd92 dodge_up
df1e dodge_down
e0aa object_sx_old
e0d6 object_sy_old
e102 object_two_blits
e12e sorted_z
e15a sorted_index
e186 object_z           objects 0-7 enemies, 8+ shots, then own weapon
e1b2 object_x
e1de object_y
e20a object_x_hi
e236 object_type        1 flying your way (seen from behind), else facing you, 1BCh shot, 0B/16/21/2Ch laser
e262 layer_rects
e28e bmp_shot_small_a
e2aa bmp_shot_small_b
e2c6 spawn_timer
e2c8 clear_timer
e2ca missile_kill_points
e2cc laser_kill_points
e2d0 laser_repair_time
e2d2 scope_repair_time
e2d4 firing_turn
e2d6 flying_mask
e2d8 scope_anim
e2da on_target
e2dc enemy_limit_x
e2de enemy_limit_x_hi
e2e2 shot_slots         2 * number of enemy shots allowed
e2e4 enemy_ceiling
e2e6 enemy_floor
e2e8 loose_time
e2ea formation_time
e2ec wobble_time
e2ee laser_side
e2f4 shaking
e2f8 hit_flash
e2fc in_formation
e302 wobble_left
e306 wobble_phase
e30c rng_hi
e30d rng_lo
e318 formation_left
e31a loose_left
e32c tunnel_fuel_bonus
e32e tunnel_clock
e330 tunnel_kill_points
e332 tunnel_clear_points
e334 tunnel_enemy_wait
e336 tunnel_explosion
e338 tunnel_enemy_hit
e33a tunnel_aim
e33c tunnel_scope_phase
e33e tunnel_enemy_seen
e340 tunnel_shot_active
e344 tunnel_shot_dist
e346 tunnel_shot_x
e348 tunnel_shot_y
e34a tunnel_shot_ofs
e34c tunnel_shot_start
e352 tunnel_enemy_dist
e35c tunnel_enemy_single
e35e tunnel_enemy_x
e360 tunnel_enemy_y
e362 tunnel_enemy_ofs
e364 tunnel_enemy_step
e366 tunnel_end_count
e36e tunnel_scraped
e370 tunnel_shake
e390 tunnel_pos
e39a tunnel_ring
e39c blit_sector_done
e450 bmp_sector_done
e474 tunnel_hit_palette_a
e47e tunnel_hit_palette_b
e488 tab_tunnel_fuel
e49a tab_target_points
e4ac tab_laser_points
e4be tab_missile_points
e4d0 tab_tunnel_kill
e4e2 tab_tunnel_clear
e4f4 tab_shot_slots
e506 tab_enemy_ceiling
e518 tab_enemy_floor
e52a tab_loose_time
e53c tab_formation_time
e54e tab_wobble_time
e560 tab_enemy_limit
e572 tab_enemy_limit_hi
e584 bmp_tunnel_marker
e58a tunnel_scope_poly
e5aa tunnel_scope_rects
e5d2 blit_tunnel_marker
e5e6 rect_tunnel_back
e5f0 blit_tunnel_enemy
e618 blit_tunnel_shot
e62c tunnel_x
e7d8 tunnel_z
e968 tunnel_y
""")

X = table("""
0000 laser_ellipses
0060 bmp_laser          320x85 sheet, drawn at start-up
1fa0 wipe_rects
21f8 cone_x             z*160: enemy shot aiming limits
239c cone_up
2608 cone_down
2874 csp_silence
288e csp_registers      26-byte sound register image sent by INT EEh/25h
28a8 sound_table        24 pointers, lower number = higher priority
2fba engine_step
3020 bmp_gauge          12 sizes of fuel gauge arc, drawn at start-up
350c blit_gauge
36ec gauge_rects
38cc blit_scope_dead
38f4 blit_scope_static
391c bmp_scope_flash
3924 blit_scope_flash
3938 blit_scope_face
394c blit_muzzle_1
3974 blit_muzzle_2
399c muzzle_rects
39f2 bmp_digits
3b88 bmp_scope_face
3f12 bmp_muzzle
401c bmp_shot_sheet
44be bmp_scope_text
4650 missile_ellipses
492e bmp_missile        12 sizes of own missile, drawn at start-up
500a emblem_path        {z, x, y} for each step of the opening zoom
50dc emblem_rects       53 rectangles {left, top, bottom, right, colour}
52f0 city_view_0        what is seen at the tunnel exit, by last sector
5408 city_view_4
5570 city_view_1
5688 city_view_2
5732 city_view_3
58e0 city_view_5
59c6 city_view_6
5b74 city_view_7
""")

C = {
0x0000: ("key_buffer_ptr", """On disk these 4 bytes are a far pointer 0A28:293C telling the loader where
to put the copy-protection key sector.  The loader then overwrites them with
NOPs before jumping here."""),
0x0007: ("start", None),
0x000a: ("main_loop", """MAIN LOOP - one pass per displayed frame while flying over a sector."""),
0x0042: ("victory_sequence", "All nine sectors cleared: dissolve to the text page and show the ending."),
0x01d1: ("merge_pixel", """Copy one 2bpp pixel from the hidden page into the shown page.
ax = x, dx = y, bx = source segment, bp = destination segment."""),
0x0222: ("frame_begin", "Tell the display interrupt that the finished frame may be shown, read keys."),
0x0268: ("key_p", "P: crosshair on/off"),
0x0271: ("key_space", "Space: laser / missile"),
0x027a: ("key_return", "Return: scanner plan view / side view"),
0x02c2: ("flight_controls", None),
0x0300: ("throttle", "Button 2 held: stick up/down changes speed instead of height."),
0x03ed: ("rebuild_steps", "Engine pitch and the steering/climbing ramps all depend on speed."),
0x049a: ("pick_speed", "After a crash, speed comes from the recovery table instead."),
0x0500: ("steer_ramp", "Ease sideways speed in and out through an 8-entry ramp."),
0x056a: ("climb_ramp_unused", None),
0x05fd: ("move_walls", """Bring all 198 wall boxes closer.  z wraps at 1000, so the city repeats.
A box that passes the ship is tested for a crash."""),
0x066f: ("crash_into_wall", "Lose 210 fuel, shake, and bounce backwards for 10 frames."),
0x06a3: ("bounce_back", None),
0x0713: ("move_sideways", "The world moves, not the ship: shift every wall, object and gate in x."),
0x0841: ("move_vertically", None),
0x0984: ("move_gate", None),
0x09fe: ("move_ground_lines", None),
0x0a4f: ("player_missile", """The missile (flies straight, not guided).  Its box is rotated with a pre-computed table, projected,
and its outline rasterised in software into missile_bitmap."""),
0x0c26: ("missile_vs_walls", None),
0x0cbe: ("missile_hits_target", None),
0x0de0: ("project_missile", None),
0x1375: ("outline_line", "Bresenham line (ax,bx)-(cx,dx) into missile_bitmap."),
0x1415: ("outline_plot", "Clear the pixel (ax,bx) in missile_bitmap."),
0x1442: ("move_targets", "16 targets per sector; the core box of each one slides up/down or sideways."),
0x1457: ("move_targets_sideways", None),
0x160e: ("move_targets_up_down", None),
0x175d: ("check_gate", "All 16 targets gone: lower the gate (or win, in the last sector)."),
0x1793: ("project_walls", """Update the objects, then turn walls into rectangles.
screen x = 160 + x/z, screen y = 90 - y/z, done by multiplying with reciprocal[z]."""),
0x1952: ("enemy_volume_calc", "Volume of the enemy hum = nearest enemy's |x|+|y|+z."),
0x1ac8: ("wait_flip", "Wait until the display interrupt has swapped the pages."),
0x1b16: ("draw_scene", "Painter's algorithm: rectangles and sprites layer by layer, far to near."),
0x1cca: ("wipe_in", None),
0x1d1f: ("draw_scope", "Scanner, drawn into its own 80x40 bitmap and copied to the panel."),
0x1da4: ("scope_plan_view", None),
0x1e40: ("scope_side", None),
0x207a: ("draw_panel", None),
0x22e2: ("update_gauges", "Palette effects while dying, fuel gauge and score."),
0x2471: ("draw_score", None),
0x2563: ("project_gate", "Exit gate into the tunnel; flying through it ends the sector."),
0x2608: ("enter_tunnel", None),
0x28b4: ("read_joystick", """INT EEh/1Fh: port A switches are active low, bit 0 up, 1 down, 2 left,
3 right, 4 button 1, 5 button 2."""),
0x294d: ("display_isr", """DISPLAY INTERRUPT (far called by the BIOS at scan line 199).
Swaps pages, paints sky and ground into the new hidden page, and runs the
sound engine every sixth call."""),
0x2a0e: ("sound_tick", """SOUND ENGINE.  sound_request holds one bit per sound (1-24).  The scan gives
each pulse voice the lowest numbered (most important) sound requested."""),
0x2cf6: ("voice1_play", """Copy the current 28-byte step of voice 1 to the sound register image:
+0 control AND/OR word, +2 how to combine it, +8 duration, +0A frequency,
+0C volume, +0E ramp, +10/+12 envelope (270Fh = leave), +16 noise, +18 sine
mask, +1A 1 = another step follows."""),
0x2e08: ("voice2_play", None),
0x2f1a: ("voice3_play", None),
0x2fdc: ("voice_timers", None),
0x308f: ("check_pause", "Function key with scan code 86h pauses, 85h continues."),
0x30c5: ("send_csp", None),
0x30e0: ("unused_stub", None),
0x30f0: ("setup", "One-time set-up, new game, or new sector, depending on game_state/sector."),
0x31f8: ("draw_dashboard", "Draw the instrument panel into both pages."),
0x3399: ("new_game", None),
0x348d: ("opening", "Attract screen, then the gate emblem (53 rectangles) that zooms in."),
0x377f: ("build_tables", None),
0x3849: ("build_bitmaps", "Pre-render missile, gauge and laser images with BLT FILLED ELLIPSES."),
0x3b0d: ("swap_sprites", "The enemy sprites are stored on disk with each byte pair swapped."),
0x3be8: ("rotate_missile", "36 steps of 10 degrees."),
0x3dda: ("new_sector", None),
0x3f6d: ("build_sector", "16 targets x 8 boxes from the per-sector shape tables."),
0x4232: ("build_tunnel", "Turn the path tables (1/2/3 per step) into 200 tunnel ring positions."),
0x4372: ("path_flat", None),
0x4387: ("path_down", None),
0x43a8: ("path_up", None),
0x43c9: ("path_ease_up", None),
0x43e9: ("path_ease_down", None),
0x4409: ("path_valley", None),
0x441d: ("path_hill", None),
0x4431: ("sine", "dx = angle in degrees -> dx = sin * 10000"),
0x447d: ("cosine", None),
0x448e: ("divide_error_isr", "INT 0: a perspective divide overflowed, return a large value of the right sign."),
0x44a0: ("update_objects", """Enemy shots, hits on the player, laser, enemy flight, collisions, depth sort
and choice of sprite size for every object."""),
0x474c: ("shots_vs_player", None),
0x4835: ("repair_damage", "Damaged laser or scanner works again after 1200 frames."),
0x4878: ("shake_screen", "INT EEh/03h moves the whole picture while hit_flash runs."),
0x48f7: ("player_laser", None),
0x4f92: ("spawn_enemies", "Keep at most 8 enemies, launched from targets that still stand."),
0x50e0: ("fly_enemies", None),
0x57e2: ("formation_timer", None),
0x5b37: ("enemy_fire", None),
0x5dac: ("weapon_hits", "Player's laser bolts / missile against enemies and their shots."),
0x5fbd: ("depth_sort", None),
0x603b: ("pick_sprites", "Choose one of 17 drawn sizes from z."),
0x665d: ("pick_shot_sprite", None),
0x6f82: ("pick_weapon_sprite", None),
0x7275: ("pick_explosion", "8 explosion frames."),
0x7482: ("object_done", None),
0x74e0: ("tunnel", """TUNNEL between sectors.  Also used (game_state 5) to start a game.
Has its own frame loop."""),
0x7528: ("tunnel_loop", None),
0x75f3: ("tunnel_advance", None),
0x781c: ("tunnel_scrape", "Touching the wall costs 120 fuel."),
0x788c: ("tunnel_shot", None),
0x7c21: ("tunnel_enemy", None),
0x81df: ("tunnel_explode", None),
0x842b: ("tunnel_draw", None),
0x8723: ("tunnel_draw_ring", None),
0x8b12: ("tunnel_end", None),
0x8c1f: ("rewind_world", None),
0x8c74: ("next_sector", "sector += 1 and load the difficulty tables."),
0x8e20: ("tunnel_exit_view", "Draw the next city's gate rectangles at the end of the tunnel."),
}
del C[0x056a]
