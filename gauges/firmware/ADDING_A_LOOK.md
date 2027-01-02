# Adding a look to gauge3_v1

Tree: `/home/claude/fw/gauge3_v1`. All five looks share it. **Create only your own files** (NAME = factory, old_iron, race_dash, flight_deck, rising_fill):

- `display/look_NAME.cpp`
- `tools/fonts/NAME.json`, from which `display/fonts_NAME.h/.cpp` are generated

Do not change `ui.*`, `looks.h`, `gfx.*`, `g3_packet.h`, another look, or the hub. If you need something there, say so in your report. Do not set `LOOK_READY_*` (the coordinator does that, in both copies of `g3_packet.h`).
Model to copy from: `display/look_blackout.cpp`. Your design: `/home/claude/ui/looks/<folder>/look.py` and `png/`.

## The interface
```cpp
#include "looks.h"
#include "fonts_NAME.h"
void look_NAME(Canvas& cv, const G3Packet& p, const UiLocal& L) { ... }   // the name is declared weak in looks.h: defining it switches it on
```
Called for every frame. Draw the WHOLE 480x480 (first paint every pixel: the buffer holds an older frame). Everything else in the file `static`.

- `L.role` 1 EGT, 2 BOOST/BRAKE, 3 UTILITY. `L.link_ok` false: NO SIGNAL page. `p.page[role-1]`: PAGE_MAIN, PAGE_PEAK, PAGE_SETTINGS. `p.util_page`: UP_FRP, UP_LOAD, UP_IAT, UP_BATT, UP_TILT. Gauge 2 shows the brake when `p.flags & F_G2_EBP`.
- `p.val[V_..]`, `p.peak[V_..]` (V_BATT: the lowest), `ui_valid(p, V_..)`. No valid value: show `--`, the word, no needle or bar.
- `p.alarms & A_..`, `p.flags & F_MUTED / F_TEST_MODE / F_SWEEP / F_CAN_OK / F_EGT_PROBE / F_EBP_SUPPORTED`. `ui_selected`, `ui_toast` + `L.toast`.
- **Limits come from `p.set_val[S_EGT_WARN]` and so on. Never the fixed numbers of look.py.** They can lie outside the scale or in the wrong order: clamp (`ui_frac`). Only the rail high zone (27,000) is fixed.
- Blink: `ui_blink(L)` = the bright phase (the PNGs). Draw a calm dark phase with the same layout: nothing may move, the word and the number stay readable, and it must not look like normal or muted. Muted does not blink.
- Settings rows: `ui_setting(p, role, i)` gives name, value AS TEXT, unit, selected, editing. Count: `g3_settings_count(role)` = 3, 6, 6. The rows LOOK and LOOK ALL have a name as value ("FLIGHT DECK", "MIXED") and an empty unit: make them fit. Leave out "STARTING VALUES, NOT SPECS" on those (`is_look`).
- While a LOOK is on trial, `ui.cpp` gives you the main page with the look's name as a toast. Nothing to do.
- Cases that look.py does not have, and that you must draw: an alarm on the value of gauge 2 that is NOT on screen (EBP alarm while BOOST shows, and the reverse), both at once, brake alarm muted, tilt page with a rail alarm, peak and settings pages during an alarm, LOOK rows. They are the `x_` states in `tools/render_previews/states.h`.
- History: `L.hist_n` samples, one per second, newest at index `(L.hist_head - 1 + UI_HIST_N) % UI_HIST_N`. Keep the newest at the right ("NOW"). Fewer than 2: COLLECTING.
- Numbers: `ui_num(buf, size, v, decimals, commas)`.

## Drawing (gfx.h has the full list)
Coordinates are floats as in the SVG, angles in degrees, clockwise, 0 = 3 o'clock, -90 = top.

| SVG / gk | firmware |
|---|---|
| rect fill of the page | `gfx_clear(cv, c)` |
| rect, rounded rect | `gfx_box`, `gfx_rbox`; stroke: `gfx_rbox_line` (r 0 = square corners) |
| `gk.arc` | `gfx_sector(cv, cx, cy, r0, r1, a0, a1, paint, round_ends)` |
| circle fill / stroke | `gfx_dot` / `gfx_circle` |
| line, caps | `gfx_seg(..., CAP_BUTT / CAP_ROUND / CAP_SQUARE)` |
| polygon / polyline | `gfx_poly` / `gfx_stroke` |
| path, curves, rotate, translate, scale | `gfx_begin; gfx_xform; gfx_move; gfx_to; gfx_arc_to; gfx_curve; gfx_close; gfx_fill` |
| linearGradient (vertical) | paint `gfx_vgrad(c0, y0, c1, y1)`. Three stops = two shapes |
| stripes | paint `gfx_hatch`, `gfx_hatch2`. Period and width are measured along x |
| opacity | `Paint q = gfx_solid(c); q.alpha = 90;` or, on a known background, simply the mixed colour |
| clip-path, two-tone text | `static GfxClip k; gfx_clip_all(k); gfx_clip_rect / _circle / _half(k, ...); cv.clip = &k; ...; cv.clip = nullptr;` |
| `gk.text` | `gfx_textf(cv, FONT, x, baseline, s, colour, AL_CENTER, track, TX_MONO)`, width: `gfx_textf_w` |
| radialGradient, costly still background | rings of `gfx_sector`, drawn once with `ui_face(cv, key, draw)`. The key holds everything the face depends on, limits too |

## Fonts
List them in `tools/fonts/NAME.json` (see `blackout.json`; fields are explained in `tools/make_fonts.py`): one entry per size and weight, with only the characters that it needs. Then `python3 tools/make_fonts.py NAME`. `"cap"` = digit height in px, `"size"` = SVG font size. Start every font name with your own two letters (`FA_`, `OI_`, `RD_`, `FD_`, `RF_`).
Bitmaps do not scale: where look.py shrinks a number until it fits, make a few sizes and pick the largest that fits (`big()` in look_blackout.cpp). Aim for less than 700 KB. Only fonts with a licence that allows this (OFL, Apache, GUST): put the licence in the json.
In C++ strings: `"\x7f"` = degree, `"\x80"` = true minus, `"\x81"` = ellipsis. Write `"\x7f" "F"`, never `"\x7fF"`.

## Test
`sh tools/render_previews/run.sh NAME` (about a minute). Output in `/tmp/g3looks_NAME`: `NAME.png` all 66 screens, `NAME_diff.png` against your PNGs. LOOK at both, and at some single screens at full size. Must be clean: no MISSING characters, no NOT FULLY PAINTED, no PATH TOO LONG, no sanitizer stop, no warnings from your file. `G3_FUZZ=40000` before you report. A few % difference on the settings pages is normal (the LOOK row is new).
Speed: `bench` prints the cost against TODAY = 1.00. Stay below 1.0 on average and 1.5 for the slowest. BLACKOUT is 0.22 and 0.54.

## Traps
- No heap, no `std::`, no recursion in drawing. Big arrays `static`: the stack is 8 KB. Use `sinf`, `sqrtf`, `0.5f`, never doubles. No trig per pixel; for many ticks turn a vector step by step (see `ticks()`), all in ONE path.
- A path holds 640 edges. Shapes in one path must run the same way round: the opposite direction cuts a hole.
- Two half-covered edges that touch show a faint seam: let neighbours overlap by 1 px, or paint the larger one first.
- RGB565: very dark greys collapse (`#0d1115` and `#0b0d10` are nearly one colour). Check dark steps at full size.
- A clip has a hard edge. Hide it under a line.
- Random packets hold values far outside the scale, NaN, and `set_idx` past the end. `snprintf` with sizeof, always.
- It has not been compiled for the ESP32 here (no toolchain). Keep to plain C++ that GCC 14 takes in gnu++2b, no PC headers.
