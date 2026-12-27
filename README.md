# Closed Image (`.cimg` / `.cimgb`)

A minimalist, lossless RGB image format and viewer written in **C** (with a **CPython extension**), designed to out-compress PNG while keeping a human-editable text representation.

## Formats

* **`.cimg` (Open / Text):** Pure Unicode representation that can be read, inspected, or hand-written directly in Notepad.

```cimg
!!!,!!!+$ņł!Ń/Ņ"ł!Ń3Ņ"!"ł!Ń&Ņ"!ł"Ń"Ņł!Ń/Ņ"!ł!ł"Ń"Ņł!Ń-Ņ"!Ń"Ņ"!Ń$Ņ"ł!ł!Ń)ŅŇ
```

* **`.cimgb` (Closed / Binary):** The exact same stream passed through **XOR + zstd(level 9)** into raw bytes.

## Architecture & Pipeline

* **8-Byte Header:** Contains strictly `width` (`uint32`) and `height` (`uint32`)
* **Compression Pipeline:**
  1. 2D Paeth Spatial Predictor
  2. Transparency Collapsing (`CIMG_ALPHA_NAUGHT`)
  3. General RLE & Dedicated Black/White RLE
  4. 2-Tier Grayscale Encoding (Single-Pixel + Pattern Grouping)
  5. Sequential XOR Pass & `zstd` Level 9 (`.cimgb`)
* **Smart Viewer:** Automatically scales images smaller than `100×100` up until both axes exceed `100px` while preserving aspect ratio (e.g., `11×10` → `110×100`).

## Benchmarks

### Size:

| Image Type | `.png` Size | `.qoi` Size | `.cimgb` Size | Reduction |
| :--- | :---: | :---: | :---: | :---: |
| **Chess Rook Sprite** | ~4 KB | 953 B | **745 B** | **~81.4% smaller than png** |
| **Fullscreen Screenshot** | 2.06 MB | 2.46 MB | **1.97 MB** | **~4.4% smaller than png** |

### Speed:

| Workload | `.png` (`SDL_image`) | `.qoi` | `.cimgb` |
| :--- | :---: | :---: | :---: |
| **8 Chess Sprites (Total)** | 30.88 ms | 0.352 ms | **0.776 ms** |
| **Fullscreen Screenshot (`5.92 MB` raw)** | — | 10.47 ms (`566 MB/s`) | **72.08 ms (`82 MB/s`)** |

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

`cimg` includes a native **CPython C extension** (`_cimg.pyd`) backed by NumPy for fast encoding and decoding directly into pixel arrays.

```python
import cimg

# Decode a .cimg or .cimgb file into a NumPy array (H, W, C)
pixels = cimg.cimgb("examples/input.cimgb")

# Encode a cimg|cimgb class object back into a .cimg or .cimgb file
cimg.save(pixels, "output.cimgb")
```

*(Note: Swap `cimg.load` / `cimg.save` above with your exact function names from `cimg/__init__.py`.)*

---

# Made by

Created by **[pasztet211](https://github.com)**. Licensed under the [GPL-3.0 License](LICENSE).

[^first]: `.exe` and `./` are not required if you have put the .exe file in a folder included in your **PATH**