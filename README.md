# Far2l Translation Editor (C++17 & wxWidgets)

A native Linux desktop localization editor designed for Far2l's fixed-sequence language files (`lang.inc`, `Far*.lng`).

## Features
- **RegEdit-style Dual-Pane**: Left pane with expandable prefix tree (`wxTreeCtrl`) and fast key list (`wxListCtrl`); right pane with sequential language translation editors.
- **Fixed-Sequence Engine**: Parses and preserves exact line alignment, comments (`#...`), directives (`include_dir`), and 9-language blocks without altering file format or adding orphan keys.
- **`upd:` Tag Management**: Rapidly filter, mark, and clear `upd:` tags for incomplete translations.
- **Hotkey Accelerator Verification**: Detects missing or conflicting `&X` accelerator keys across dialog elements.
- **Integrity Validation**: Verifies that every block has exactly sequential translations matching the header's `#id:N` definitions.

## Prerequisites

### Ubuntu / Debian / Linux Mint:
```bash
sudo apt update
sudo apt install build-essential cmake libwxgtk3.2-dev
# or on older releases: libwxgtk3.0-gtk3-dev
```

### Arch Linux / Manjaro:
```bash
sudo pacman -S base-devel cmake wxwidgets-gtk3
```

### Fedora / RHEL:
```bash
sudo dnf install gcc-c++ cmake wxGTK3-devel
```

### macOS (Homebrew):
```bash
brew install cmake wxwidgets
```

## Building

```bash
mkdir build
cd build
cmake ..
cmake --build . -j$(nproc)
```

## Running

```bash
# Launch empty
./far2l_lng_editor

# Or launch directly with Far2l's lang.inc file:
./far2l_lng_editor /path/to/far2l/far2l/lang.inc
```

## Integration with Far2l Repository

To integrate directly into Far2l's source tree (e.g. as `far2l/far2l/tools/lng_editor` or a developer utility), simply copy this directory into the Far2l repository and add `add_subdirectory(tools/lng_editor)` to Far2l's top-level `CMakeLists.txt`.
