#!/bin/sh
# sound_units.sh: the C unit tests of the sound cards (no game needed): the Sound Blaster's DSP commands and
# their data bytes, its mixer's volumes, those volumes read by one thread while another writes them, and the
# clock of the sound output (the test stands in for the sound device: it needs SDL2's headers, not its library),
# a sound driver loaded where another was, the effects' stereo and echo, and the host's clock past 5 hours (that one links SDL2).
# Run from anywhere; PCRECOMP_INCLUDE (or PCRECOMP_INC) names the pcrecomp headers when the submodule is elsewhere,
# and NUKED_INCLUDE the Nuked OPL3's (left unset, the folder beside that pcrecomp is tried).
set -e
cd "$(dirname "$0")/.."
inc=${PCRECOMP_INCLUDE:-${PCRECOMP_INC:-third_party/pcrecomp/runtime/recomp16}}
opl=${NUKED_INCLUDE:-third_party/nuked-opl3}
[ -f "$opl/opl3.h" ] || opl=$inc/../../../nuked-opl3
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"$inc" -o "$out/sb_dsp" tests/sb_dsp.c runtime/sb.c
"$out/sb_dsp"
# (the mixer's volumes: the real ports, DSP and output, the FM chip stood in for, the output read back from a WAV file)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"$inc" -I"$opl" $(pkg-config --cflags sdl2) -o "$out/sb_mixer" tests/sb_mixer.c runtime/opl.c runtime/sb.c runtime/audio.c runtime/sound_place.c -lm
"$out/sb_mixer" "$out/mixer.wav"
# (the mixer's volumes from the game's thread to the sound device's: one thread writes them, one renders)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -pthread -Iruntime -I"$inc" -I"$opl" $(pkg-config --cflags sdl2) -o "$out/audio_gains" tests/audio_gains.c runtime/opl.c runtime/sb.c runtime/audio.c runtime/sound_place.c -lm
"$out/audio_gains" "$out/gains.wav"
# (the clock test renders hours of sound, frame by frame: built for speed, without the address checks)
cc -O2 -g -Wall -fsanitize=undefined -fno-sanitize-recover=all -Iruntime -I"$inc" -I"$opl" $(pkg-config --cflags sdl2) -o "$out/audio_clock" tests/audio_clock.c runtime/audio.c runtime/sound_place.c -lm
"$out/audio_clock"
# (a sound driver loaded where another was: the new one's routines run)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"$inc" -o "$out/ail_reload" tests/ail_reload.c runtime/aildrv.c
"$out/ail_reload"
# (the host's clock past 5 hours: host.c alone, SDL's counter the test's own; the unused rest of host.c left out)
cc -O1 -g -Wall -ffunction-sections -fdata-sections -Wl,--gc-sections -Iruntime -I"$inc" $(pkg-config --cflags sdl2) -o "$out/host_clock" tests/host_clock.c runtime/host.c $(pkg-config --libs sdl2)
"$out/host_clock"
# (the effects from their place on the picture, and the ring under the ground)
cc -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -Iruntime -I"$inc" -o "$out/sound_place" tests/sound_place.c runtime/sound_place.c -lm
"$out/sound_place"
echo "sound unit tests passed"
