# Closed Image (`.cimg` / `.cimgb`)

A minimalist, lossless RGB image format and viewer written in **C** (with a **CPython extension**), designed to out-compress PNG while keeping a human-editable text representation.

## Formats

* **`.cimg` (Open / Text):** Pure Unicode representation that can be read, inspected, or hand-written directly in Notepad.

```cimg
!!!,!!!+ņł!Ń/Ņ"ł!Ń3Ņ"!"ł!Ń&Ņ"!ł"Ń"Ņł!Ń/Ņ"!ł!ł"Ń"Ņł!Ń-Ņ"!Ń"Ņ"!Ń$Ņ"ł!ł!Ń)ŅŇ
```

* **`.cimgb` (Closed / Binary):** The exact same stream passed through **XOR + zlib** into raw bytes for maximum compression.

## Architecture & Pipeline

* **8-Byte Header:** Contains strictly `width` (`uint32`) and `height` (`uint32`)
* **Compression Pipeline:**
  1. Initial RLE
  2. Paeth Predictor
  3. Dedicated Black & White RLE
  4. 2-Types of Grayscale Encoding
  5. XOR Pass & `zlib` DEFLATE (`.cimgb`)
* **Smart Viewer:** Automatically scales images smaller than `100×100` up until both axes exceed `100px` while preserving aspect ratio (e.g., `11×10` → `110×100`).

## Benchmarks (vs. PNG)

| Image Type | Dimensions / Notes | PNG Size | `.cimgb` Size | Reduction |
| :--- | :--- | :---: | :---: | :---: |
| **Chess Rook Sprite** | Flat colors & monochrome shading | ~20 KB | **~347 B** | **~98.2% smaller** |
| **Fullscreen Screenshot** | High-entropy desktop capture | 2.06 MB | **1.97 MB** | **~4.4% smaller** |

## Usage (`cimg.exe`)

### View an Image
Open any `.cimg` or `.cimgb` file directly (or set `cimg.exe` as your default Windows program for both extensions):
```bash
cimg.exe <filename.cimg|filename.cimgb>
```

### Convert from PNG
Convert a PNG into either the Unicode text format or compressed binary format:
```bash
cimg.exe <filename.png> --cimg
cimg.exe <filename.png> --cimgb
```
