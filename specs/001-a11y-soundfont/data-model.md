# Data Model: a11y soundfont

## Core Domain Entities (Qt-Free C++17)

1. **`EltID`** (`src/core/types/eltid.h`)
   - Identifies any node in a SoundFont hierarchy: `(ElementType typeElement, int indexSf2, int indexElt, int indexElt2, int indexMod)`.
   - `ElementType`: `elementSf2`, `elementSmpl`, `elementInst`, `elementPrst`, `elementInstSmpl`, `elementPrstInst`, `elementInstMod`, `elementPrstMod`, `elementInstSmplMod`, `elementPrstInstMod`, `elementSf2Mod`, and root categories.

2. **`Soundfont`** (`src/core/model/soundfont.h`)
   - Metadata: `_IFIL` (SF2 version 2.01 / 2.04 / 3.00), `_INAM` (bank name), `_ISNG`, `_IROM`, `_IVER`, `_ICRD`, `_IENG`, `_IPRD`, `_ICOP`, `_ICMT`, `_ISFT`.
   - File state: `_fileNameInitial`, `_fileNameForData`, `_numEdition`, dirty flag (`isEdited`).
   - Collections (`IndexedElementList`): `_smpl` (`Smpl*`), `_inst` (`InstPrst*`), `_prst` (`InstPrst*`), `_defaultModulators` (`Division*`).

3. **`Smpl` & `Sound`** (`src/core/model/smpl.h`, `src/core/sample/sound.h`)
   - Audio sample properties (`InfoSound`): `dwLength`, `dwSampleRate`, `wChannels`, `wBpsFile` (16 or 24-bit), `loops` (`start`, `end`), `dwRootKey`, `iFineTune`, `_wSampleLink`, `_sfSampleType` (`monoSample`, `leftSample`, `rightSample`, `linkedSample`, etc.).
   - Non-visual analysis summary (`SampleAnalysisReport`): fundamental Hz, estimated MIDI root key + cents correction, peak dBFS, integrated/steady loudness LUFS, duration seconds, loop seam correlation.

4. **`InstPrst` & `Division`** (`src/core/model/instprst.h`, `src/core/model/division.h`)
   - Represents an Instrument or Preset (`_name`, `_extraFields` for Bank/Preset number) with one `_globalDivision` and 0..N child `Division` zones.
   - Each `Division` holds `AttributeValue _attributeValues[champ_end]` + `bool _attributeSet[champ_end]` (for ~50 SF2 generators: keyRange, velRange, attenuation, pan, tune, vol/mod envelopes, LFOs, filter, reverb/chorus, sampleModes) and `IndexedElementList<Modulator*>`.

5. **`ActionManager` & `ActionSet`** (`src/core/actionmanager.h`)
   - Transactional Undo/Redo stack per open `sf2Index`. All core mutations go through `SoundfontManager` and commit via `endEditing(source)` to generate reversible `Action` records and emit change notifications to UI observers.

6. **`ToolDescriptor` & `ToolParameter`** (`src/core/tools/abstracttool.h`)
   - Declarative metadata for Polyphone batch tools (ID, localized/English name, description, supported `ElementType`s, typed parameters: integer/float/bool/enum/string with min/max/step/unit) so wxWidgets generates accessible keyboard dialogs uniformly.

7. **`AudioMidiSession`** (`src/audio/`)
   - Wraps `SynthCore` (from `synth_core`), `SoundEngine` (`std::thread` audio worker), `AudioDevice` (`RtAudio`), and `MidiDevice` (`RtMidi` + QWERTY note mapper).
