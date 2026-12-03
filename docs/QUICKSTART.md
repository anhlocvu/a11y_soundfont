# a11y soundfont Quick Start Guide

This quick start covers the essential keyboard shortcuts, supported file formats, and the seven-step workflow for building a playable `.sf2` or `.sf3` SoundFont with **a11y soundfont** and NVDA.

For complete instructions, read the [English Step-by-Step Guide](GUIDE_EN.md) or the [Vietnamese Step-by-Step Guide](GUIDE_VI.md).

## Supported File Formats

- **Open or Import**: `.sf2`, `.sf3`, `.sfz`, `.dls`, `.sfArk`, GrandOrgue `.organ`, and audio samples (`.wav`, `.flac`, `.ogg`).
- **Save or Export**: `.sf2`, `.sf3`, `.sfz`, `.dls`, and `.csv`.

## Core Keyboard Shortcuts

The following table lists the core keyboard shortcuts and their actions in **a11y soundfont**.

| Shortcut | Action |
|---|---|
| `F6` / `Shift+F6` | Cycle focus between SoundFont Structure Tree, Editor Detail Pane, and Audition Bar |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Switch between open SoundFont tabs |
| `Ctrl+PageUp` / `Ctrl+PageDown` | Switch between Generators and Modulators tabs |
| `Up` / `Down` / `Left` / `Right` | Navigate tree categories, expand or collapse Stereo Groups and Stereo Zones, and browse child items |
| `Enter` (in Tree) | Start or stop auditioning the selected Sample, Instrument, Preset, or Zone |
| `Space` (in Tree) | Mark or unmark the focused item for batch actions without losing marks when moving |
| `Shift+Up` / `Shift+Down` (in Tree) | Mark a contiguous range of sibling items |
| `Ctrl+A` (in Tree) | Mark all visible items in the current category or parent group |
| `Escape` (in Tree) | Clear all multi-selection marks |
| `Enter` / `F2` (in Parameter Table) | Edit the selected Generator or Modulator |
| `Ctrl+D` | Duplicate the selected Sample, Stereo Sample Group, Instrument, Zone, Stereo Zone Group, or Preset |
| `Delete` | Delete selected item(s) in Tree or reset parameter in Table |
| `F8` | Toggle Live QWERTY Piano Audition (`Z`..`M`, `Q`..`P` keys) |
| `F9` | Play or stop the Reference Note on the focused element |
| `F12` | Panic: stop all active notes immediately |
| `Ctrl+N` / `Ctrl+O` / `Ctrl+W` | Create a new SoundFont, open a file, or close the current tab |
| `Ctrl+S` / `Ctrl+Shift+S` | Save SoundFont or Save As / Export |
| `Ctrl+Z` / `Ctrl+Y` | Undo or Redo the last action |
| `Ctrl+I` | Import audio samples (`.wav`, `.flac`, `.ogg`) |
| `Ctrl+Shift+I` / `Ctrl+Shift+P` | Create a new Instrument or a new Preset |
| `Ctrl+,` | Open Preferences & Audio/MIDI Settings |
| `F1` | Open Keyboard Shortcuts & NVDA Guide |

## Seven-Step SoundFont Workflow

1. **Configure Audio and MIDI (`Ctrl+,`)**: Open **File -> Preferences & Audio/MIDI Settings...**, choose your Audio Host API, output device, sample rate, MIDI input, and preferred **Middle C Naming Convention** (`Yamaha C3`, `Scientific C4`, or `FL Studio C5`).
2. **Name Your SoundFont**: Select the root `SoundFont` node in the tree, press `F6`, fill in Title, Author, Copyright, Product, or Comments, and activate **Apply SoundFont Metadata**.
3. **Import Audio Samples (`Ctrl+I`)**: Choose **Authoring -> Import Audio Samples...** and select `.wav`, `.flac`, or `.ogg` recordings. Stereo files automatically split into linked `_L` and `_R` samples grouped under a collapsible **Stereo Group** node in `Samples`.
4. **Analyze, Tune, and Loop Each Sample**: Select a mono sample or a **Stereo Group** node, press `F6`, and activate **Analyze Pitch & Levels** to inspect pitch, peak level in dBFS (decibels relative to full scale), loudness in LUFS (loudness units relative to full scale), and loop seam diagnostics in **Non-Visual Acoustic Readout**. Use **Auto-Tune Pitch** to automatically detect and set **Root Key** and **Pitch Correction (cents)**, and run **Trim Silence** and **Normalize (-1 dBFS)** if needed. For sustained sounds, run **Auto-Loop**, test with **Audition Loop Seam** (press again to stop), and nudge **Loop Start -1/+1** or **Loop End -1/+1** before pressing **Apply Changes**.
5. **Create an Instrument and Bind Samples (`Ctrl+Shift+I`)**: Create an Instrument via **Authoring -> New Instrument**. In the tree, mark samples or Stereo Groups using `Space`, `Shift+Down`, or `Ctrl+A`, then run **Authoring -> Bind Sample to Instrument...** once (stereo pairs automatically receive `-50` / `+50` Pan and appear as a collapsible **Stereo Zone** group inside the Instrument). For multi-pitched instruments, select the Instrument and run **Tools -> [Instrument] Auto key distribution**.
6. **Tune Generators, Modulators, and Loop Playback**: Select the Instrument (for Global defaults), a **Stereo Zone** group (edits both L and R together in one Undo step while preserving differing `Pan`), or an expanded L/R child Zone, then press `F6` to reach **SF2 Generators Table**. Press `Enter` or `F2` to edit parameters, `Delete` to reset, or `Ctrl+PageDown` to manage **Modulators**. For looped samples, set **Loop playback** to `1` (Continuous Loop) or `3` (Loop & Continue), adjust **Vol env release (s)** and **Filter cutoff (Hz)**, and audition with `F8` or `F9`.
7. **Create a Preset and Save (`Ctrl+Shift+P`, `Ctrl+S`)**: Create a Preset via **Authoring -> New Preset**, select one or more Instruments in the tree, and run **Authoring -> Bind Instrument to Preset...**. Optionally run **Tools -> [SoundFont] Remove unused elements** on the root node, then press `Ctrl+S` (or `Ctrl+Shift+S`) to save as `.sf2` or `.sf3`.
