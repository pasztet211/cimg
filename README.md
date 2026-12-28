# Closed Image (`.cimg` / `.cimgb`)

A minimalist, lossless RGB/RGBA image format and viewer written in **C** (with a **CPython extension**), designed to out-compress PNG while keeping a human-editable text representation.

## Formats

* **`.cimg` (Open / Text):** Pure Unicode representation that can be read, inspected, or hand-written directly in Notepad.

```cimg
!!!,!!!+$ņłň/ŉ"ō4Ŏ"!"ō'Ŏ"!ł"Ń"Ņō0Ŏ"!ł!ł"Ń"Ņō.Ŏ"ň"ŉ"ň$ŉ"ō"Ŏłň)ŉŇ
```

* **`.cimgb` (Closed / Binary):** The exact same stream passed through **XOR + zstd(level 9)** into raw bytes.

## Architecture & Pipeline

* **9-Byte Header:** Contains strictly `width` (`uint32`), `height` (`uint32`), `color channel count` (`uint8`)
* **Compression Pipeline:**
  1. 2D Paeth Spatial Predictor
  2. Transparency Collapsing (`CIMG_ALPHA_NAUGHT`)
  3. Vertical RLE pass
  4. General RLE & Dedicated Black/White RLE
  5. 2-Tier Grayscale Encoding (Single-Pixel + Pattern Grouping)
  6. `zstd` Level 9 (`.cimgb`)
  7. Sequential XOR Pass (`.cimgb`)
* **Smart Viewer:** Automatically scales images smaller than `100×100` up until both axes exceed `100px` while preserving aspect ratio (e.g., `11×10` → `110×100`).

## Benchmarks

### Size:

| Image Type | `.png` Size | `.qoi` Size | `.cimgb` Size | Reduction |
| :--- | :---: | :---: | :---: | :---: |
| **Chess Rook Sprite** | ~4 KB | 953 B | **635 B** | **~84% smaller than png** |
| **Fullscreen Screenshot** | 2.06 MB | 2.46 MB | **1.82 MB** | **~11.6% smaller than png** |

### Speed:

| Workload | `.png` (`SDL_image`) | `.qoi` [^bench] | `.cimgb` [^bench] |
| :--- | :---: | :---: | :---: |
| **8 Chess Sprites (Total)** | 30.88 ms | 0.352 ms (`1,893.0 MB/s`) | **0.776 ms (`94.4 MB/s`)**|
| **Fullscreen Screenshot (`5.92 MB` raw)** | — | 10.47 ms (`566 MB/s`) | **72.08 ms (`86.6 MB/s`)** |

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