# a11y soundfont Quick Start Guide

This quick start covers the essential keyboard shortcuts and the seven-step workflow for building a playable `.sf2` or `.sf3` SoundFont with **a11y soundfont** and NVDA.

For complete instructions, read the [English Step-by-Step Guide](GUIDE_EN.md) or the [Vietnamese Step-by-Step Guide (Hướng dẫn Tiếng Việt)](GUIDE_VI.md).

## Core Keyboard Shortcuts

| Shortcut | Action |
|---|---|
| `F6` / `Shift+F6` | Cycle focus between SoundFont Structure Tree, Editor Detail Pane, and Audition Bar |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Switch between open SoundFont tabs |
| `Ctrl+PageUp` / `Ctrl+PageDown` | Switch between Generators and Modulators tabs |
| `Up` / `Down` / `Left` / `Right` | Navigate tree categories, elements, and zones |
| `Space` (in Tree) | Mark or unmark the focused item for batch actions without losing marks when moving |
| `Shift+Up` / `Shift+Down` (in Tree) | Mark a contiguous range of sibling items |
| `Ctrl+A` (in Tree) | Mark all visible items in the current category or parent group |
| `Escape` (in Tree) | Clear all multi-selection marks |
| `Enter` / `F2` (in Parameter Table) | Edit the selected Generator or Modulator |
| `Delete` | Delete selected item(s) in Tree or reset parameter in Table |
| `F8` | Toggle Live QWERTY Piano Audition (`Z`..`M`, `Q`..`P` keys) |
| `F9` | Play Reference Note on the focused element |
| `F12` | Panic: stop all active notes immediately |
| `Ctrl+,` | Open Preferences & Audio/MIDI Settings |
| `F1` | Open Keyboard Shortcuts & NVDA Guide |

## Seven-Step SoundFont Workflow

1. **Configure Audio and MIDI (`Ctrl+,`)**: Open **File -> Preferences & Audio/MIDI Settings...**, choose your Audio Host API, output device, sample rate, MIDI input, and preferred **Middle C Naming Convention** (`Yamaha C3`, `Scientific C4`, or `FL Studio C5`).
2. **Name Your SoundFont**: Select the root `SoundFont` node in the tree, press `F6`, fill in Title/Author/Copyright, and activate **Apply SoundFont Metadata**.
3. **Import Audio Samples (`Ctrl+I`)**: Choose **Authoring -> Import Audio Samples...** and select `.wav`, `.flac`, or `.ogg` recordings (stereo files automatically split into linked `_L` and `_R` samples).
4. **Analyze and Prepare Each Sample**: Select a sample, press `F6`, and activate **Analyze Pitch & Levels** to read pitch, dBFS peak, LUFS loudness, and loop status in **Non-Visual Acoustic Readout**. Set **Root Key**, run **Trim Silence** and **Normalize (-1 dBFS)** if needed, and for sustained sounds run **Auto-Loop**, check with **Audition Loop Seam**, and nudge **Loop Start -1/+1** or **Loop End -1/+1** before pressing **Apply Changes**.
5. **Create an Instrument and Bind Samples (`Ctrl+Shift+I`)**: Create an Instrument via **Authoring -> New Instrument**. In the tree, mark all samples for that instrument using `Space`, `Shift+Down`, or `Ctrl+A`, then run **Authoring -> Bind Sample to Instrument...** once. If you have multi-pitched samples, select the Instrument and run **Tools -> [Instrument] Auto key distribution**.
6. **Tune Generators and Loop Playback**: Select the Instrument (for Global defaults) or individual Zones in the tree, press `F6` to reach **SF2 Generators Table**, and press `Enter` or `F2` to edit parameters. For looped samples, set **Loop playback** to `1` (Continuous Loop) or `3` (Loop & Continue). Adjust **Vol env release (s)**, **Pan [-50;50]** (`-50` for `_L`, `50` for `_R`), and **Filter cutoff (Hz)**, then audition with `F8`.
7. **Create a Preset and Save (`Ctrl+Shift+P`, `Ctrl+S`)**: Create a Preset via **Authoring -> New Preset**, select one or more Instruments in the tree, and run **Authoring -> Bind Instrument to Preset...**. Optionally run **Tools -> [SoundFont] Remove unused elements** on the root node, then press `Ctrl+S` (or `Ctrl+Shift+S`) to save as `.sf2` or `.sf3`.
