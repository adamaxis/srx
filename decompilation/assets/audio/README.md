# Extracted Windows audio

These are rendered lossless FLAC files for the native Windows port. They are
not raw Z80 fragments, split event records, or screen-capture audio. Every
file decodes to 44.1 kHz, 16-bit, stereo PCM and can be played by current
Windows audio players and Qt multimedia backends without shipping the Genesis
driver.
Finite resources with a verified end are exported through their complete
source event lifetime; persistent or ambiguous streams have an explicit
observation-capture policy below.

The offline extractor boots the ROM's uploaded Z80 sound driver, implements
the Genesis ROM bank window, records YM2612 and SN76489 writes as timed VGM
commands, and renders those commands through a YM2612-capable VGM renderer.
The native game does not run the Z80 driver or consume VGM files.

The table-2 resource table contains 94 indexed slots. The extraction pass
tested all 94 with the source's standalone reset/play command sequence. 65
slots produced non-silent chip output and are present here; 29 slots were
verified no-op/silent entries and are intentionally absent rather than being
added as empty runtime assets. `resources.tsv` is the authoritative alias
list, for example `assets.audio_path("audio.intro.title.stage-1")`.

The source command IDs that have been identified in the ROM are kept in the
aliases and directory names where the evidence is specific: title intro
stages, menu commands, field effects, and world effects. Other entries remain
under `sound-effects/resource-NNN.flac` until a calling screen gives them a
more specific semantic name.

Offline sources:

- `../../input/shadowrun_genesis_us.bin`
- `../../tools/audio/extract_genesis_audio.py`
- `../../tools/audio/render_vgm_flac.py`
- `../../tools/audio/trim_wav.py`

## Source-cadenced intro effects

ROM requests `0x5C` 60 times, every two VBlanks during the SEGA shock, and
requests `0x5D` 19 times, every four VBlanks while revealing the Shadowrun
logo. Their individual resource renders (`resource-092.flac` and
`resource-093.flac`) are useful catalog evidence, but neither one represents
the complete repeated-start sequence. The runtime aliases
`audio.intro.sega-logo-shock-sequence` and
`audio.intro.shadowrun-logo-reveal-sequence` point to composite renders made
from the source-timed Z80 driver and its YM2612/SN76489 register writes. The
host plays one composite file per source sequence; it does not stack complete
stereo files for each source start.

The sequence VGM and FLAC files can be regenerated offline from the US ROM:
run these commands from the `decompilation/` directory.

```powershell
python tools/audio/extract_genesis_audio.py `
  input/shadowrun_genesis_us.bin build/intro-audio-vgm `
  --ids 92 --sequence 0x10 --repeat-count 60 `
  --repeat-interval-frames 2 --seconds 3 `
  --timeline-from-first-command
python tools/audio/render_vgm_flac.py `
  build/intro-audio-vgm/track-092.vgm `
  assets/audio/intro/sega-logo-shock-sequence.flac `
  --library $env:SHADOWRUN_LIBGME --tail-seconds 2
python tools/audio/extract_genesis_audio.py `
  input/shadowrun_genesis_us.bin build/intro-audio-vgm `
  --ids 93 --sequence 0x10 --repeat-count 19 `
  --repeat-interval-frames 4 --seconds 3 `
  --timeline-from-first-command
python tools/audio/render_vgm_flac.py `
  build/intro-audio-vgm/track-093.vgm `
  assets/audio/intro/shadowrun-logo-reveal-sequence.flac `
  --library $env:SHADOWRUN_LIBGME --max-duration-seconds 2.7
```

`SHADOWRUN_LIBGME` should point to an installed libgme shared library. The
offline extractor requires the `z80` Python package; the renderer requires
NumPy and SoundFile. Neither tool nor the Z80/VGM machinery is used by the
game at runtime.

The intermediate VGM files belong in a temporary extraction directory and
must not be copied into this runtime asset tree.

`loop-points.tsv` records the exact exclusive decoded-PCM loop endpoints for
resources whose source stream has two successive restarts. The first part of those FLACs
is an intro; playback starts at frame zero and repeats only the recorded
`loop_start_frame..loop_end_frame` interval. Do not loop the entire file or
reconstruct these points from rounded seconds. These are source-driver timing
boundaries, not a claim that a newly reset software synthesizer has identical
oscillator/envelope state at both ends. A host player must preserve the source
continuity or use a seam-safe loop/crossfade policy; it must not reset a
different synthesized state at the loop start and call that seamless.

## Duration policy

The extractor's trace window is only an observation window; it is never used
as an arbitrary short audio crop. Resources with verified repeatable source
boundaries are traced through two successive source-driver stream restarts;
their FLAC retains
the intro and `loop-points.tsv` identifies the exact repeat interval. One-shot
resources are exported through their final traced chip event plus a two-second
release tail.
The renderer is given the complete observation window for music captures, so
an internal channel restart cannot cut the file short. The final PCM is
encoded losslessly as FLAC; loop metadata remains in decoded sample frames.

Resources 005, 012, 013, and 048 continue producing source chip events without
a standalone stop or repeat boundary during a ten-minute extraction probe.
They are kept as ten-minute persistent streams; native playback stops them at
the source gameplay transition rather than ending at an observation cutoff.
The 121-second NODE_MENU trace still has 350 chip writes after the former
120-second asset boundary, including two YM key-ons.

Resources 014, 015, and 040 have internal or per-channel restarts, but the
present trace does not prove a synchronized whole-track boundary. They remain
120-second observation captures with no `loop-points.tsv` entry. Native
playback stops them by gameplay lifetime until their complete source lifecycle
is traced; it must not infer a loop from the first restart seen in one channel.

## Full regeneration (Timer-A extractor)

Every FLAC in this tree plus `loop-points.tsv` comes from one script (run from
`decompilation/`, ~10 minutes with 7 jobs):

```sh
python ghidra_conversion/tools/rom_research/audio/regen_audio_assets.py \
  input/shadowrun_genesis_us.bin assets build/audio-vgm --jobs 8
(cd gameplay/scripts && lua5.4 tools/gen_audio_manifest.lua ../../assets \
  > ../../assets/audio/audio_manifest.tsv)
```

`--only alias1,alias2` rebuilds a subset without rewriting the loop table.
The resource table and capture policy (looped music, observation renders,
one-shots, the 0x5C/0x5D sequences) live in `regen_audio_assets.py`.

The extractor models the YM2612 Timer A/B (A: 144*7/15 Z80 cycles per count,
B: 16x that). The GEMS DAC/stream path (Z80 0x02B9) busy-waits on Timer A
overflow with interrupts disabled; without the timers song 0x0A, the stage-2
title song 0x11 and 28 DAC sample slots never progressed. All 94 table ids now
render (0 dropped VBlanks). Loop points: `loop_start` is the first stream
restart in absolute ticks (origin includes 4 setup frames), `loop_end` the next
restart at least 60 frames later. Song 0x06: loop start 95763808 ticks =
1603.12 frames.

`0x12` (title stage 3) is a 60 s observation render; DAC one-shots now keep
their real release tail. The regenerated tree is ~193 MB (was ~132 MB).
