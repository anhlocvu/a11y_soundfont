# NVDA Accessibility Verification Checklist — a11y soundfont

Use this checklist with **NVDA** (or **NVDA Speech Viewer**: `NVDA Menu -> Tools -> Speech Viewer`) to manually verify full blind-user parity on Windows 10/11.

## 1. Launch & Main Workspace
- [ ] Launch `build\Release\a11y_soundfont.exe`. NVDA announces window title `"a11y soundfont"` and focuses `"SoundFont Structure Tree"` on the `"Untitled SoundFont"` root node.
- [ ] Tree root announces `"SoundFont: Untitled SoundFont (0 samples, 0 instruments, 0 presets)"`.
- [ ] Press `Alt+F`, arrow across menus (`File`, `Edit`, `Authoring`, `Tools`, `Audition`, `Help`). Every menu item reads mnemonic + accelerator shortcut cleanly.
- [ ] Press `F1` to open `"Keyboard Shortcuts & NVDA Guide"` and confirm NVDA reads the full guide cleanly.

## 2. Pane Cycling (`F6` / `Shift+F6`) & Audition (`F8` / `F9` / `F12`)
- [ ] Press `F6` -> Focus jumps from Tree to Editor Detail Pane and Status Bar updates (`"Focused Editor Detail Pane."`).
- [ ] Press `F6` -> Focus jumps to Audition Bar (`"Live QWERTY Piano (F8) checkbox"`).
- [ ] Press `F6` -> Focus returns to `"SoundFont Structure Tree"`.
- [ ] Press `F8` -> NVDA/status announces `"Live QWERTY piano audition enabled."`; pressing `F8` again disables it cleanly so tree first-letter navigation and text inputs are never intercepted.
- [ ] Press `F9` on a selected Sample/Instrument/Preset -> plays reference note (`"C4"` or root key); pressing `F9` again stops playback immediately and announces `"Playback stopped."`.
- [ ] Press `F12` -> stops all notes and announces `"All notes off."`.

## 3. Sample Import, Stereo Grouping, Auto-Tune Pitch & Toggleable Audition
- [ ] Press `Ctrl+I`, select a stereo `.wav` file (e.g. `snare.wav`) -> NVDA announces `"Imported 2 sample(s)."` and tree focus lands on `"snare (Stereo Group, ...)"`.
- [ ] Press `Right Arrow` on `"snare (Stereo Group, ...)"` -> expands to `"snare_L (Sample, Left, ...)"` and `"snare_R (Sample, Right, ...)"`.
- [ ] Select the parent `"snare (Stereo Group, ...)"` node and press `F6` -> edit Root Key, Loop points, or click `"Auto-Loop"`, `"Auto-Tune Pitch"`, `"Trim Silence"`, `"Normalize (-1 dBFS)"`, or `"Apply Changes"` -> verify both L and R channels update simultaneously in 1 Undo step (`Ctrl+Z`).
- [ ] Press `F6` -> Tab through `Sample Name`, `Sample Rate (Hz)`, `Root Key`, `Pitch Correction (cents)`, `Channel Type`, `Loop Start (frames)`, `Loop End (frames)`. Verify NVDA speaks label + value for every single field.
- [ ] Activate `"Analyze Pitch & Levels"` -> arrow through `"Non-Visual Acoustic Analysis Readout"` read-only multiline box and verify Peak dBFS, RMS dBFS, Steady LUFS, Detected Pitch (ASCII note e.g. `A4` / `C#4`), Attack ms, Loop Correlation, and Seam Click dB are read cleanly.
- [ ] Activate `"Auto-Tune Pitch"` -> verify Root Key and Pitch Correction (cents) update automatically and live status announces detected pitch and cents.
- [ ] Activate `"Audition Sample"` or `"Audition Loop Seam"` on a looped sample -> button updates to `"Stop Sample Audition"` / `"Stop Loop Seam Audition"`, and pressing it again stops playback immediately without requiring `F12` or QWERTY piano.
- [ ] Activate `"Loop Start -1 / +1"` buttons -> confirm audible loop check and numeric speech feedback.

## 4. Instrument/Preset Creation, Mapping & Generator Table (`wxListCtrl`)
- [ ] Press `Ctrl+Shift+I` -> create an Instrument, verify tree announcement.
- [ ] Select a Sample or Stereo Sample Group in the tree -> `Authoring -> Bind Sample to Instrument...` -> select Instrument -> verify mono Zone appears (`"... (Zone, Keys C-1-G9, Vel 0-127)"`) or stereo pair appears as a collapsible Stereo Zone Group (`"snare (Stereo Zone, Keys C-1-G9, Vel 0-127)"`, expandable via `Right Arrow` to `snare_L` and `snare_R`).
- [ ] Select a Stereo Zone Group node -> press `F6` -> edit `Key range` (`C2-C4`) or `Velocity range` (`64-127`) once -> confirm both L and R zones update in 1 Undo step (`Ctrl+Z`), `Pan` stays `Mixed (L: -50.000, R: 50.000)`, and tree labels refresh immediately.
- [ ] Mark multiple Samples or Stereo Zone Groups in the tree using `Space` (moving with `Down Arrow` keeps prior marks), `Shift+Down`, or `Ctrl+A`, verify `, [Selected]` suffix and count announcements, press `Escape` to clear, then re-mark and run `Authoring -> Bind Sample to Instrument...` or `Ctrl+D` / `Del`.
- [ ] Press `F6`, Tab into `"SF2 Generators Table"`. Press `Down Arrow` through rows; NVDA reads Parameter name, Global Value, Zone Value, Notes.
- [ ] Press `Enter` or `F2` on `Key range` -> `"Edit Generator: Key range"` dialog opens, enter `C2-C5` -> press `Enter`. Verify NVDA announces new value and focus returns to the exact `Key range` row.
- [ ] Switch to `"Modulators"` tab (`Ctrl+PageDown`), add/edit/delete a modulator, verify neighbor row retains focus on deletion; press `Ctrl+Tab` to switch open SoundFont tabs cleanly.

## 5. Undo/Redo, Batch Tools, Export & High Contrast
- [ ] Press `Ctrl+Z` / `Ctrl+Y` -> tree & values update and Status Bar announces Undo/Redo.
- [ ] Run any compatible tool under `Tools` menu (e.g. `Auto-distribution`, `Clean unused elements`, `Preset list`) -> verify accessible labeled parameters and completion announcement.
- [ ] Save/Export via `Ctrl+Shift+S` to `.sf2`, `.sf3`, `.sfz`, `.dls`, `.csv`.
- [ ] Switch Windows High Contrast theme (`Left Alt + Left Shift + Print Screen`) -> verify all controls remain crisp and legible via `wxSystemSettings::GetColour()`.
