# Chinese font support

This modified build includes Chinese glyphs for filenames and game titles.
Missing characters use the same fallback in the banner list, on the top screen
and in other text labels. The fonts are embedded in the launcher and require no
SD card setup. Menu text remains in English.

The original bundled NotoSansJP files are small subsets without Han characters.
Existing glyphs remain unchanged. Missing CJK glyphs use **PicoPixelCJK**, a bitmap
derivative of **Fusion Pixel (缝合像素字体)**, distributed under the SIL Open Font
License 1.1. The font copyright,
full license, and upstream notices ship in
[`/_pico/licenses/PicoPixelCJK`](../_pico/licenses/PicoPixelCJK).

The two sizes fit the existing text rows. The launcher uses **10px** for small
labels (11,312 mapped characters) and **12px** for regular labels (21,402 mapped
characters). Glyphs use the simplified-Chinese variant of Fusion Pixel's
monospaced fonts. Common simplified and traditional Chinese are included;
coverage differs between sizes, and some rare characters available at 12px are
absent at 10px. Unsupported characters use the original missing-glyph behavior.
Supplementary-plane Han, emoji and vertical-writing repeat marks are not included. The bitmap is used at its
native size without shrinking, smoothing or changing the existing UI layout.

The two assets add 1,375,482 bytes (about 1.31 MiB) to the launcher.
The renderer reads the pixel glyphs as two-bit bitmaps with transparent or solid
coverage. Noto glyphs retain their original four-bit antialiasing. Font selection
and baseline alignment are shared by measurement, normal drawing, marquee
clipping, and ellipsis drawing.

Each character map uses seven lookup ranges, including zero entries for missing
characters. This avoids walking thousands of sparse ranges for scrolling text.

## Reproducible assets

The source is Fusion Pixel release **2026.09.25**, commit
`6c88c8ec0f16f05e06663890a043ecbc81d448ae`. Release ZIP URLs and SHA-256 values for
both the ZIPs and the selected fonts are pinned in
[`tools/fonts/manifest.json`](../tools/fonts/manifest.json). To regenerate font
assets, use Python with Pillow 12.3.0, fonttools 4.60.1 and Brotli 1.1.0.
Place the two pinned `10px-monospaced-ttf.woff2` and
`12px-monospaced-ttf.woff2` release ZIPs in a directory and run these commands from the repository root.

```sh
python tools/fonts/generate_cjk.py --source-dir path/to/font-archives
python tools/fonts/generate_cjk.py --verify
```

`--preview preview.png` renders sample filenames from the actual packed assets.
These commands do not compile the launcher. Verification checks checksums,
format bounds, binary pixel coverage, representative simplified and traditional
titles at both sizes, and a 1.5 MB font asset budget.

## Build and test

Run `make` in a BlocksDS environment with the submodules checked out. The
[installation guide](../README.md#compiling) explains how to copy the launcher
and the supplied `_pico` files to the card. Keep the font notices under
`/_pico/licenses/PicoPixelCJK` with the launcher.

The build workflow verifies the assets, tests the renderer with address and
undefined-behavior sanitizers, and publishes the ARM9 linker map. Check long
filenames, mixed Chinese and Latin text, and scrolling on hardware as well.
