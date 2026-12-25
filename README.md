# CORROTTI BITCRUSH — VST3 (C++ / JUCE 8)

Bitcrusher professionale e processore di glitch digitali. Motore DSP scritto da zero
(nessuna formula "basilare"), GUI costruita sopra l'artwork originale, 65 parametri
automatizzabili, 53 preset factory, preset utente, undo/redo, oversampling fino a 8x.

---

## 1. Stato di verifica (cosa è stato davvero compilato e testato)

| Verifica | Dove | Esito |
|---|---|---|
| Test-suite DSP (`tests/dsp_tests.cpp`): trasparenza, oversampling, quantizzatore, decimatore, preset, randomizer, declick, fuzz (400 run, 5 sample rate, mono/stereo, automazione casuale), CPU | Linux, g++ 13 | **PASSATA** |
| Compilazione del plug-in VST3 completo (processor + GUI) con JUCE 8.0.4 | Linux x86-64 | **OK, 0 errori** |
| Harness (`tests/plugin_harness.cpp`): tutti i preset con audio, salvataggio/ripristino stato, randomize + undo/redo, apertura/chiusura/resize editor, screenshot GUI | Linux + display virtuale | **PASSATO** |
| Caricamento del `.vst3` compilato tramite l'host VST3 di JUCE (`tests/vst3_host_check.cpp`): scan, layout mono/stereo, 66 parametri, audio a 44.1/48/96 kHz con buffer 64–1024 sotto automazione casuale, stato via interfacce VST3, editor | Linux + display virtuale | **PASSATO** |
| **Build Windows 64-bit e test in FL Studio** | — | **NON eseguiti** da me (ambiente Linux). La build Windows la fa GitHub Actions (sezione 2, metodo A), che esegue anche i test DSP e il caricamento del `.vst3` come in una DAW. |

---

## 2. Compilare il VST3 per Windows 64-bit

### Metodo A — GitHub Actions (consigliato: non serve installare niente)
Il progetto contiene già `.github/workflows/build.yml`: GitHub compila il plug-in su un PC Windows
nel cloud, esegue i test e ti dà il file `.vst3` da scaricare.

1. Su GitHub: **New repository** → nome `corrotti-bitcrush` → *Public* → **Create repository**.
2. **uploading an existing file** → trascina **il contenuto** della cartella `CorrottiBitcrush`
   (non la cartella stessa: `CMakeLists.txt` deve stare nella radice del repository) → **Commit changes**.
3. Controlla che esista il file `.github/workflows/build.yml`. Se manca: **Add file → Create new file**,
   scrivi nel nome esattamente `.github/workflows/build.yml` e incolla il contenuto del file.
4. Tab **Actions** → apri l'esecuzione *Build CORROTTI BITCRUSH* (circa 10–15 minuti; se non parte: **Run workflow**).
5. A fine build, in basso in **Artifacts**, scarica `CORROTTI-BITCRUSH-VST3-Windows-x64`, estrai lo zip
   e installa come nella sezione 3.

Se uno step diventa rosso, il `.vst3` di solito è comunque negli Artifacts se lo step *Build* è verde;
copia il log dello step fallito e mandalo per la correzione.

### Metodo B — Visual Studio sul tuo PC

#### Requisiti
1. **Visual Studio 2022** (anche Community) con il carico di lavoro **"Sviluppo di applicazioni desktop con C++"**.
2. **CMake ≥ 3.22** (https://cmake.org/download — spunta "Add CMake to PATH").
3. **Git** (https://git-scm.com) — serve per scaricare automaticamente JUCE 8.0.4.

#### Metodo rapido
Doppio click su **`build_windows.bat`** (oppure da un *Prompt dei comandi*):

```bat
cd CorrottiBitcrush
build_windows.bat
```

Lo script configura il progetto, compila VST3 + Standalone + test DSP in Release ed esegue i test.

#### Metodo manuale
```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target CorrottiBitcrush_VST3 CorrottiBitcrush_Standalone
cmake --build build --config Release --target corrotti_dsp_tests
build\Release\corrotti_dsp_tests.exe
```

Se hai già JUCE sul disco: `cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCORROTTI_JUCE_PATH=C:/percorso/JUCE`
(oppure metti la cartella `JUCE` accanto a questo README). Il runtime MSVC è statico: il plug-in
non richiede il Visual C++ Redistributable.

#### Risultato
```
build\CorrottiBitcrush_artefacts\Release\VST3\CORROTTI BITCRUSH.vst3          <- il plug-in
build\CorrottiBitcrush_artefacts\Release\Standalone\CORROTTI BITCRUSH.exe     <- versione standalone
```

---

## 3. Installazione in FL Studio

1. Esegui **`install_vst3.bat`** come amministratore (tasto destro → *Esegui come amministratore*),
   oppure copia a mano la cartella `CORROTTI BITCRUSH.vst3` in `C:\Program Files\Common Files\VST3\`.
2. In FL Studio: **Options → Manage plugins → Find installed plugins** (o *Start scan*).
3. Cerca "CORROTTI" nella lista, attiva la stellina (preferito).
4. Nel Mixer: slot di un insert → **CORROTTI BITCRUSH** (categoria Effects / Distortion).

Note per FL Studio: la latenza (55 campioni, ~1.2 ms a 44.1 kHz) è dichiarata all'host e resta
costante qualunque sia l'oversampling, quindi la compensazione del ritardo di FL funziona senza
interventi. L'interfaccia è ridimensionabile dall'angolo in basso a destra (512–1536 px, proporzioni fisse);
la dimensione viene salvata nel progetto.

---

## 4. Architettura DSP

```
IN ─► [M/S encode] ─► PRE FILTER (SVF TPT) ─► + FEEDBACK (loop con AGC, DC block, soft-clip)
   ─► ┌──────────────── OVERSAMPLING 1x/2x/4x/8x (FIR half-band Kaiser, fase lineare) ───────────────┐
      │ DRIVE (6 curve) ─► [AA 4° ordine] ─► SAMPLE-RATE REDUCER (clock frazionario, jitter,          │
      │ interpolazione Hold/Linear/Cubic, modalità Aggressive) ─► LFSR NOISE ─► QUANTIZER (double,     │
      │ bit frazionari, 6 curve, dither RPDF/TPDF/Gauss/noise-shaping 2° ordine, bit flip)            │
      └─────────────────────────────────────────────────────────────────────────────────────────────────┘
   ─► compensazione latenza ─► rimozione DC introdotta ─► GLITCH ENGINE ─► FREEZE ─► [M/S decode]
   ─► POST FILTER ─► WIDTH ─► AUTO GAIN ─► declick ─► MIX (dry allineato) ─► OUTPUT ─► CLIP GUARD
```

Punti chiave:
- **Zero allocazioni nel thread audio**: tutta la memoria è allocata in `prepareToPlay`.
- **Nessun lock nel thread audio**: meter, oscilloscopio e indicatori passano tramite atomics.
- **Latenza costante** (55 campioni) per ogni impostazione di oversampling: dry e wet restano allineati.
- **Trasparenza ai valori neutri**: con i default il residuo misurato è ≤ −102 dB (con OS 1x: −150 dB).
- **Oversampling misurato**: aliasing di un seno a 15 kHz in hard-clip −10 dB (1x) → −37 dB (2x) → −50 dB (4x) → −55 dB (8x); risposta −0.13 dB a 20 kHz.
- **Declick** automatico sui cambi di modalità (drive, quantizzazione, filtri, oversampling…).
- **Fault recovery**: se un valore non finito comparisse, il blocco viene silenziato e lo stato ripulito.
- **CPU** (stereo, 44.1 kHz): ~0.6% (1x) · ~1.2% (2x) · ~4.4% (4x tutto attivo) · ~7.7% (8x caso peggiore) di un core.

---

## 5. Parametri

**CRUSH** — Bit Depth 1–32 (frazionario; *SNAP* aggancia a 1-2-3-4-5-6-8-10-12-16-20-24-32) ·
Quant (Round, Mid-Rise, Truncate, Floor 2C, Mu-Law, Float) · Dither (Off, Rect, TPDF, Gauss, Shaped) ·
Sample Rate 20 Hz → FULL · Classic/Aggro · AA (anti-alias) · Interp (Hold, Linear, Cubic) · Jitter.

**DRIVE** — 0–36 dB · Clean, Soft Sat, Hard Sat, Analog (asimmetrica), Digital OD (wavefold), Extreme (overflow).

**PRE / POST FILTER** — LP / HP / BP, Cutoff 20 Hz–20 kHz, Reso, ON.

**OUTPUT** — Mix 0–100%, Output ±24 dB, Auto Gain, Feedback 0–95%, FB Time 1–500 ms, meter IN/OUT/DMG.

**GLITCH** — Glitch (reverse, gate, tape-stop, salti di crush), Stutter, S&H, Bit Flip, Pitch, Corrupt
(byte-swap, XOR, bit bloccati, packet loss, pacchetti mescolati), Noise (LFSR stile console), RND AMT,
griglia SYNC al BPM o FREE TIME, FRZ LEN. **FREEZE** è nella barra in alto.

**MODULATION** — 2 LFO (Sine, Triangle, Square, Saw, Random · Rate libero 0.01–40 Hz o BPM Sync
1/64…4/1 con terzine e puntate · Depth) e matrice 2×6: Bits (±12 bit), Rate (±5 ottave), Pre Cut,
Post Cut (±5 ottave), Drive (±24 dB), Jitter.

**STEREO / ENGINE** — L/R o Mid/Side, Stereo Link, Width 0–200%, Ch Offset, Oversampling 1x–8x, Clip Guard.

Ogni controllo: automazione host, tooltip, **doppio click = valore di default**, **Ctrl + trascina = regolazione fine**, rotella del mouse.

---

## 6. Preset

Browser: clic sul nome del preset (menu per categorie), frecce `<` `>`, **SAVE** per i preset utente
(salvati in `Documenti\CORROTTI BITCRUSH\Presets\*.cbpreset`, file XML leggibili).
**RANDOMIZE** genera patch casuali ma musicali; l'intensità dipende da **RND AMT**. Tutto è annullabile con **UNDO**.

| Categoria | Preset |
|---|---|
| Retro Gaming | Pocket Handheld · Cartridge Hero · 16-Bit Console Warm · Arcade Cabinet 87 · FM Console DAC · Power-Up Zap SFX · Coin Blip SFX · Game Over Tape-Stop |
| 8-Bit | 8-Bit Lead Classic · Square Soul 1-Bit · Chiptune Drums · Pixel Bass · Tracker Sample 8-Bit |
| Glitch | Glitch Transition Riser · Buffer Overflow · Stutter Machine · Broken CD Skip · Packet Loss Vox |
| Hyperpop | Angel Static (HP Vox) · Sugar Crush Vocal · Hyper Lead Shred · Bubblegum Bitpop · Glitter Grenade |
| Digicore | Digicore Vox Shimmer · Server Room Bass · Discord Ping Synth · Laptop Mic Crush · Night Drive 2000 |
| Industrial | Factory Press · Rust Grinder · Steel Bass Crusher · Distorted Megaphone |
| Experimental | Feedback Ghosts · Mantissa Dreams · Clock Drift · Why You Can See Me · M/S Fracture |
| Lo-Fi | Dusty Sampler 12-Bit · Cassette Phone · Tape Deck Digital · Bedroom Beat Crush · Old Web Radio |
| Extreme Destruction | Total Annihilation · 1-Bit Apocalypse · Speaker Killer · Data Moshpit · Screaming Feedback |
| Subtle Digital Texture | Subtle 12-Bit Grain · Digital Air · Sparkle Dust · Glue Crush · Ghost Layer |

Per uso: **hyperpop vocals** (Angel Static, Sugar Crush Vocal, Digicore Vox Shimmer) · **distorted vocals**
(Laptop Mic Crush, Distorted Megaphone, Cassette Phone) · **8-bit leads** (8-Bit Lead Classic, Square Soul,
Pocket Handheld, Hyper Lead Shred) · **retro drums** (Arcade Cabinet 87, Chiptune Drums, Dusty Sampler) ·
**digital bass** (Pixel Bass, Server Room Bass, Steel Bass Crusher, FM Console DAC) · **glitch transitions**
(Glitch Transition Riser, Buffer Overflow, Stutter Machine) · **video game SFX** (Power-Up Zap, Coin Blip,
Game Over Tape-Stop) · **aggressive synths** (Rust Grinder, Hyper Lead Shred, Speaker Killer).

---

## 7. Struttura del progetto

```
CMakeLists.txt            progetto JUCE/CMake (VST3 + Standalone + test)
build_windows.bat         build automatica per Visual Studio 2022
install_vst3.bat          copia il .vst3 nella cartella VST3 di sistema
Resources/                artwork (background.jpg), font DejaVu Sans Mono + licenza
Source/dsp/               motore audio (C++17 puro, senza JUCE)
   Engine.*               catena completa, smoothing, declick, metering lock-free
   Oversampler.h          FIR half-band 2x/4x/8x a latenza intera
   Quantizer.h            quantizzatore, dither, noise shaping, bit flip
   Saturator.h            6 curve di drive
   Filters.h              SVF TPT, DC blocker
   Glitch.h               motore eventi glitch + Freeze
   Lfo.h, DspUtil.h       LFO, RNG, smoother, delay line
Source/core/              parametri (unica fonte di verità), preset factory, randomizer
Source/plugin/            AudioProcessor, editor, preset manager
Source/gui/               LookAndFeel, knob pixel, display, browser preset, pagine
tests/                    test DSP, harness del plug-in, check host VST3
```

Strumenti di sviluppo opzionali: `-DCORROTTI_BUILD_HARNESS=ON` (harness + screenshot) e
`-DCORROTTI_BUILD_HOSTCHECK=ON` (`CorrottiHostCheck "percorso\CORROTTI BITCRUSH.vst3"`).

---

## 8. Problemi comuni

- **"Could not find git" / errore nel download di JUCE** → installa Git oppure scarica JUCE 8.0.4 e usa `-DCORROTTI_JUCE_PATH=...`.
- **FL Studio non vede il plug-in** → verifica che la cartella `CORROTTI BITCRUSH.vst3` sia in `C:\Program Files\Common Files\VST3\` e rifai lo scan; in *Manage plugins* controlla che quella cartella sia tra i percorsi di ricerca.
- **Errore di accesso durante la copia** → usa `install_vst3.bat` come amministratore.
- **Volume troppo alto con preset estremi** → Auto Gain e Clip Guard (pagina STEREO / ENGINE) sono attivi di default.

---

## 9. Licenze (da sapere prima di distribuire)

Non sono un avvocato: verifica i termini sui siti ufficiali prima di vendere il plug-in.
- **JUCE 8**: doppia licenza AGPLv3 o licenza commerciale JUCE (https://juce.com/legal/juce-8-licence/).
  Distribuire un plug-in a codice chiuso richiede la licenza commerciale adatta.
- **VST3 SDK** (incluso in JUCE): licenza Steinberg, vedi `VST3_License_Agreement.pdf` nel SDK; il logo VST ha linee guida d'uso proprie.
- **Font DejaVu Sans Mono**: licenza Bitstream Vera, ridistribuibile (`Resources/fonts/LICENSE-DejaVu.txt`).
- **Artwork** (`Resources/background.jpg`): fornito da te.
