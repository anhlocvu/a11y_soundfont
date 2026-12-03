# Complete Guide: Creating a SoundFont from Scratch in a11y soundfont

This guide walks you through every step of building a complete, playable SoundFont (`.sf2` or `.sf3`) using **a11y soundfont** with keyboard navigation and NVDA.

Related documentation: [Quick Start Guide](QUICKSTART.md) | [Vietnamese Guide (Hướng dẫn Tiếng Việt)](GUIDE_VI.md).

## Understanding the Three-Layer SoundFont Structure

Every SF2 SoundFont is organized into three layers shown in the **SoundFont Structure Tree**:

1. **Samples**: Raw mono or linked stereo (`_L` / `_R`) audio recordings with a **Root Key**, sample rate, and optional loop points.
2. **Instruments**: Collections of sample **Zones** that define which keys (`Key range`) and velocities (`Velocity range`) trigger each sample, plus envelopes (ADSR), filters, panning, tuning, and loop playback mode.
3. **Presets**: MIDI-selectable programs identified by **Bank** (`0` to `128`) and **Preset** (`0` to `127`) numbers. Presets contain one or more Instrument **Layers**. External MIDI players and DAWs load Presets, not Instruments directly.

## Workspace Layout and Navigation

The main window contains three keyboard-accessible regions:

1. **SoundFont Structure Tree** (left pane): Search filter (`Filter Tree`, `Clear` button) above the hierarchical tree. Item names appear at the start of every label so first-letter navigation works immediately.
2. **Editor Detail Pane** (right pane): Context-sensitive editor that switches automatically between **SoundFont Information**, **Sample Editor Pane**, and **Instrument and Preset Editor** (`Generators` and `Modulators` tabs).
3. **Audition Bar** (bottom pane): **Live QWERTY Piano (F8)** checkbox, **Octave** spinner (`0` to `8`), **Velocity** spinner (`1` to `127`), **Play Reference Note (F9)** button, **Panic: Stop All Notes (F12)** button, and **Calibration Tone (A4)** toggle.

Press `F6` (forward) or `Shift+F6` (backward) at any time to cycle focus across these three regions.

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

1. On startup an empty `Untitled SoundFont` tab is open. Press `Ctrl+N` (**File -> New SoundFont**) anytime to open another tab.
2. In the tree, select the top root node (`SoundFont: Untitled SoundFont (...)`).
3. Press `F6` to focus **SoundFont Information**.
4. Fill in **SoundFont Title**, **Author / Engineer**, **Copyright**, **Product**, and **Comments**.
5. Activate **Apply SoundFont Metadata**.

## Step 3: Import Audio Samples

1. Press `Ctrl+I` or open **Authoring -> Import Audio Samples...**.
2. Select one or more `.wav`, `.flac`, or `.ogg` files and confirm.
3. Behavior on import:
   - Mono files create one Sample entry (truncated safely to the 20-character SF2 limit).
   - Stereo files automatically split into paired `<name>_L` (Left) and `<name>_R` (Right) samples with SF2 sample links configured.

## Step 4: Inspect, Tune, and Loop Samples Without Visual Waveforms

Expand `Samples` in the tree, highlight a Sample, and press `F6` to open the **Sample Editor Pane**.

### 4.1 Non-Visual Acoustic Analysis

1. Activate **Analyze Pitch & Levels**.
2. Move to the read-only **Non-Visual Acoustic Readout** field to inspect:
   - **Duration**, **Sample Rate**, and **Frames**
   - **Peak Level (dBFS)**, **RMS Level (dBFS)**, and **Steady Loudness (LUFS)**
   - **Detected Pitch**: closest note name, frequency in Hz, cent offset, and confidence percentage
   - **Attack Time (ms)**, **Spectral Centroid (Hz)**, and **HNR (dB)**
   - **Loop Status**: loop bounds, correlation, and **Seam Click (dB)**

### 4.2 Root Key, Cleaning, and Volume

1. Enter the true pitch in **Root Key (e.g. C4 or 60)**. If the analysis readout showed a slight detune (for example `+12 cents`), compensate in **Pitch Correction (cents)** (`-12`).
2. Activate **Apply Changes**.
3. Use quick sample buttons as needed:
   - **Trim Silence**: strips leading silence and trailing audio past the end or loop.
   - **Normalize (-1 dBFS)**: raises peak level cleanly.
   - For custom gain adjustments, filtering, or balancing linked stereo channels, use the `[Sample]` entries under the **Tools** menu.

### 4.3 Creating Seamless Loops for Sustained Sounds

- For percussive or one-shot sounds (drums, plucked hits), leave **Loop Start (frames)** and **Loop End (frames)** at `0` (Unlooped).
- For sustained sounds (piano, strings, organ, brass, synth pads):
  1. Activate **Auto-Loop** to automatically locate seamless loop points.
  2. Activate **Audition Loop Seam** to hear playback right across the loop transition.
  3. If you hear a click or bump, run **Analyze Pitch & Levels** to inspect **Correlation** and **Seam Click**, then refine using **Loop Start -1**, **Loop Start +1**, **Loop End -1**, and **Loop End +1** until the seam sounds smooth.
  4. For difficult material, run **Tools -> [Sample] Loop crossfade** to blend the waveform before the loop end.

## Step 5: Multi-Select Samples and Build Instruments

### 5.1 Multi-Selecting Items in the Tree

The **SoundFont Structure Tree** lets you mark multiple elements for batch **Bind**, **Tools**, and **Delete** operations while keeping normal arrow browsing intact:

| Key in Tree | Effect |
|---|---|
| `Space` | Mark or unmark the focused item (appends `, [Selected]` and announces count); moving with `Up`/`Down` preserves marks |
| `Shift+Up` / `Shift+Down` | Mark a contiguous range of sibling items in the same group |
| `Ctrl+A` | Mark all currently visible items in the active category or parent group |
| `Escape` | Clear all multi-selection marks |

Tip: You can also type text into **Filter Tree** first (for example `Piano`), press `Tab` twice past **Clear** to return focus to **SoundFont Structure Tree**, and then press `Ctrl+A` to mark only the matching samples.

### 5.2 Creating and Populating an Instrument

1. Press `Ctrl+Shift+I` (**Authoring -> New Instrument**), enter a name (up to 20 characters for SF2), and confirm.
2. Focus the tree (`F6` if needed), navigate to `Samples`, and mark all Samples that belong to this Instrument using `Space`, `Shift+Down`, or `Ctrl+A`.
3. Open **Authoring -> Bind Sample to Instrument...**, choose your Instrument in the dialog, and confirm. All marked Samples are bound as Zones in a single undoable step.
4. To automatically split multiple pitched samples across the keyboard:
   - Select the **Instrument** node in the tree (press `Escape` first if multiple items are still marked).
   - Run **Tools -> [Instrument] Auto key distribution**. Each Zone receives a continuous `Key range` based on its `Root key`.

## Step 6: Shape Generators, Envelopes, and Modulators

Select an **Instrument** (edits **Global Zone** defaults for all Zones) or an individual **Zone** in the tree, then press `F6` to reach the **Instrument and Preset Editor**:

- To rename the Instrument, edit **Element Name** and activate **Update Header**.
- Move to **SF2 Generators Table**. Navigate rows with `Up`/`Down`, press `Enter` or `F2` to edit a value, and press `Delete` to reset a parameter to `(unset)`. After closing the editor dialog, focus returns to the same row.

### Essential Parameters to Review

| Parameter | Purpose and Typical Values |
|---|---|
| `Loop playback` | Must be `1` (Continuous Loop) or `3` (Loop & Continue) on looped samples; default `0` plays once without looping |
| `Key range` | Playable note span, entered as `C2-C5` or `36-72` |
| `Velocity range` | MIDI velocity span (`0-127`), used for soft/loud velocity layers |
| `Pan [-50;50]` | Stereo position at Instrument level; set `_L` zones to `-50` and `_R` zones to `50` |
| `Vol env attack (s)` | Fade-in time (`0.001` for crisp attacks, `0.2` to `1.5` for slow strings/pads) |
| `Vol env decay (s)` / `Vol env sustain (dB)` | Decay time and sustain attenuation below peak |
| `Vol env release (s)` | Fade-out time after releasing a key (`0.3` to `1.5` prevents abrupt cutoffs) |
| `Filter cutoff (Hz)` / `Filter resonance (dB)` | Low-pass filter brightness and emphasis |
| `Exclusive class` | Assign the same positive integer (such as `1`) to mutually exclusive drum hits (for example open and closed hi-hat) |
| `Attenuation (dB)` | Reduces level of a loud Zone or Instrument |

### Modulators and Live Audition

- Press `Ctrl+PageDown` to switch to the **Modulators** tab, where you can **Add Modulator**, **Edit Modulator** (`Enter`/`F2`), or **Remove Modulator** (`Delete`).
- Press `F8` to toggle **Live QWERTY Piano** (white keys on `Z..M` and `Q..P`, black keys on `S,D,G,H,J` and `2,3,5,6,7,9,0`), or press `F9` to trigger a single Reference Note. Press `F12` anytime to stop stuck notes.

## Step 7: Create Presets and Export Your SoundFont

1. Press `Ctrl+Shift+P` (**Authoring -> New Preset**) and enter a Preset name. The next free `Bank:Preset` number is assigned automatically.
2. In the tree, mark one or more Instruments (`Space`, `Shift+Down`, or `Ctrl+A`) and run **Authoring -> Bind Instrument to Preset...**.
3. To change Bank or Program numbers (for example Bank `128` for General MIDI drum kits), select the **Preset** in the tree, press `F6`, edit **Bank** (`0` to `128`) and **Preset** (`0` to `127`), and activate **Update Header**.
4. Select the root `SoundFont` node and optionally run:
   - **Tools -> [SoundFont] Remove unused elements** to purge unreferenced Instruments and Samples.
   - **Tools -> [SoundFont] List presets** to inspect a sorted summary of all Banks and Presets.
5. Press `Ctrl+S` (**File -> Save SoundFont**) or `Ctrl+Shift+S` (**File -> Save As / Export...**) to save as `.sf2` (uncompressed standard) or `.sf3` (Ogg Vorbis compressed), or export to `.sfz`, `.dls`, or `.csv`.
