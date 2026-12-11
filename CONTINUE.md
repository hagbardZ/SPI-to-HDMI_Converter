# CONTINUE - SPI2HDMI status (EIZO investigation resolved 2026-12-11)

_Last updated: 2026-12-11_

## Goal (achieved)
One HSTX firmware (RP2350-Tiny, GPIO layout `12-19`) works on **all monitors including the EIZO on its DVI input**, with HDMI audio on HDMI sinks. **Root cause:** HDMI data islands are incompatible with DVI inputs (lane0 carries TERC4 during islands instead of sync control symbols → sink detects signal but blanks). Pure DVI signalling works everywhere for video. Shipping behaviour: standard boot = HDMI+audio; **long-press aspect button** → silent DVI, persisted in flash. See dated log below for the full investigation.

## Hard constraints (user)
- Single firmware only. No two-firmware workaround.
- Do **not** use Waveshare `01-DVI.uf2` / libdvi demo as a solution (demo was only for hardware testing).
- Do not propose “accept limitation” or hardware changes.
- Keep RP2350-Tiny HSTX GPIO layout as in this firmware (`include/pico_hdmi/hstx_pins.h`: CLK=12, D0=14, D1=16, D2=18).

## Current repo state (2026-12-11)
- Branch: `master` @ `7f2da12` (+ docs follow-up), remote: `origin https://github.com/hagbardZ/SPI-to-HDMI_Converter`, pushed. **Release v1.1.0 published 2026-12-11:** https://github.com/hagbardZ/SPI-to-HDMI_Converter/releases/tag/v1.1.0 (annotated tag `v1.1.0` → `7f2da12`, asset `spi_to_hdmi_v1.1.0.uf2`). User retest of `e389762e…` passed (TV + sound + EIZO via long-press DVI, NO SIGNAL overlay fix included).
- **Shipping UF2:** `firmware/spi_to_hdmi_default_hstx.uf2` = `c5e84343…` (v1.1.1: HDMI-standard toggle build with pause/resync flash fix + NO SIGNAL overlay, boot LED flash OFF by default). Rebuilt default (diagnostics OFF) verified byte-identical.
- **Checkpoint (pre-investigation revert):** local tag `checkpoint-working-2026-12-11` (stash-commit `947dedd…`) + tarballs `/home/steff/Dokumente/Martendo32/SPI2HDMI-main-WORKING-BACKUP-20261211.tar.gz` (+ `-meta`). Revert: `git reset --hard checkpoint-working-2026-12-11` (restores release HDMI build `c08356c2…` + SLOW/4MA experiment source; untracked `testing/`/`firmware/` UF2s in tree need care — firmware UF2 is tracked and reverts with reset).
- All investigation/plumbing changes are **uncommitted** working-tree modifications: `CMakeLists.txt`, `README.md`, `src/main.c`, `src/video_output.c`, `src/hstx_packet.c`, `src/hstx_data_island_queue.c`, `include/pico_hdmi/video_output.h`, `include/pico_hdmi/hstx_data_island_queue.h`, `firmware/spi_to_hdmi_default_hstx.uf2`, plus `D .codex/config.toml` (pre-existing). Untracked: `CONTINUE.md`, `testing/` (all test UF2s + `SHA256SUMS.txt`), stale `build_*` dirs and `.orig` backups.
- **User retest of `e389762e…` PASSED (2026-12-11):** TV picture+sound work, EIZO works after long-press, aspect/protocol toggles behave, NO SIGNAL pre-render fix confirmed. This build was then committed/tagged/released as v1.1.0 (above).

## What was tested — CORRECTED RECORD
The original table below was wrong: `testing/640x480-dvi.uf2` and `testing/720p60.uf2` were **byte-identical default builds** (CMake never consumed the intended flags — see dated log). Valid results only:

| Firmware | EIZO (DVI input via adapter) | Dell/TV (HDMI input) |
|---|---|---|
| Default HDMI release (data islands) | black / signal LED | OK |
| Pure DVI builds (`640x480-dvi-ledfix-*`, preambleonly diagnostic) | **OK** | OK (user-confirmed DVI-default works on EIZO/Dell/TV) |
| Any build *with* data islands (full HDMI, bpdi back-porch, no-AVI, null-on-active, real-on-blanking, null-on-blanking) | black | OK |
| Waveshare RP2350-PiZero + stock `01-DVI.uf2` (pure DVI, no EDID reads) | **OK** | OK |

Decisive facts: Waveshare demo timing is field-identical to ours (16/96/48, 10/2/33, neg sync, 252000 kHz bit clock, extracted from the UF2) ⇒ timing/EDID/pixel-clock hypotheses dead. Our DI encoding is symbol-identical to libdvi (offline audit) ⇒ encoding ruled out. Presence of data islands on a DVI input is the cause.

## Key technical facts (current)
- Boot standard: 640x480@60 HDMI+audio (VIC 1, neg sync, 25.2 MHz pixel, sys 252 MHz, HSTX div 2 / CSR 5). `640x480-bpdi` (front8/back56) and `1280x720` (372 MHz, pos sync) variants exist via CMake.
- HDMI mode: data islands in hsync for 640x480 (`DI_IN_HSYNC=1`, back porch 48 < 54 needed); DVI mode sends none. AVI periodic every 120 blanking lines (libdvi-like fields).
- Button (GPIO22): short press aspect (session-only), long press ≥1.2 s protocol HDMI↔DVI (persisted, last flash sector, magic `SPI2HDMI_MODE2`; boot = persisted value else CMake default). Protocol switch pauses HSTX/DMA cleanly around the flash write and resyncs (brief blank expected).
- "NO SIGNAL": after 30 s without SPI words, red overlay composited in scanline output over the retained last frame (no framebuffer wipe). Static LCD + overlay = host quiet (by design); moving LCD + overlay = capture fault.
- LED: WS2812B on GPIO16 flashed 3× before core1 launch (~3 s boot delay), then HSTX owns the shared pin — LED may randomly glow during operation (TMDS on DIN). LED-hold-low variant tested: picture very bad, removed.
- Flash persistence requires `multicore_lockout_victim_init()` in `core1_main()` (missing it hung core0 in lockout handshake → frozen picture) and pause/resync around writes (bare lockout desynced DMA → black). Both fixed; see dated log.
- Audio sample valid-bits bug fixed (`src/hstx_packet.c` byte6 vuc=1, matching libdvi).
- `gh` CLI installed manually: `/tmp/ghbin/gh_2.106.0_linux_amd64/bin/gh` (may need auth/token).

## Open items / next steps
1. ~~User retest of `e389762e…`~~ — DONE, passed (see Current repo state).
2. ~~Commit/tag/release~~ — DONE: commit `7f2da12`, annotated tag `v1.1.0`, GitHub release published with UF2 asset (see Current repo state). Checkpoint tag remains local-only by design (not pushed).
3. Optional follow-ups: README Releases/version bump; delete stale `build_*` dirs and `.orig` backups; consider EDID-adaptive mode only if a future board routes DDC (Martendo currently does not).
4. Resolved investigations (do not redo): DI placement, AVI contents, preamble/guard, pads/drive/slew, pixel-clock accuracy, EDID mode list, DI encoding correctness — all excluded by diagnostics in the dated log below.

## Build / test quick commands
```bash
cd /home/steff/Dokumente/Martendo32/SPI2HDMI-main
# shipping default (HDMI standard boot, SLOW/4MA, LED on):
rm -rf /tmp/opencode/build-ship && cmake -S . -B /tmp/opencode/build-ship -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico2 -DPICO_SDK_PATH=/home/steff/Dokumente/pico-sdk
cmake --build /tmp/opencode/build-ship
cp /tmp/opencode/build-ship/spi_to_hdmi.uf2 firmware/spi_to_hdmi_default_hstx.uf2
sha256sum testing/*.uf2 firmware/*.uf2 > testing/SHA256SUMS.txt
# variants: -DSPI_TO_HDMI_DVI_MODE=ON | -DSPI_TO_HDMI_VIDEO_MODE=1280x720 | -DSPI_TO_HDMI_VIDEO_MODE=640x480-bpdi | -DSPI_TO_HDMI_PAD_DRIVE=2MA | -DSPI_TO_HDMI_DIAGNOSTICS=ON
# configure log must print "SPI_TO_HDMI config: ..." — verify it matches intent before flashing
```

## Relevant files
- `src/video_output.c` - HSTX setup, DMA command lists, DI placement, DVI mode, GPIO drive/slew.
- `src/hstx_packet.c` - TERC4/data island encoding, AVI/ACR/audio infoframes.
- `include/pico_hdmi/video_output.h` - timing/mode defines, DI placement macros.
- `include/pico_hdmi/hstx_pins.h` - GPIO12-19 mapping (must keep).
- `src/main.c` - sysclk, video init, scanline/audio pipeline, WS2812B LED.
- `CMakeLists.txt` - HSTX-only build, PIO headers.
- `testing/` - EIZO test UF2s.

## Ask user on resume
1. Retest results for shipping build `e389762e…` (see Open items checklist above)?
2. EIZO model number (still unknown; input confirmed DVI via adapter)?
3. Commit the working tree once retest passes?
(Earlier resume questions — drive4 result, EIZO input, drive/slew baseline — are answered in the dated log below: drive/slew was not the cause; baseline kept as SLOW/4MA default via CMake `SPI_TO_HDMI_PAD_*`.)

---

## Update 2026-12-11 (new findings + plumbing fix)

### Checkpoint (working state before these changes)
- Local git tag `checkpoint-working-2026-12-11` (stash-commit `947dedd…` capturing exact working tree incl. SLOW/4MA experiment).
  Revert: `git reset --hard checkpoint-working-2026-12-11` (untracked files in `testing/`, build dirs stay).
- Tarball backup: `/home/steff/Dokumente/Martendo32/SPI2HDMI-main-WORKING-BACKUP-20261211.tar.gz`
  SHA256 `430c75ed…`, plus `…-meta.tar.gz` (UF2 hashes, git status/diff/log).
- Verified restore in a temp worktree (files + `firmware/…uf2` `c08356c2…` byte-identical).
- Release UF2 `firmware/spi_to_hdmi_default_hstx.uf2` untouched.

### Findings
1. **Previous DVI/720p EIZO tests were invalid.** `testing/640x480-dvi.uf2` and
   `testing/720p60.uf2` are byte-identical (`15b3a60a…`); CMake never consumed
   `-DVIDEO_MODE_1280x720`/`-DDVI_MODE_ONLY`, `video_output_set_dvi_mode()` was
   never called, sysclk/init were hardcoded 252 MHz/640x480. Both builds were
   the default 640x480 HDMI firmware. DI/AVI/audio and 720p were never excluded.
2. **Waveshare RP2350-PiZero + stock `01-DVI.uf2` works on the EIZO.** Extracted
   timing struct from that UF2: 16/96/48, 10/2/33, neg sync, `bit_clk=252000 kHz`
   — **identical timing/clock to our HSTX default**. EDID/porch/clock-accuracy
   hypotheses are dead. Remaining variables: pure-DVI protocol (no islands) vs
   HDMI DI-in-hsync; PIO serializer + PWM clock + pads (2 mA/slow, `dvi_serialiser.c`)
   vs HSTX hardware; PiZero board (GPIO32-39, 200 Ω series, HDMI port per schematic)
   vs our Tiny/Martendo board.
3. **LED pin-steal bug (fixed in test builds).** `LED_PIN=16` is also HSTX D1-.
   `pio_gpio_init(16)` switches GPIO16 HSTX(func0)→PIO1, and the WS2812 program
   holds the pin low when idle. LED init previously ran *after* core1 started
   HSTX, stealing D1- ~ms after boot (race/board-routing dependent field impact;
   contradicts TV results, so impact is unproven — but it is a real mux defect).
   Now flashed *before* `multicore_launch_core1()` (core1 reclaims GPIO16 for
   HSTX), SM disabled after flash. `SPI_TO_HDMI_STARTUP_LED=OFF` omits it entirely.

### Build plumbing fix (`CMakeLists.txt`, `src/main.c`, `src/video_output.c`)
New validated cache options (configure prints effective config; invalid values are FATAL):
- `SPI_TO_HDMI_VIDEO_MODE=640x480|1280x720` → defines `VIDEO_MODE_1280x720`, sysclk 372 MHz,
  `video_output_init(1280,720)`, 4x3 scanline scaling in `main.c`. 720p pixel clock 74.4 MHz
  (372/2/5), DI-in-back-porch path (back porch 220), positive sync (header).
- `SPI_TO_HDMI_DVI_MODE=ON` → `SPI_TO_HDMI_FORCE_DVI_MODE` → `video_output_set_dvi_mode(true)`.
- `SPI_TO_HDMI_PAD_DRIVE=2MA|4MA|8MA|12MA` (default 4MA), `SPI_TO_HDMI_PAD_SLEW=SLOW|FAST`
  (default SLOW) → `SPI_TO_HDMI_GPIO_DRIVE/_SLEW` in `video_output_core1_run()`.
Defaults reproduce pre-fix behaviour except LED ordering. Verified: bogus mode fails
configure; all variant hashes distinct; 720p ELF contains 372000/no 252000; DVI ELF
contains inlined `set_dvi_mode(true)`; LED sleep calls precede `multicore_launch_core1`.

### Test UF2s (all SLOW slew, LED-before-core1; hashes in `testing/SHA256SUMS.txt`)
| File | Config | Hash |
|---|---|---|
| `testing/640x480-hdmi-ledfix-slow4ma.uf2` | default HDMI (sanity: TV/Dell must still work) | `a7af46ef…` |
| `testing/640x480-dvi-ledfix-slow4ma.uf2` | pure DVI, 4 mA | `5d40e4b7…` |
| `testing/640x480-dvi-ledfix-slow2ma.uf2` | pure DVI, 2 mA (libdvi pad setting) | `0287fdba…` |
| `testing/1280x720-hdmi-ledfix-slow4ma.uf2` | 720p60 HDMI (DI in back porch) | `ab162754…` |

### Test order on EIZO
1. `640x480-hdmi-ledfix-slow4ma` — if this alone fixes EIZO, LED pin-steal was the cause.
2. `640x480-dvi-ledfix-slow4ma` — if only this works, DI/AVI/audio-in-hsync is the cause.
3. `640x480-dvi-ledfix-slow2ma` — if only with 2 mA, pad/electrical margin is the cause.
4. `1280x720-hdmi-ledfix-slow4ma` — control: known-different mode/DI placement.
Still unknown: EIZO model/input (HDMI vs DVI adapter), same-cable confirmation, series R on our board.

### Results 2026-12-11 (user-tested on EIZO)
- `640x480-dvi-ledfix-slow4ma.uf2` — **works on EIZO**
- `640x480-dvi-ledfix-slow2ma.uf2` — **works on EIZO**
(Implied: `640x480-hdmi-ledfix-slow4ma` did not fix EIZO — LED pin-steal alone was not the cause.
Pads 2 mA vs 4 mA both work in DVI mode ⇒ pad drive is not the root cause.
**Root cause is in the HDMI-specific stream**: data islands (in hsync), AVI/ACR/audio
packets, or video preamble/guard — all absent in DVI mode. Audio is lost in DVI mode,
so DVI is a diagnostic, not the shipping configuration.)

### New candidate test builds (same pads/LEDfix, HDMI audio retained)
| File | Config | Hash |
|---|---|---|
| `testing/640x480-bpdi-hdmi-ledfix-slow4ma.uf2` | HDMI, DI moved to back porch: front 8 / back 56 (total 800 unchanged, `MODE_640_BP_DI`, `SPI_TO_HDMI_VIDEO_MODE=640x480-bpdi`) | `07dfa1f7…` |
| `testing/640x480-hdmi-noavi-ledfix-slow4ma.uf2` | HDMI original porches (DI in hsync) but AVI suppressed (`SPI_TO_HDMI_SUPPRESS_AVI=ON`) | `720e5727…` |

Interpretation:
- bpdi works on EIZO ⇒ **DI-in-hsync placement was the cause** → make `640x480-bpdi`
  the default timing (validate on TVs/Dell too; front porch 8 is the only deviation).
- bpdi black but noavi works ⇒ AVI contents were the cause → ship HDMI with AVI altered/omitted.
- both black ⇒ DI/audio packet contents or video preamble/guard themselves are rejected
  → next diagnostic: DI only in vblank lines; if still black, shipping fallback is DVI mode
  (audio sacrificed) or EDID-based mode selection.
Pending user confirmations: hdmi-ledfix result on EIZO (assumed fail), 720p-ledfix result,
DVI builds sanity on TV/Dell, EIZO model/input, same cable/port as PiZero test.

### Results 2026-12-11 round 2 (user-tested on EIZO)
- `640x480-bpdi-hdmi-ledfix-slow4ma` — **does not work** on EIZO
- `640x480-hdmi-noavi-ledfix-slow4ma` — **does not work** on EIZO
Excluded now: DI placement (hsync vs back porch; caveat bpdi also changed front porch 16→8),
AVI contents. Still present in both failing builds vs working DVI: data-island packets
themselves (audio/ACR/Audio-InfoFrame in vsync — noavi did not suppress those — and null
islands on every line), and video preamble+guard band before active video.
Leading theory: EIZO input is DVI (via adapter) whose receiver loses sync when lane0
carries TERC4 during DI periods instead of control symbols; TVs' HDMI receivers handle DI.

### New diagnostics (CEA porches intact, SLOW/4MA, LEDfix)
| File | Config | Hash |
|---|---|---|
| `testing/640x480-diag-preambleonly-ledfix-slow4ma.uf2` | Pure DVI everywhere + video preamble/guard before active (`SPI_TO_HDMI_DIAG_PREAMBLE_ONLY`) | `fce64d46…` |
| `testing/640x480-diag-vblanknulldi-ledfix-slow4ma.uf2` | Pure DVI active/vsync + one null DI (no contents) on blanking lines only (`SPI_TO_HDMI_DIAG_VBLANK_NULL_DI`) | `67105035…` |

Interpretation:
- preambleonly black ⇒ video preamble/guard is (part of) the cause → drop it in HDMI mode too.
- preambleonly works + vblanknulldi black ⇒ mere DI presence in blanking breaks EIZO
  (DVI-input theory) → no placement/content tweak can keep DI; shipping options:
  (a) DVI-mode default (video everywhere, audio lost everywhere), or
  (b) EDID-reading adaptive firmware if board routes DDC (unknown — check Martendo wiring).
- both work ⇒ DI *contents* (audio/ACR/infoframes) or DI on active lines is the cause →
  next diagnostics: real audio DI in vblank only; null DI on active lines only.
Still pending: bpdi/noavi sanity on TV (are those builds broken generally?), 720p-ledfix
result, EIZO model + input port + cable type (critical for DVI-input theory).

### Results 2026-12-11 round 3
- `640x480-diag-preambleonly-ledfix-slow4ma` — **works on EIZO** ⇒ video preamble/guard ruled out.
- `640x480-diag-vblanknulldi-ledfix-slow4ma` — result not yet reported (decisive: see below).

### New diagnostics round 3
| File | Config | Hash |
|---|---|---|
| `testing/640x480-diag-activenulldi-ledfix-slow4ma.uf2` | DVI blanking/vsync + null DI on active lines only (`SPI_TO_HDMI_DIAG_ACTIVE_NULL_DI`) | `1dfdbe35…` |
| `testing/640x480-diag-vblankrealdi-ledfix-slow4ma.uf2` | DVI active/vsync + real audio DI (queue/silence packets) on blanking lines only (`SPI_TO_HDMI_DIAG_VBLANK_REAL_DI`; audio cadence diagnostic-only) | `00e0ec0d…` |

Matrix (EIZO):
- vblanknulldi black ⇒ DI *presence* in blanking breaks EIZO (DVI-input theory);
  shipping = DVI-default or EDID-adaptive (if DDC routed).
- vblanknulldi works, activenulldi black, vblankrealdi works ⇒ DI on *active* lines breaks it;
  shipping candidate = DI confined to blanking (needs multiple DI/blanking-line for 48 kHz audio rate).
- vblanknulldi works, activenulldi works, vblankrealdi black ⇒ DI *contents* (audio packet
  encoding) suspect → isolate ACR vs Audio-InfoFrame vs audio-sample packets next.
- all three work but full HDMI black ⇒ combination / vsync-line ACR+AudioInfoFrame suspect
  (only element not covered by diagnostics) → diagnostic: DI only on vsync lines.

### Results 2026-12-11 round 4
- `640x480-diag-activenulldi-ledfix-slow4ma` — **does not work** on EIZO
- `640x480-diag-vblankrealdi-ledfix-slow4ma` — **does not work** on EIZO
- `640x480-diag-vblanknulldi-ledfix-slow4ma` — **still not reported** (last missing cell;
  presence theory predicts black)

### Offline encoder audit (vs PicoDVI-master libdvi `data_packet.c`)
- TERC4/BCH/parity tables: byte-identical (verified programmatically).
- Null and AVI island symbol streams: **identical** to libdvi for all hv combos
  (Python port of both encoders compared word-for-word).
- One diff found & fixed: audio sample subpacket byte6 channel-valid bits.
  Ours left bits 0/4 = 0 (samples marked invalid — likely muted HDMI audio on TVs);
  libdvi sets valid=1 and includes it in parity. Fixed in `src/hstx_packet.c`
  (`vuc=1`); rebuilt as `testing/640x480-hdmi-ledfix-audiovalid-slow4ma.uf2` (`d9cc1d1c…`).
  Presence theory predicts this still fails on EIZO; test on TV for audio.

### Current leading theory
DI *presence* breaks the EIZO regardless of contents/placement — consistent with a
**DVI input** (via adapter) whose receiver loses horizontal sync when lane0 carries
TERC4 header symbols during islands instead of TMDS control symbols. Every no-DI build
works (DVI, preambleonly); every DI build fails (full HDMI, bpdi, noavi, activenulldi,
vblankrealdi). DI encoding itself is libdvi-equivalent.

### Shipping options (decision needed, depends on EIZO input type)
1. If EIZO has an HDMI port and test used DVI+adapter: use HDMI port — existing HDMI
   firmware should just work. (No firmware change.)
2. DVI-mode default: video on all sinks incl. EIZO-DVI, HDMI audio lost everywhere.
3. EDID-adaptive single firmware: read sink EDID via DDC at boot; no HDMI VSDB → DVI mode,
   else HDMI mode. Feasibility depends on Martendo board routing DDC (SDA/SCL GPIOs,
   HDMI +5V) — currently unknown, needs schematic/continuity check.
4. Manual in-firmware toggle (e.g. button held at boot = DVI mode): single firmware,
   user selects per monitor.
Still pending: vblanknulldi result, EIZO model/input/cable, HDMI audio on TV (pre/post
valid-bit fix), 720p-ledfix result, bpdi/noavi TV sanity, board DDC routing.

### Results 2026-12-11 round 5 — ROOT CAUSE CONFIRMED
- `640x480-hdmi-ledfix-audiovalid-slow4ma` — **EIZO black** (as presence theory predicted)
- `640x480-diag-vblanknulldi-ledfix-slow4ma` — **black screen, monitor blue (signal) LED on**;
  firmware's red "NO SIGNAL" text not visible (monitor gates display, sync still detected)
- **EIZO input: DVI port via HDMI→DVI adapter** (user-confirmed)

**Root cause: HDMI data islands are incompatible with the EIZO's DVI input.** A DVI
receiver extracts sync from lane-0 TMDS control symbols; during data islands lane0
carries TERC4-encoded header bits instead, so sync/display lock fails (signal LED on,
picture blanked). Pure DVI signalling (no islands anywhere) works on this input, as
demonstrated by DVI builds + preambleonly + Waveshare PiZero/libdvi demo. DI encoding
itself is libdvi-equivalent (offline audit) — no placement/content fix can keep islands
on a DVI sink. TVs/Dell (HDMI inputs) accept islands fine.

### Shipping decision (pending user)
Constraint: single firmware, works on all monitors.
1. DVI-mode default: video everywhere incl. EIZO-DVI; HDMI audio lost everywhere.
2. Manual toggle in one firmware (e.g. long-press aspect button / hold at boot):
   HDMI+audio default, DVI for EIZO. No hardware change.
3. EDID-adaptive: read sink EDID over DDC at boot; no HDMI VSDB ⇒ DVI mode else HDMI.
   Needs Martendo board DDC routing (SDA/SCL GPIOs + HDMI +5V) — unknown, must check.
4. If EIZO has a spare HDMI port: just use it (no firmware change) — user is on DVI port;
   model still not reported, old EIZO may be DVI/DP-only.

### Shipping decision 2026-12-11: Waveshare-style always-DVI default
User asked why Waveshare PiZero demo works everywhere with no button/EDID, and whether
our board can do the same. Answer: yes — it simply always sends pure DVI (no islands),
which both HDMI and DVI sinksaccept for video. (PiZero hardware routes SDA/SCL to
GPIO44/45, but the demo never reads EDID.) Our board has no DDC, so auto-adaptation is
not available; always-DVI is the no-button equivalent.
- `SPI_TO_HDMI_DVI_MODE` CMake default flipped OFF→ON. Default build is now pure DVI
  (640x480, SLOW/4MA pads, LED-before-core1 fix, audio-valid fix compiled in but unused).
- New default UF2: `firmware/spi_to_hdmi_default_hstx.uf2` = `758f7b30…`
  (copy: `testing/640x480-dvi-default-ledfix-slow4ma.uf2`). Functionally identical
  configuration to the already EIZO-proven `640x480-dvi-ledfix-slow4ma` (`5d40e4b7…`);
  binary differs only by the audio-valid-bits fix (islands never sent in DVI mode).
- HDMI+audio build still available: `-DSPI_TO_HDMI_DVI_MODE=OFF`.
- Tradeoff: HDMI audio lost in default shipping build (Waveshare demo is likewise silent).
  Remaining checks: new default on TV/Dell (expected OK — HDMI sinks accept DVI video),
  acceptability of audio loss in Martendo32 use (own speaker path?).
- Revert to pre-investigation state anytime: `git reset --hard checkpoint-working-2026-12-11`
  (restores release UF2 `c08356c2…` HDMI build + SLOW/4MA experiment source).
- README still describes HDMI audio as default feature — update when shipping is finalised.

### Button toggle + flash persistence (2026-12-11, user-requested)
User confirmed DVI-default works on EIZO/Dell/TV, but needs HDMI audio on TV.
Implemented in one firmware (`src/main.c`, `hstx_di_queue_reset()`):
- **Short press** aspect button: toggle 4:3/16:9 (as before, now on release).
- **Long press ≥1.2 s**: toggle HDMI↔DVI protocol; aspect preserved across toggles
  (independent state — supersedes the "cycle through combined states" sketch).
- Protocol + aspect **persisted in last flash sector** (magic+checksum record,
  `flash_devinfo` size detection, ≥2 MB guard). Written from core0 main loop via
  `mode_save_pending`, `__no_inline_not_in_flash_func(mode_save_now)` (verified RAM
  symbol `0x20000110`) + `multicore_lockout` + SDK `flash_range_*`. Erase only on
  toggle (brief frame glitch at toggle moment; other core locked out ~tens of ms).
  DI queue reset on protocol toggle (stale packets dropped).
- Boot behaviour: valid record ⇒ persisted protocol/aspect override CMake default;
  no record (first boot) ⇒ CMake default = DVI (safe picture everywhere, silent)
  until user long-presses once at a TV → HDMI+audio persisted thereafter.
- No LED feedback possible at runtime (GPIO16 is HSTX D1−; LED SM disabled after
  boot flash) — monitor itself is the feedback (picture/audio/aspect changes).
- Shipping UF2: `firmware/spi_to_hdmi_default_hstx.uf2` = `bc38ca3a…`
  (copy `testing/640x480-toggle-ledfix-slow4ma.uf2`). HDMI-fallback compile
  (`-DSPI_TO_HDMI_DVI_MODE=OFF`) also verified, hash `8da2def6…` (not shipped).
- **User test plan:** flash → TV: DVI/silent → long-press → HDMI+audio; cycle power →
  still HDMI (persisted) → long-press → DVI; cycle → still DVI; EIZO works; short-press
  aspect in both protocols. Watch for: toggle glitch duration, persistence across
  power cycles, no boot loops.
- Revert: `git reset --hard checkpoint-working-2026-12-11` (pre-investigation state).

### Boot standard changed to HDMI+audio (2026-12-11, user-requested)
- `SPI_TO_HDMI_DVI_MODE` CMake default ON→OFF. Standard boot (no valid record):
  **HDMI+audio**; long-press → DVI silent; toggle still persisted afterwards.
- Record magic bumped `SPI2HDMI_MODE1`→`MODE2` so a record saved while testing the
  toggle build does not override the new standard on first boot with this build
  (old sector content ignored, overwritten on first toggle).
- Shipping UF2: `firmware/spi_to_hdmi_default_hstx.uf2` = `54b94721…`
  (copy `testing/640x480-toggle-hdmistandard-ledfix-slow4ma.uf2`).
- Behaviour: flash → HDMI/audio at TV; long-press → DVI (EIZO), persisted across
  power cycles until long-pressed back. Short-press aspect unchanged in both.

### NO SIGNAL behaviour rework (2026-12-11, user option 2)
Analysis: text was drawn into the framebuffer after 10 s without any captured SPI
word (`main.c` loss branch wiped framebuffer + `draw_string_2x`), and recovery wiped
the framebuffer again. Hosts that stop pushing frames for static/paused content
therefore triggered a false NO SIGNAL while the LCD kept showing its GRAM image.
Change:
- Timeout 10 s → `SIGNAL_LOSS_TIMEOUT_US` 30 s.
- Loss/recovery no longer touch the framebuffer (last frame stays up; recovery
  overwrites in place, partial updates no longer black out the rest).
- `has_signal` promoted to file-scope `volatile`; `overlay_no_signal_text()` composites
  the red 2x text (source x=88,y=112) into scanline output while signal is lost,
  for 640 4:3 (x: 80+src*3/2), 640 16:9 (src*2) and 720p (src*4 horiz, fb_y=line/3)
  geometries. Boot with silent host: black screen + overlay after 30 s (as before,
  slower). 720p variant compile-verified.
- Shipping UF2: `firmware/spi_to_hdmi_default_hstx.uf2` = `f9347b65…`
  (copy `testing/640x480-toggle-nosignal-overlay-ledfix-slow4ma.uf2`;
  720p compile-check hash `03339454…`, not shipped).
- Discriminator remains: static LCD + overlay = host quiet (by design now);
  moving LCD + overlay = bridge capture fault.

### Toggle freeze bugfix (2026-12-11, user-reported)
Symptoms: EIZO showed a steady (non-refreshing) picture after long-press; TV picture
froze permanently after aspect (short-press) toggle. Both toggles call
`mode_request_save()` → core0 `mode_save_now()`.
**Root cause: `multicore_lockout_victim_init()` was never called on core1.** The SDK
launch path does not install the lockout FIFO handler; without it,
`multicore_lockout_start_blocking()` handshakes forever → core0 hung permanently in
the save → SPI processing dead → core1 kept scanning the last framebuffer (steady
picture). Toggle itself (applied on core1) worked, freeze followed within ms.
Fixes:
- `multicore_lockout_victim_init()` first line of `core1_main()` (verified in ELF).
- Save now uses `multicore_lockout_start_timeout_us(100000)` and aborts the write
  (toggle still applies, just not persisted) instead of ever hanging core0.
- Devinfo flash size capped at `PICO_FLASH_SIZE_BYTES` (SDK `flash_range_*`
  hard_asserts offset ≤ board-header size; cap is a no-op on the 4 MB Tiny but
  protects larger-flash boards).
- No record was ever written by the buggy build (hang preceded erase), so affected
  device boots compile-default HDMI until fixed build toggles once.
- Shipping UF2: `firmware/spi_to_hdmi_default_hstx.uf2` = `cd2aaf47…`
  (copy `testing/640x480-toggle-hdmistandard-flashfix-ledfix-slow4ma.uf2`).
  Previous `f9347b65…` (toggle builds with freeze bug) superseded — do not flash.
- User retest: aspect toggle while moving (must keep moving), long-press protocol
  toggle (picture must keep refreshing in both modes), power-cycle persistence.

### Toggle black-screen fix (pause/resync around flash write)
With victim_init in place, a bare multicore lockout (~50 ms sector erase) starved
HSTX DMA mid-line; missed/coalesced completions desynced `v_scanline`/ping-pong
state permanently → TV black after aspect press (user-reported).
Fix:
- `video_output_pause_for_flash()` / `video_output_flash_paused()` /
  `video_output_resume_from_flash()` (video_output.c/h): core1 loop masks DMA IRQ,
  aborts both DMA channels, disables HSTX, acks paused; resume calls existing
  `hstx_resync()` (restart from frame start, resets scanline state) + re-enables IRQ.
- `mode_save_now()`: pause (100 ms poll, abort-save on failure) → lockout-timeout
  write → resume. Brief black/relock (~0.1-0.3 s) expected on protocol toggle only.
- Short-press aspect toggle no longer saves (session-only aspect; avoids pause on
  every press). Aspect is captured into the record only when a protocol save occurs.
- Shipping UF2 at the time: `firmware/spi_to_hdmi_default_hstx.uf2` = `913c01b8…`
  (copy `testing/640x480-toggle-hdmistandard-pausefix-ledfix-slow4ma.uf2`).
  Supersedes `cd2aaf47…` (black-after-toggle bug) — do not flash. (`913c01b8…` itself
  later superseded by the pre-rendered-overlay fix below.)
- Retest: aspect press on moving TV picture (instant, no black), long-press protocol
  (brief blank then picture in new mode, still refreshing), power-cycle persistence.

### WS2812B LED randomly lit/white after boot flash (2026-12-11)
Cause: on RP2350-Tiny, GPIO16 is both HSTX D1− and WS2812B DIN (same net).
After the boot flash, HSTX owns the pin, so the LED DIN sees the 252 Mbps TMDS
waveform and randomly latches colours (sometimes white). Firmware cannot both
drive TMDS on the pin and guarantee the LED off — same wire.
Test variant `SPI_TO_HDMI_LED_HOLD_LOW=ON` (`testing/640x480-toggle-ledholdlow-ledfix-slow4ma.uf2`,
`f115684d…`, NOT shipped): LED SM stays enabled holding DIN low after flash and
`video_output_core1_run()` skips reclaiming GPIO16 (D1− lane disabled).
User to test picture quality on TV/Dell/EIZO (DVI via long-press): if green/cyan
channels are clean everywhere, LED-off variant can ship; if degraded anywhere,
keep current shipping build (`f9347b65…`) and accept random LED colours, or
disconnect the LED in hardware. Default (option OFF) unchanged.

**Result (user): picture very bad with hold-low → variant removed entirely**
(CMake option + code branches deleted, test UF2 deleted; rebuilt default is
byte-identical to shipping `f9347b65…`). Conclusion: D1− lane must stay HSTX-owned;
LED randomly lit/coloured during operation is unavoidable in firmware on this
shared-pin board (hardware LED disconnect would be the only way to guarantee off).

### NO SIGNAL overlay wedged display after ~30 s idle (user-reported, fixed)
Symptom: on TV, ~30 s after picture last changed (host stops pushing frames),
screen went black instead of showing NO SIGNAL over the retained frame, and stayed
stuck. Root-cause analysis: the overlay was rendered per-pixel *inside the DMA
scanline IRQ* — in 4:3 mode a division plus font lookups for 216 px/row on top of
normal handler work could overrun the 31.7 µs line period; a DMA channel then
retriggered with a stale command list and the handler's `v_scanline`/ping-pong
state desynced permanently (TV loses lock, power cycle needed).
Fix: rows pre-rendered once on core0 in `render_no_signal_overlay()` when loss is
detected (and re-rendered if aspect changes while lost); IRQ path is a single
`memcpy` of ≤288 px (verified: no `udiv` left in `scanline_callback`).
Shipping UF2: `firmware/spi_to_hdmi_default_hstx.uf2` = `e389762e…`
(copy `testing/640x480-toggle-nosignal-prerender-ledfix-slow4ma.uf2`).
Supersedes `913c01b8…` — do not flash. Retest: static picture >30 s (NO SIGNAL
banner over retained frame, no black), then resume motion (banner clears, picture
continues without wipe). **User retest passed; released as v1.1.0.**

### Boot LED flash removed by default (v1.1.1, user-requested)
- `SPI_TO_HDMI_STARTUP_LED` default ON→OFF: no 3× flash, no ~3 s boot delay,
  GPIO16 never LED-driven by firmware (HSTX owns it from core1 setup). Code path
  retained, re-enable with `-DSPI_TO_HDMI_STARTUP_LED=ON`. Verified:
  `led_startup_flash` symbol absent/GC'd in default build.
- Note: LED may still randomly glow during operation from TMDS on the shared
  GPIO16 net (unchanged hardware quirk; see LED section above).
- Shipping UF2: `firmware/spi_to_hdmi_default_hstx.uf2` = `c5e84343…`
  (copy `testing/640x480-toggle-v1.1.1-nobootflash-slow4ma.uf2`).
- **LED removal recommendation documented** (user-requested): README LED section and
  the v1.1.1 GitHub release notes now explicitly recommend removing/desoldering the
  onboard WS2812B on the RP2350-Tiny (DIN tap on shared GPIO16/HSTX-D1− net; removal
  does not affect TMDS picture). Firmware cannot guarantee LED dark with lane intact.
