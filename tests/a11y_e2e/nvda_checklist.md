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
- [ ] Press `F9` on a selected Sample/Instrument/Preset -> plays reference note (`"C4"` or root key).
- [ ] Press `F12` -> stops all notes and announces `"All notes off."`.

## 3. Sample Import, Non-Visual Acoustic Readout & Loop Seam Audition
- [ ] Press `Ctrl+I`, select a `.wav` file -> NVDA announces `"Imported 1 sample(s)."` (or 2 for stereo L/R) and tree focus lands on the newly imported sample.
- [ ] Press `F6` -> Tab through `Sample Name`, `Sample Rate (Hz)`, `Root Key`, `Pitch Correction (cents)`, `Channel Type`, `Loop Start (frames)`, `Loop End (frames)`. Verify NVDA speaks label + value for every single field.
- [ ] Activate `"Analyze Pitch & Levels"` -> arrow through `"Non-Visual Acoustic Analysis Readout"` read-only multiline box and verify Peak dBFS, RMS dBFS, Steady LUFS, Detected Pitch (ASCII note e.g. `A4` / `C#4`), Attack ms, Loop Correlation, and Seam Click dB are read cleanly.
- [ ] Activate `"Audition Loop Seam"` and `"Loop Start -1 / +1"` buttons -> confirm audible loop check and numeric speech feedback.

## 4. Instrument/Preset Creation, Mapping & Generator Table (`wxListCtrl`)
- [ ] Press `Ctrl+Shift+I` -> create an Instrument, verify tree announcement.
- [ ] Select a Sample in the tree -> `Authoring -> Bind Sample to Instrument...` -> select Instrument -> verify Zone appears (`"... (Zone, Keys C-1-G9, Vel 0-127)"`).
- [ ] Press `F6`, Tab into `"SF2 Generators Table"`. Press `Down Arrow` through rows; NVDA reads Parameter name, Global Value, Zone Value, Notes.
- [ ] Press `Enter` or `F2` on `Key range` -> `"Edit Generator: Key range"` dialog opens, enter `C2-C5` -> press `Enter`. Verify NVDA announces new value and focus returns to the exact `Key range` row.
- [ ] Switch to `"Modulators"` tab (`Ctrl+PageDown`), add/edit/delete a modulator, verify neighbor row retains focus on deletion; press `Ctrl+Tab` to switch open SoundFont tabs cleanly.

## 5. Undo/Redo, Batch Tools, Export & High Contrast
- [ ] Press `Ctrl+Z` / `Ctrl+Y` -> tree & values update and Status Bar announces Undo/Redo.
- [ ] Run any compatible tool under `Tools` menu (e.g. `Auto-distribution`, `Clean unused elements`, `Preset list`) -> verify accessible labeled parameters and completion announcement.
- [ ] Save/Export via `Ctrl+Shift+S` to `.sf2`, `.sf3`, `.sfz`, `.dls`, `.csv`.
- [ ] Switch Windows High Contrast theme (`Left Alt + Left Shift + Print Screen`) -> verify all controls remain crisp and legible via `wxSystemSettings::GetColour()`.
