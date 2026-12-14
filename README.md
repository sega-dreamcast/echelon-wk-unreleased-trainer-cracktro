# Echelon - trainer menu (Wayne Kerr, unreleased, 2001) - Dreamcast rebuild

A trainer menu Wayne Kerr made for Echelon and never released: a tunnel of green
wireframe squares, copper bars, the menu text and a scroller, with "Happier
Sundays" by Radix. The only surviving version is the HTML5 one preserved on
Flashtro (https://flashtro.com/echelon-trainer-menu/); this is a rebuild of it
for the Dreamcast, in C with KallistiOS, the music played by dxm on the AICA.

The scroller dates it: *"-Lesbian Biker Mice +8- was trained by -Wayne Kerr-
on 22nd Jan 2001"* (the game is a joke, the eight options all say NOPE: the
menu was never finished).

## Credits

| What | Who |
|---|---|
| Code | Wayne Kerr & Bobby Shaftoe (Echelon; "BS" in the scroller) |
| Fonts | Shadowforce & Lowlife |
| Music | "Happier Sundays" by Radix |
| HTML5 preservation | M9 / Flashtro |
| XM player | dxm 0.9 by Lars Olsson (2001), fixed for this rebuild |
| Dreamcast rebuild | DreamAgain, 2026 |

## Controls

* Up / down (pad or analog stick): move the cursor (the copper bar) over the
  eight options.
* A or left / right: toggle the option between NOPE and YEAH.
* START: quit, back to dcload if it started the program, else to the Dreamcast
  BIOS menu. START only counts once it has been seen released.

The cursor and the toggles are **not in the original**: the HTML5 version is a
static picture with NOPE everywhere, and the menu was never finished. They were
added for the Dreamcast.

The menu text was a single picture too. It is now drawn letter by letter, like
the scroller, with a 16x16 font cut from that picture (the result is the same
to the pixel). The picture only has `A B C D E F H I K L M N O P R S T U Y`, `1`
to `8` and `+`. The other capitals, `0`, `9` and the punctuation are **not by the
original artists**: they were drawn in the same style for this rebuild, in
`assets/menu_font.png`, and the menu does not use them (see "Fonts and tables"
below).

## Building

In a KallistiOS shell (DreamSDK), from this folder:

```sh
./build.sh          # wktrainer.elf and wktrainer.bin (plain binary for 0x8c010000)
./build.sh cdi      # wktrainer.cdi, selfboot disc image
./build.sh clean
```

`build.sh` runs `make -f Makefile.dc`. The music driver is ARM code: it is built
with the ARM toolchain of KallistiOS (`arm-eabi-gcc`, `-mcpu=arm7di`).

Everything else the build needs is committed: `data/*.tex` and `src/tables.c`
come from `tools/make_assets.py`, `assets/happy.dxm` from dxm's converter (see
below), so neither Python nor the converter is needed to build.

## Fonts and tables

The two fonts are the pictures to edit. After a change, rebuild the textures
(needs Python and Pillow):

```sh
python -I tools/make_assets.py
```

* `assets/menu_font.png`: menu font, 256x64, 16x16 glyphs, 16 per row, ASCII 32
  to 95. The glyphs `+ 1 2 3 4 5 6 7 8 A B C D E F H I K L M N O P R S T U Y`
  were cut from the menu picture of the HTML5 version and are the original
  artwork. These were added in 2026:
  `G J Q V W X Z 0 9 ! " # $ % & ' ( ) * , - . / : ; < = > ? @ [ \ ] ^ _`.
* `assets/font_32x26.png`: scroller font, 256x213, 8 glyphs per row, as in the
  HTML5 version.

Both fonts share one palette, stored in `src/tables.c`: use only colours they
already have, or the script stops and asks for `--js`.

`src/tables.c` also has the sine tables, the copper colours and the scroll text
of the HTML5 version. They do not need to be generated again. To do it anyway,
get `scrollerold.js` from https://flashtro.com/echelon-trainer-menu/ (it is not
in this repository) and run:

```sh
python -I tools/make_assets.py --js path/to/scrollerold.js
```

## Disc

`cd_root/` holds the files of the selfboot disc. Only `IP.BIN` is versioned: a
bootstrap with the Echelon license screen logo, which loads an **unscrambled**
`00WKTRN.BIN`. `./build.sh cdi` copies `wktrainer.bin` there under that name
(do not scramble it), writes its size into `IP.BIN` and runs DreamSDK's
`makedisc` on the folder.

The bootstrap reads the size of the boot file from a 32-bit little-endian word
at offset `0x639c`; it must match exactly. As the build patches it, `IP.BIN`
shows up as modified in git when the size of the program has changed.

## Layout

| Path | What |
|---|---|
| `src/trainer.c` | The effect, a transcription of `draw()` of the HTML5 version, hardware independent |
| `src/gfx_pvr.c` | PVR backend (translucent list in submission order, 8bpp paletted textures) |
| `src/music.c` | Loads dxm and the module into sound RAM, starts and stops it |
| `src/main.c` | KOS init, main loop, START |
| `src/blobs.s` | Textures, dxm driver and module linked in with `.incbin` |
| `src/tables.c` | Generated: palette, sine tables, copper colours, scroll text |
| `dxm/` | dxm 0.9 ARM driver (fixed, see below) and its XM converter `loader.c` |
| `data/` | Generated: twiddled 8bpp textures |
| `assets/` | `menu_font.png`, `font_32x26.png` (see above), `HAPPYR2.xm` (from the HTML5 version), `happy.dxm` (converted) |
| `cd_root/` | Selfboot disc: `IP.BIN` (see above) |
| `tools/make_assets.py` | PNG -> `data/*.tex`; with `--js`, also `src/tables.c` and `src/tables.h` |
| `tools/host_render.c` | The effect on a PC, writes frames as PPM (`make -f Makefile.dc host`) |
| `tools/dxm_sim.py` | Runs the dxm driver in an ARM emulator and mixes the voices into a WAV |

## How it was checked

* **Picture**: the HTML5 page was run in headless Chrome, frames 1, 100 and 300
  captured, and compared with `tools/host_render.c` on the same frames. The
  geometry (tunnel, coppers, text, scroller, the black band that uncovers the
  bottom copper at the start) matches pixel for pixel; only the tunnel lines
  differ, since the canvas antialiases them (1.5 px wide at 94 % here, the
  closest non-antialiased look).
* **Music**: the dxm driver was run in an ARM emulator (`tools/dxm_sim.py`) and
  compared with libopenmpt's rendering of `HAPPYR2.xm`: same notes, same pitch,
  same volume shapes.
* **Console**: `wktrainer.elf` was run on a real Dreamcast (December 2026), and
  the disc image on a GDEMU: it boots, and START leaves the program (the GDEMU
  then starts the disc again).

## Converting a module for dxm

dxm plays its own format, made from the XM by `dxm/loader.c` built for the PC.
The converter stores 32-bit sound RAM pointers in `int`s, so build it 32-bit:

```sh
gcc -m32 -O2 -DHOST -w -o dxm_loader dxm/loader.c
./dxm_loader assets/HAPPYR2.xm assets/happy.dxm
```

## dxm 0.9 fixes

dxm was released as a work in progress ("some (most?) modules just play
incorrectly"). Fixes, all marked `DreamAgain fix` in the sources:

1. **Link address** (`arm.x`): the driver was linked at 0x8000 but loaded at 0,
   so every table and initialised variable (periods, frequencies, vibrato
   sine) was read from the wrong place.
2. **Timer interrupt** (`aica.c`): timer A was never routed to the ARM's FIQ;
   it only worked if the boot ROM's sound driver had left it set up.
3. **Main loop** (`main.c`): `counter % FIQ_div == 0` played several ticks in a
   row while the counter stayed on a multiple; now exactly one tick every
   `FIQ_div` interrupts.
4. **Pattern break / position jump** (`player.c`): moved to the next pattern in
   the middle of a row and computed the row offset wrongly; notes were then
   read from the wrong bytes (an instrument 155 and a read outside sound RAM
   on this module). Now applied once the row is done.
5. **Amiga frequency table** (`player.c`): modules without the linear table
   flag (this one) played about 11 semitones too high. Now the FT2 formula.
6. **Vibrato** (`player.c`): the delta accumulated from tick to tick and was
   added to the frequency in Hz; now the FT2 value, applied to the period.
7. **Volume** (`aica.c`): linear XM volumes are converted to the AICA's
   logarithmic attenuation (fades no longer end abruptly).
8. **Volume column panning** (`player.c`): `<< 8` on a byte, always 0.
9. **Set finetune, E5x** (`player.c`): `<< 8` on a byte, always 0. Now the FT2
   value (-128 to 112). dxm still does not use it when it computes the pitch, so
   this changes nothing to the sound.

dxm's own SH-4 side (`control.c`) is replaced by `src/music.c`.

## License

- The Dreamcast rebuild (2026) is released into the public domain under the
  [Unlicense](LICENSE).
- dxm (`dxm/`) was written by Lars Olsson in 2001. It is not covered by the
  Unlicense: its 0.9 release states no license, and all rights remain with its
  author.
- "Happier Sundays" (`assets/HAPPYR2.xm` and its conversion
  `assets/happy.dxm`) was composed by Radix. It is not covered by the
  Unlicense; it is included as-is from the HTML5 version, and all rights remain
  with its author.
- The original menu (the HTML5 version, its fonts in `assets/`, and the
  data made from them: `data/`, `src/tables.c`) is not covered by the
  Unlicense either and remains the work of the people credited above.
