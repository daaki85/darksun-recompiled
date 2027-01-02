#!/bin/sh
# wide_units.sh: the wide view's C unit tests (no game needed, but for wide_item_fit's letters): window mask, hit regions, creation panel, the pointer off the game's screen, map zoom, the glide of standing figures, the colors kept between pictures, the far figures' shadows, the passes' memory copy, where game data may be read, the maps' richer colors, the shadows that follow the clock; and the builder's command line on Windows; the map's clicks beside
# the combat log and while the map is busy.
# One command a line, so set -e stops at a compile failure too.
set -e
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -Wall -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/wide_windows" tests/wide_windows.c runtime/wide_windows.c runtime/own_colors.c runtime/shines.c runtime/paints.c -lm
"$out/wide_windows"
cc -O1 -Wall -o "$out/panel_hit" tests/panel_hit.c
"$out/panel_hit"
cc -O1 -Wall -DCREATION_PURE -o "$out/wide_creation" tests/wide_creation.c runtime/wide_creation.c
"$out/wide_creation"
cc -O1 -Wall -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/wide_pointer" tests/wide_pointer.c runtime/wide_pointer.c runtime/paints.c runtime/shines.c runtime/own_colors.c -lm
"$out/wide_pointer"
cc -O1 -Wall -o "$out/wide_zoom" tests/wide_zoom.c
"$out/wide_zoom"
cc -O1 -Wall -fsanitize=address,undefined -o "$out/wide_kept" tests/wide_kept.c
"$out/wide_kept"
cc -O1 -Wall -fsanitize=address,undefined -o "$out/wide_still" tests/wide_still.c
"$out/wide_still"
cc -O1 -Wall -fsanitize=address,undefined -o "$out/wide_hd2d_reach" tests/wide_hd2d_reach.c -lm
"$out/wide_hd2d_reach"
cc -O1 -Wall -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/wide_ease" tests/wide_ease.c runtime/shines.c runtime/paints.c runtime/own_colors.c -lm
"$out/wide_ease"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/own_colors" tests/own_colors.c runtime/own_colors.c runtime/shines.c runtime/paints.c -lm
(cd "$out" && ./own_colors)
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/shines" tests/shines.c runtime/shines.c runtime/paints.c runtime/own_colors.c -lm
(cd "$out" && ./shines)
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -o "$out/picture_unpack" tests/picture_unpack.c
"$out/picture_unpack"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/paints" tests/paints.c runtime/shines.c runtime/paints.c runtime/own_colors.c -lm
(cd "$out" && ./paints)
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/panel_colors" tests/panel_colors.c -lm
(cd "$out" && ./panel_colors)
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/vga_inks" tests/vga_inks.c runtime/vga.c
"$out/vga_inks"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/vga_retrace" tests/vga_retrace.c runtime/vga.c
"$out/vga_retrace"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -o "$out/wide_light" tests/wide_light.c
"$out/wide_light"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -o "$out/wide_glow" tests/wide_glow.c -lm
"$out/wide_glow"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/wide_shown" tests/wide_shown.c runtime/shines.c runtime/paints.c runtime/own_colors.c -lm
"$out/wide_shown"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -o "$out/wide_lift" tests/wide_lift.c -lm
"$out/wide_lift"
cc -O1 -Wall -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/wide_soft" tests/wide_soft.c runtime/shines.c runtime/paints.c runtime/own_colors.c -lm
"$out/wide_soft"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/wide_hours" tests/wide_hours.c runtime/shines.c runtime/paints.c runtime/own_colors.c -lm
"$out/wide_hours"
cc -O2 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $(sdl2-config --cflags) -ffunction-sections -fdata-sections -Wl,--gc-sections -o "$out/wide_rich" tests/wide_rich.c runtime/wide_rich.c runtime/wide_sun.c runtime/wide_cut.c runtime/wide_relief.c runtime/wide_things.c $(sdl2-config --libs) -lm
(cd "$out" && ./wide_rich)
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -o "$out/wide_relief" tests/wide_relief.c runtime/wide_relief.c -lm
"$out/wide_relief"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -o "$out/message_bar" tests/message_bar.c
"$out/message_bar"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -o "$out/wide_walls" tests/wide_walls.c runtime/wide_walls.c runtime/wide_cut.c -lm
"$out/wide_walls"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -o "$out/wide_rays" tests/wide_rays.c runtime/wide_cut.c -lm
"$out/wide_rays"
cc -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -o "$out/wide_shed" tests/wide_shed.c runtime/wide_shed.c runtime/wide_walls.c runtime/wide_cut.c -lm
"$out/wide_shed"
cc -O2 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $(sdl2-config --cflags) -o "$out/wide_sun" tests/wide_sun.c runtime/wide_sun.c runtime/wide_cut.c runtime/wide_things.c $(sdl2-config --libs) -lm
(cd "$out" && ./wide_sun)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -ffunction-sections -fdata-sections -Wl,--gc-sections $(sdl2-config --cflags) -o "$out/wide_shadows" tests/wide_shadows.c runtime/wide_things.c runtime/wide_sun.c runtime/wide_cut.c $(sdl2-config --libs) -lm
"$out/wide_shadows"
cc -O1 -Wall -o "$out/wide_copy" tests/wide_copy.c
"$out/wide_copy"
cc -O1 -Wall -o "$out/guest_data" tests/guest_data.c
"$out/guest_data"
cc -O1 -Wall -o "$out/frame_rate" tests/frame_rate.c
"$out/frame_rate"
cc -O1 -Wall -o "$out/win_quote" tests/win_quote.c
"$out/win_quote"
# (the wide map's clicks with the real handlers: beside the combat log's panel, and while the map is busy; SDL2)
sdl="$(pkg-config --cflags sdl2)"; sdl_libs="$(pkg-config --libs sdl2) -lm"
cc -O1 -w -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/calendar" tests/calendar.c runtime/picker.c runtime/pad.c runtime/host_names.c runtime/loader_files.c $sdl_libs -lm
timeout 10 "$out/calendar" "$out/pages"
cc -O1 -Wall -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/titlebar" tests/titlebar.c runtime/pad.c runtime/loader_files.c $sdl_libs -lm
SDL_VIDEODRIVER=dummy "$out/titlebar"
# (a pretend controller: the pointer, clicks and keys a window gets of it)
cc -O1 -Wall -Iruntime $sdl -o "$out/pad" tests/pad.c $sdl_libs -lm
timeout 60 "$out/pad"
wide_srcs="runtime/pointer_test.c runtime/wide_screens.c runtime/wide_windows.c runtime/wide_things.c runtime/wide_creation.c runtime/conversation_art.c runtime/ravager_blit.c runtime/own_colors.c runtime/shines.c runtime/paints.c runtime/wide_rich.c runtime/wide_sun.c runtime/wide_relief.c runtime/wide_walls.c runtime/wide_shed.c runtime/wide_cut.c runtime/shop_shelf.c runtime/pad.c runtime/sound_place.c runtime/fight_text.c tests/hd2d_off.c"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_panel_layer" tests/wide_panel_layer.c runtime/own_colors.c runtime/shines.c runtime/paints.c runtime/wide_rich.c runtime/wide_sun.c runtime/wide_relief.c runtime/wide_walls.c runtime/wide_things.c runtime/wide_pointer.c runtime/pointer_test.c runtime/sound_place.c tests/hd2d_off.c $sdl_libs
"$out/wide_panel_layer"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_look" tests/wide_look.c runtime/conversation_art.c runtime/own_colors.c runtime/shines.c runtime/paints.c $sdl_libs
"$out/wide_look"
# (the talk box's words when the speaker's face changes, and its letters' one size)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_speech" tests/wide_speech.c runtime/own_colors.c runtime/shines.c runtime/paints.c $sdl_libs
"$out/wide_speech"
# (the creation board's picture kept: neither a window drawn over it nor the map)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_board" tests/wide_board.c runtime/wide.c runtime/wide_pointer.c runtime/host_names.c $(echo $wide_srcs | sed 's|runtime/wide_screens.c||') $sdl_libs
"$out/wide_board"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_rim_panel" tests/wide_rim_panel.c $wide_srcs $sdl_libs
"$out/wide_rim_panel"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_rim_aim" tests/wide_rim_aim.c $wide_srcs $sdl_libs
"$out/wide_rim_aim"
# (a window that opens under the click doesn't come with an item grabbed)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/window_release" tests/window_release.c $wide_srcs $sdl_libs
"$out/window_release"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_edges" tests/wide_edges.c runtime/wide_pointer.c runtime/host_names.c $wide_srcs $sdl_libs
"$out/wide_edges"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_busy_click" tests/wide_busy_click.c $wide_srcs $sdl_libs
"$out/wide_busy_click"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_panel_busy" tests/wide_panel_busy.c $wide_srcs $sdl_libs
"$out/wide_panel_busy"
# (a window closed while its script goes on: the last canvas stays till the map is back)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_window_closing" tests/wide_window_closing.c runtime/wide_pointer.c runtime/host_names.c $wide_srcs $sdl_libs
"$out/wide_window_closing"
# (a level-up's windows over the map: creation's size, and the pointer drawn over them)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_level_up" tests/wide_level_up.c runtime/wide_pointer.c runtime/host_names.c $wide_srcs $sdl_libs
"$out/wide_level_up"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_panel_ground" tests/wide_panel_ground.c $wide_srcs $sdl_libs
"$out/wide_panel_ground"
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_panel_rows" tests/wide_panel_rows.c $wide_srcs $sdl_libs
"$out/wide_panel_rows"
# (the wide shop's shelf: the good clicked while its page turns under the resting hand)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_shop_click" tests/wide_shop_click.c $wide_srcs $sdl_libs
"$out/wide_shop_click"
# (what dsun.ini keeps of the window: nothing from a run without one)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/host_display" tests/host_display.c $wide_srcs $sdl_libs
"$out/host_display"
# (a pick window on the creation board shown whole or not at all, both games' windows)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_pick_window" tests/wide_pick_window.c tests/hd2d_off.c $sdl_libs
"$out/wide_pick_window"
# (DONE's search for a pick starts afresh with each board: the real pick_autoclick, icons and a clock of the test's own)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_done_search" tests/wide_done_search.c tests/hd2d_off.c $sdl_libs
"$out/wide_done_search"
# (the wide map in the game's fades: a rest's)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -o "$out/wide_fade" tests/wide_fade.c
"$out/wide_fade"
# (the item board's rows, with the address checks: a box of any sixteen lines)
cc -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_item_rows" tests/wide_item_rows.c runtime/conversation_art.c runtime/own_colors.c runtime/shines.c runtime/paints.c $sdl_libs
"$out/wide_item_rows"
# (every word of the board in the games' own letters, where game/ has them: the weapon texts keep their last line)
cc -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_item_fit" tests/wide_item_fit.c runtime/conversation_art.c runtime/own_colors.c runtime/shines.c runtime/paints.c $sdl_libs
if [ -f game/ds1/RESOURCE.GFF ]; then ASAN_OPTIONS=detect_leaks=0 "$out/wide_item_fit" game/ds1 0; fi
if [ -f game/ds2/RESOURCE.GFF ]; then ASAN_OPTIONS=detect_leaks=0 "$out/wide_item_fit" game/ds2 1; fi
# (a map pass that takes too long, on a busy computer or in a loop, and the map after its rest)
cc -O1 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" $sdl -o "$out/wide_rest" tests/wide_rest.c $wide_srcs runtime/host_names.c $sdl_libs
"$out/wide_rest" 2>"$out/wide_rest.log" || { cat "$out/wide_rest.log"; exit 1; }
# (the names over figures, read from the helper's slots: whole, and clear of the interface and each other)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/fight_text" tests/fight_text.c runtime/fight_text.c runtime/wide_things.c
"$out/fight_text"
# (the picture a figure shows, in an attack too)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}" -o "$out/wide_things" tests/wide_things.c runtime/wide_things.c
"$out/wide_things"
echo "wide unit tests passed"
