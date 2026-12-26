# Far2l Translation Editor (C++17 & wxWidgets)

A native Linux desktop localization editor designed for Far2l's fixed-sequence language files (`lang.inc`, `Far*.lng`).

## Features
- **RegEdit-style Dual-Pane**: Left pane with expandable prefix tree (`wxTreeCtrl`) and fast key list (`wxListCtrl`); right pane with sequential language translation editors.
- **Fixed-Sequence Engine**: Parses and preserves exact line alignment, comments (`#...`), directives (`include_dir`), and 9-language blocks without altering file format or adding orphan keys.
- **`upd:` Tag Management**: Rapidly filter, mark, and clear `upd:` tags for incomplete translations.
- **Hotkey Accelerator Verification**: Detects missing or conflicting `&X` accelerator keys across dialog elements.
- **Integrity Validation**: Verifies that every block has exactly sequential translations matching the header's `#id:N` definitions.
- **Google Translate Option**: Per-row `Google` button launches `translate.google.com` with cleaned English source text (stripping `&` hotkey markers).
- **AI Translation API (OpenAI-Compatible & Gemini REST)**: Optional HTTPS client via `libcurl` with a built-in **AI Settings** dialog (provider protocol, base URL, API key, live model fetching, timeout, and batch size). Translate the selected key (single language or all missing languages, sending both the key name and English source), batch-translate sets of keys at once with a responsive progress dialog, or auto-translate newly pasted keys in **Bulk Add Keys**.
- **Local Spell Checking (Enchant)**: Optional live spell checking via `libenchant-2` (supports Hunspell, Aspell, Nuspell backends). Automatically activates installed system dictionaries per language row, highlights typos with red wavy/special underline (wxWidgets 3.1.3+) or red underline/tint (wxWidgets 3.0), and provides right-click spelling suggestions.

## Prerequisites

### Ubuntu / Debian / Linux Mint:
```bash
sudo apt update
sudo apt install build-essential cmake libwxgtk3.2-dev libcurl4-openssl-dev libenchant-2-dev \
  hunspell-en-us hunspell-ru hunspell-cs hunspell-de-de hunspell-hu \
  hunspell-pl hunspell-es hunspell-uk hunspell-be
# or on older releases: libwxgtk3.0-gtk3-dev
```

### Arch Linux / Manjaro:
```bash
sudo pacman -S base-devel cmake wxwidgets-gtk3 curl enchant hunspell
```

### Fedora / RHEL:
```bash
sudo dnf install gcc-c++ cmake wxGTK3-devel libcurl-devel enchant2-devel hunspell
```

### macOS (Homebrew):
```bash
brew install cmake wxwidgets curl enchant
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
