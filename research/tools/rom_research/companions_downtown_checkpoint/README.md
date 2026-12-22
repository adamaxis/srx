# Downtown companion reload checkpoint

GPGX/libretro checkpoint, driven with pad input only: cold boot; sell
starting inventory at Ares; pay Stoker; hire Ricky short-term for 155¥ in
Scene 19; ride the Downtown taxi for 20¥. Saved the settled Scene 0 arrival,
then reloaded it and advanced 60 frames. The two `.state` files are the
arrival and post-reload checkpoints; the PNG is the post-reload frame.

At reload +60, the ROM reports Scene 0 and leader world position (4880, 2432)
(raw coordinate units). Live runner slot 1 is Ricky at (4640, 2240); slot 2 is
inactive at (5120, 2240).

## ROM/port comparison

Replayed the arrival state from disk and advanced 60 neutral frames. The
replayed screenshot is pixel-identical to `downtown-after60.png`. Live runner
slot 0 is `(4880, 2432)` and slot 1 is `(4640, 2240)`; slot 1's entity kind is
11, Ricky. Its screen anchor is `(130, 138)` and the visible kind-11 pixels at
`(121, 113)` match 139/143 nonblack pixels of the independently extracted
dir-2/6 frame-3 sprite after Genesis-to-GPGX palette conversion. Those two
source directions and frame 3/idle are pixel-identical, so the still image does
not establish the animation state. Four pixels differ or are covered.

The headless port `shadowrun_ghidra_conversion_qt_field_runner_companions_qa`
passed 1/1 and printed leader `(4700, 4172)` before/after restore and Ricky
`(4802, 3566)->(4805, 3564)`, walk direction 4 frame 3. Its QA sends movement
input after the Downtown helper transition and installs Freya in slot 2 before
saving; the ROM checkpoint above is a cold-boot route with Ricky hired and 60
neutral frames after reloading the taxi-arrival state. These position and pose
readings therefore come from different route inputs and party setups and do
not establish a production port mismatch or a match. A same-input, pad-driven
port Downtown checkpoint remains necessary before closing the comparison.
