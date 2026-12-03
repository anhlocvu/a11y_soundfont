# Complete Guide: Creating a SoundFont from Scratch in a11y soundfont

This guide walks you through every step of building a complete, playable SoundFont (`.sf2` or `.sf3`) using **a11y soundfont** with keyboard navigation and NVDA.

Related documentation: [Quick Start Guide](QUICKSTART.md) | [Vietnamese Guide](GUIDE_VI.md).

## Supported Formats

- **Open or Import**: `.sf2`, `.sf3`, `.sfz`, `.dls`, `.sfArk`, GrandOrgue `.organ`, and audio recordings (`.wav`, `.flac`, `.ogg`).
- **Save or Export**: `.sf2` (uncompressed), `.sf3` (Ogg Vorbis compressed), `.sfz`, `.dls`, and `.csv`.

## Understanding the Three-Layer SoundFont Structure

Every SF2 SoundFont is organized into three layers shown in the **SoundFont Structure Tree**:

1. **Samples**: Raw mono or mutually linked stereo (`_L` / `_R`) audio recordings with a **Root Key**, sample rate, pitch correction, and optional loop points. Linked stereo pairs automatically appear under a single collapsible **Stereo Group** parent node.
2. **Instruments**: Collections of sample **Zones** that define which keys (`Key range`) and velocities (`Velocity range`) trigger each sample, plus envelopes (ADSR: Attack, Decay, Sustain, and Release), filters, panning, tuning, and loop playback mode. Paired L/R sample zones inside an Instrument automatically appear under a single collapsible **Stereo Zone** parent node.
3. **Presets**: MIDI-selectable programs identified by **Bank** (`0` to `128`) and **Preset** (`0` to `127`) numbers. Presets contain one or more Instrument **Layers**. External MIDI players and Digital Audio Workstations (DAWs) load Presets, not Instruments directly.

## Workspace Layout and Navigation

The main window contains three keyboard-accessible regions:

1. **SoundFont Structure Tree** (left pane): Search filter (`Filter Tree`, `Clear` button) above the hierarchical tree. Item names appear at the start of every label so first-letter navigation works immediately. Press `Enter` on any Sample, Instrument, Preset, or Zone to start or stop auditioning it.
2. **Editor Detail Pane** (right pane): Context-sensitive editor that switches automatically between **SoundFont Information**, **Sample Editor Pane**, and **Instrument and Preset Editor** (`Generators` and `Modulators` tabs).
3. **Audition Bar** (bottom pane): Contains **Live QWERTY Piano (F8)** checkbox, **Octave** spinner (`0` to `8`), and **Velocity** spinner (`1` to `127`). It also provides **Play Reference Note (F9)**, **Panic: Stop All Notes (F12)**, and **Calibration Tone (A4)** (plays a pure A4 reference tone to check tuning and audio output).

Press `F6` (forward) or `Shift+F6` (backward) at any time to cycle focus across these three regions. Press `Ctrl+Tab` or `Ctrl+Shift+Tab` to switch between open SoundFont tabs, and `Ctrl+Z` / `Ctrl+Y` to Undo or Redo. In High Contrast mode, colors automatically follow your Windows system theme.

## Step 1: Configure Audio, MIDI, and Naming Preferences

1. Press `Ctrl+,` or open **File -> Preferences & Audio/MIDI Settings...**.
2. On the **Audio & MIDI** tab:
   - Choose **Audio Host API** (for example, WASAPI on Windows).
   - Choose your **Audio Output Device**, **Sample Rate (Hz)** (default `48000`), and **Buffer Size (frames)** (`512` is balanced; `128` or `256` reduces latency).
   - Select your **MIDI Input Device** if you want to play using an external MIDI controller.
3. Press `Ctrl+Tab` to switch to the **Synth & Accessibility** tab:
   - Adjust **Master Gain (dB)**, **Reference Pitch A4 (Hz)** (`440.0`), **Reverb Level (%)**, and **Chorus Level (%)**.
   - Set **Middle C Naming Convention** (`Yamaha (C3 = MIDI 60)`, `Scientific (C4 = MIDI 60)`, or `FL Studio (C5 = MIDI 60)`).
   - Set **Default QWERTY Octave** and optionally enable **Preload all samples into RAM when opening SoundFonts**.
4. Activate **OK** to save and apply settings.

## Step 2: Create a New SoundFont and Set Metadata

1. On startup an empty `Untitled SoundFont` tab is open. Press `Ctrl+N` (**File -> New SoundFont**) anytime to open another tab, or `Ctrl+O` (**File -> Open SoundFont...**) to open an existing file.
2. In the tree, select the top root node (`SoundFont: Untitled SoundFont (...)`).
3. Press `F6` to focus **SoundFont Information**.
4. Fill in **SoundFont Title**, **Author / Engineer**, **Copyright**, **Product**, and **Comments**.
5. Activate **Apply SoundFont Metadata**.

## Step 3: Import Audio Samples and Stereo Sample Groups

1. Press `Ctrl+I` or open **Authoring -> Import Audio Samples...**.
2. Select one or more `.wav`, `.flac`, or `.ogg` files and confirm.
3. Behavior on import:
   - Mono files create one Sample entry (truncated safely to the 20-character SF2 limit).
   - Stereo files automatically split into paired `<name>_L` (Left) and `<name>_R` (Right) samples with SF2 sample links configured, and focus lands on a single collapsible `<name> (Stereo Group, ...)` parent node under `Samples`.
   - Pressing `Right Arrow` on a **Stereo Group** expands it to show the individual `Left` and `Right` child samples when you need per-channel inspection.
   - Selecting or marking the parent **Stereo Group** node lets you edit metadata, nudge loops, run **Auto-Loop**, **Auto-Tune Pitch**, **Trim Silence**, **Normalize**, duplicate (`Ctrl+D`), bind to an Instrument, or delete (`Delete`) both L and R channels together in one undoable step.

## Step 4: Inspect, Tune, and Loop Samples Without Visual Waveforms

Expand `Samples` in the tree, highlight a mono Sample or a **Stereo Group** parent node, and press `F6` to open the **Sample Editor Pane**.

### 4.1 Non-Visual Acoustic Analysis

1. Activate **Analyze Pitch & Levels**.
2. Move to the read-only **Non-Visual Acoustic Readout** field to inspect:
   - **Duration**, **Sample Rate**, and **Frames** (and paired L+R mode notice when editing a Stereo Group)
   - **Peak Level (dBFS)** (decibels relative to full scale), **RMS Level (dBFS)** (root mean square average level), and **Steady Loudness (LUFS)** (loudness units relative to full scale)
   - **Detected Pitch**: closest note name, frequency in Hz, cent offset, and confidence percentage
   - **Attack Time (ms)**, **Spectral Centroid (Hz)**, and **HNR (Harmonic-to-Noise Ratio, dB)**
   - **Loop Status**: loop bounds, correlation, and **Seam Click (dB)**

### 4.2 Auto-Tune Pitch, Root Key, Cleaning, and Volume

1. Activate **Auto-Tune Pitch** (`Auto-Tune Root Key and Pitch`) to automatically detect the fundamental pitch and update **Root Key** and **Pitch Correction (cents)** together (synchronizing both channels on a Stereo Group).
2. You can also type or adjust **Root Key (e.g. C4 or 60)**, **Pitch Correction (cents)**, **Sample Name**, or **Sample Rate (Hz)** manually and activate **Apply Changes**.
3. Use quick sample buttons as needed:
   - **Trim Silence**: strips leading silence and trailing audio past the end or loop.
   - **Normalize (-1 dBFS)**: raises peak level cleanly.
   - For custom gain adjustments, filtering, transposition, or balancing linked stereo channels, use the `[Sample]` entries under the **Tools** menu.

### 4.3 Creating Seamless Loops and Toggleable Audition

- For percussive or one-shot sounds (drums, plucked hits), leave **Loop Start (frames)** and **Loop End (frames)** at `0` (Unlooped).
- For sustained sounds (piano, strings, organ, brass, synth pads):
  1. Activate **Auto-Loop** to automatically locate seamless loop points.
  2. Activate **Audition Sample** or **Audition Loop Seam** to hear playback in mono or stereo. While playing, the button changes to **Stop Sample Audition** or **Stop Loop Seam Audition**; press it again (or press `F9` or `F12`) to stop playback immediately.
  3. If you hear a click or bump, run **Analyze Pitch & Levels** to inspect **Correlation** and **Seam Click**, then refine using **Loop Start -1**, **Loop Start +1**, **Loop End -1**, and **Loop End +1** until the seam sounds smooth.
  4. For difficult material, run **Tools -> [Sample] Loop crossfade** to blend the waveform before the loop end.

## Step 5: Multi-Select, Build Instruments, and Stereo Zone Groups

### 5.1 Multi-Selecting Items in the Tree

The **SoundFont Structure Tree** lets you mark multiple elements for batch **Bind**, **Tools**, and **Delete** operations while keeping normal arrow browsing intact:

| Key in Tree | Effect |
|---|---|
| `Space` | Mark or unmark the focused item (appends `, [Selected]` and announces count); moving with `Up`/`Down` preserves marks |
| `Shift+Up` / `Shift+Down` | Mark a contiguous range of sibling items in the same group |
| `Ctrl+A` | Mark all currently visible items in the active category or parent group |
| `Escape` | Clear all multi-selection marks |

Tip: You can type text into **Filter Tree** first (for example `Piano`), press `Tab` twice past **Clear** to return focus to **SoundFont Structure Tree**, and then press `Ctrl+A` to mark only the matching items. When deleting items (`Delete`), focus automatically moves to a surviving neighbor item.

### 5.2 Creating Instruments and Binding Stereo or Mono Samples

1. Press `Ctrl+Shift+I` (**Authoring -> New Instrument**), enter a name (up to 20 characters for SF2), and confirm.
2. Focus the tree (`F6` if needed), navigate to `Samples`, and mark the Samples or **Stereo Group** nodes that belong to this Instrument using `Space`, `Shift+Down`, or `Ctrl+A`.
3. Open **Authoring -> Bind Sample to Instrument...**, choose your Instrument in the dialog, and confirm. All marked Samples are bound as Zones in a single undoable step:
   - Mono samples create standard flat Zone items.
   - Linked stereo pairs automatically receive `-50%` (Left) and `+50%` (Right) panning and appear inside the Instrument as a single collapsible `<name> (Stereo Zone, Keys ..., Vel ...)` parent node, with focus placed directly on the new Stereo Zone node.
   - Press `Right Arrow` on a **Stereo Zone** node anytime to inspect or edit its `Left` and `Right` child zones individually.
   - Press `Ctrl+D` (`Edit -> Duplicate Selected`) on a **Stereo Zone** (or single Zone, Sample, Stereo Sample Group, Instrument, or Preset) to duplicate it in one undoable step.
4. To automatically split multiple pitched samples across the keyboard:
   - Select the **Instrument** node in the tree (press `Escape` first if multiple items are still marked).
   - Run **Tools -> [Instrument] Auto key distribution**. Each Zone receives a continuous `Key range` based on its `Root key`.

## Step 6: Shape Generators, Paired Stereo Zones, and Modulators

Select an **Instrument** (edits **Global Zone** defaults for all Zones), a **Stereo Zone** parent node (edits both L and R zones together), or an expanded single **Zone** in the tree, then press `F6` to reach the **Instrument and Preset Editor**:

- To rename the Instrument, edit **Element Name** and activate **Update Header**.
- Move to **SF2 Generators Table**. Navigate rows with `Up`/`Down`, press `Enter` or `F2` to edit a value, and press `Delete` to reset a parameter to `(unset)`. After closing the editor dialog, focus returns to the exact same row.

### Paired Editing Behavior on Stereo Zone Groups

- Any generator whose L and R values match displays normally (for example `Key range` or `Velocity range`), and editing or resetting it updates **both L and R zones in one Undo step (`Ctrl+Z`)** and updates the tree labels immediately.
- Any generator where L and R differ (such as `Pan`: `Mixed (L: -50.000, R: 50.000)`) is clearly labeled `Mixed`. Editing `Key range`, `Velocity range`, envelopes, or filters never disturbs your `-50` / `+50` stereo panning. If you open a `Mixed` row and press `OK` without typing a value, the `Mixed` values are kept unchanged so you cannot accidentally erase stereo panning (use `Delete` in the table if you explicitly want to reset both zones).

### Essential Parameters to Review

The following table lists essential SoundFont parameters and their typical values.

| Parameter | Purpose and Typical Values |
|---|---|
| `Loop playback` | Must be `1` (Continuous Loop) or `3` (Loop & Continue) on looped samples; default `0` plays once without looping |
| `Key range` | Playable note span, entered as `C2-C5` or `36-72` |
| `Velocity range` | MIDI velocity span (`0-127`), used for soft/loud velocity layers |
| `Pan [-50;50]` | Stereo position at Instrument level (`-50` Left, `50` Right) |
| `Vol env attack (s)` | Fade-in time (`0.001` for crisp attacks, `0.2` to `1.5` for slow strings/pads) |
| `Vol env decay (s)` / `Vol env sustain (dB)` | Decay time and sustain attenuation below peak |
| `Vol env release (s)` | Fade-out time after releasing a key (`0.3` to `1.5` prevents abrupt cutoffs) |
| `Filter cutoff (Hz)` / `Filter resonance (dB)` | Low-pass filter brightness and emphasis |
| `Exclusive class` | Assign the same positive integer (such as `1`) to mutually exclusive drum hits (for example open and closed hi-hat) |
| `Attenuation (dB)` | Reduces level of a loud Zone or Instrument |

### Modulators and Live Audition

- Press `Ctrl+PageDown` to switch to the **Modulators** tab, where you can **Add Modulator**, **Edit Modulator** (`Enter`/`F2`), or **Remove Modulator** (`Delete`). When editing a **Stereo Zone** group, modulators display `[L+R]`, `[L only]`, `[R only]`, or `[L+R Mixed]` status and synchronize changes across both channels in one undo step.
- Press `F8` to toggle **Live QWERTY Piano** (white keys on `Z..M` and `Q..P`, black keys on `S,D,G,H,J` and `2,3,5,6,7,9,0`), or press `F9` (or `Enter` in the tree) to start or stop a single Reference Note. Press `F12` anytime to stop stuck notes, or toggle **Calibration Tone (A4)** in the Audition Bar to check A4 reference tuning.

## Step 7: Create Presets and Export Your SoundFont

1. Press `Ctrl+Shift+P` (**Authoring -> New Preset**) and enter a Preset name. The next free `Bank:Preset` number is assigned automatically.
2. In the tree, mark one or more Instruments (`Space`, `Shift+Down`, or `Ctrl+A`) and run **Authoring -> Bind Instrument to Preset...**.
3. To change Bank or Program numbers (for example Bank `128` for General MIDI drum kits), select the **Preset** in the tree, press `F6`, edit **Bank** (`0` to `128`) and **Preset** (`0` to `127`), and activate **Update Header**.
4. Select the root `SoundFont` node and optionally run maintenance tools from **Tools** (such as **Remove unused elements** or **List presets**).
5. Press `Ctrl+S` (**File -> Save SoundFont**) or `Ctrl+Shift+S` (**File -> Save As / Export...**) to save as `.sf2` or `.sf3`, or export to `.sfz`, `.dls`, or `.csv`.

## Complete Tools Menu Reference

All 19 built-in tools live under the **Tools** menu and apply to your current tree selection (including multi-selected items and Stereo Groups/Zones):

### Sample Tools (`[Sample]`)

The following table describes each sample-level tool and its purpose.

| Tool | Purpose |
|---|---|
| `Auto loop` | Automatically finds seamless loop start and end points |
| `Auto-tune pitch` | Detects fundamental pitch and updates Root Key and Pitch Correction (cents) |
| `Trim silence` | Trims leading silence and trailing audio past the end or loop |
| `Change volume` | Adjusts gain in dB, multiplies by a factor, or normalizes peak level |
| `Loop crossfade` | Applies a crossfade before the loop end to smooth the loop seam |
| `Transpose sample` | Resamples audio by a semitone offset and updates pitch metadata and loop points |
| `Balance stereo channels` | Matches RMS loudness between linked Left and Right samples |
| `Frequency filter` | Applies a high-pass or low-pass frequency filter |
| `Convert stereo to mono` | Downmixes or extracts one channel from linked stereo samples and updates Instruments |
| `Link stereo samples` | Pairs selected L/R samples into mutually linked stereo pairs by name |
| `Unlink stereo samples` | Separates linked stereo samples into independent mono samples |

### Instrument and Preset Tools (`[Instrument]`)

The following table lists the instrument and preset tools, their compatible tree selections, and their purposes.

| Tool | Compatible Selection | Purpose |
|---|---|---|
| `Auto key distribution` | Instrument / Zone | Distributes `Key range` across zones by Root Key |
| `Celeste tuning` | Instrument / Zone | Detunes zones in beats per second for celeste or chorus width |
| `Change attenuation` | Instrument / Preset | Shifts initial attenuation in dB across selected Instruments or Presets |
| `Transpose instrument` | Instrument / Zone | Transposes root keys, fine/coarse tuning, and optionally key ranges |
| `Duplicate divisions per key` | Instrument / Preset | Splits multi-key zones or layers into single-key divisions |

### SoundFont Maintenance Tools (`[SoundFont]`)

The following table lists the SoundFont maintenance tools, their compatible selections, and their purposes.

| Tool | Compatible Selection | Purpose |
|---|---|---|
| `Remove unused elements` | SoundFont root | Deletes unreferenced Instruments and Samples |
| `Remove modulators` | SoundFont, Instrument, or Preset | Removes custom modulators from the selected scope |
| `List presets` | SoundFont root | Displays a sorted plain-text or CSV report of all Banks and Presets |
