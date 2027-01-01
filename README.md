# Closed Image (`.cimg` / `.cimgb`)

A minimalist, lossless RGB/RGBA image format and viewer written in **C** (with a **CPython extension**), designed to out-compress PNG while keeping a human-editable text representation.

## Formats

* **`.cimg` (Open / Text):** Pure Unicode representation that can be read, inspected, or hand-written directly in Notepad.

```cimg
!!!,!!!+$ņłň/ŉ"ō4Ŏ"!"ō'Ŏ"!ł"Ń"Ņō0Ŏ"!ł!ł"Ń"Ņō.Ŏ"ň"ŉ"ň$ŉ"ō"Ŏłň)ŉŇ
```

* **`.cimgb` (Closed / Binary):** The exact same stream passed through **XOR + zstd(level 9)** into raw bytes.

## Architecture & Pipeline

* **Magic and Header:**
  * `.cimg`: 3-byte `@>F` magic followed by the encoded 9-byte `width` / `height` / channel header
  * `.cimgb`: 3-byte `40 1A 0F` magic followed by a 9-byte raw `width` / `height` / channel header
  * Channel byte: `0x03`/`0x04` for RGB/RGBA; `0x83`/`0x84` when YCoCg-R/RA is used.
* **Compression Pipeline:**
  1. Transparency Collapsing (`CIMG_ALPHA_NAUGHT`)
  2. Compare RGB and YCoCg-R/RA encodings and mark the smaller choice in the channel byte
  3. 2D Paeth Spatial Predictor
  4. Vertical RLE pass
  5. General RLE & Dedicated Black/White RLE
  6. 2-Tier Grayscale Encoding (Single-Pixel + Pattern Grouping)
  7. Adaptive `.cimgb` preconditioning: compare direct ZSTD, XOR + ZSTD, and XOR + null-byte RLE + ZSTD; store the smallest result
* **Smart Viewer:** Automatically scales images smaller than `100×100` up until both axes exceed `100px` while preserving aspect ratio (e.g., `11×10` → `110×100`).

## Benchmarks

### Size:


| Image Type | `.png` Size | `.qoi` Size | `.cimgb` Size | Reduction |
| :--- | :---: | :---: | :---: | :---: |
| **Chess Rook Sprite** | ~4 KB | 953 B | **600 B** | **~85% smaller than png** |
| **Fullscreen Screenshot** | 2.16 MB | 2.58 MB | **1.91 MB** | **~11.6% smaller than png** |

### Speed:

| Workload | `.png` (`SDL_image`) | `.qoi` [^bench] | `.cimgb` [^bench] |
| :--- | :---: | :---: | :---: |
| **8 Chess Sprites (Total)** | 30.88 ms | 0.030 ms (`1,409.4 MB/s`) | **0.516 ms (`82.0 MB/s`)** |
| **Fullscreen Screenshot (`6.21 MB` raw)** | — | 9.84 ms (`631.5 MB/s`) | **71.48 ms (`86.9 MB/s`)** |


## Usage (`cimg.exe`)

### View an Image [^first]
Open any `.cimg` or `.cimgb` file directly (or set `cimg.exe` as your default Windows program for both extensions):
```bash
./cimg.exe <filename.cimg|filename.cimgb>
```

### Convert from PNG [^first]
Convert a PNG into either the Unicode text format or compressed binary format:
```bash
./cimg.exe <filename.png> --cimg
./cimg.exe <filename.png> --cimgb
```

## Python

`cimg` includes a native **CPython C extension** (`_cimg.pyd`) in the `cimg/` folder backed by NumPy for fast encoding and decoding directly into pixel arrays.

### Example usage

```python
import cimg

# Decode a .cimg or .cimgb file into a cimg/cimgb class object
img = cimg.cimgb("examples/input.cimgb")

# Encode a NumPy array into a .cimg or .cimgb file
cimg.from_array(img.pixel_arr, "output.cimgb")
```

### Instalation

### Option 1: Prebuilt Wheel (Recommended — Windows, Python 3.13)
Download the `.whl` from the [Releases](https://github.com/pasztet211/cimg/releases/) page or install directly via `pip`:

```bash
pip install https://github.com/pasztet211/cimg/releases/download/<current latest realese name>/cimg-<current version nr>-cp313-cp313-win_amd64.whl
```

### Option 2: Build from Source (Windows / Linux)
Requires a C23 compiler (`gcc` / MinGW) and `libzstd` development headers (`libzstd-dev` on Ubuntu/Debian):

```bash
pip install git+https://github.com/pasztet211/cimg.git
```

*(Optional extras for Pillow and Pygame helpers:)*
```bash
pip install "cimg[all] @ git+https://github.com/pasztet211/cimg.git"
```

---

# Made by

Created by [pasztet211](https://github.com/pasztet211). Licensed under the [GPL-3.0 License](LICENSE).

[^first]: `.exe` and `./` are not required if you have put the .exe file in a folder included in your **PATH**
[^bench]: `.cimgb` benchmarks include full disk read and object allocation overhead via Python, whereas `.qoi` was benchmarked directly from an in-memory buffer.