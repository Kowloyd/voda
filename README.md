# VODA — 6-glasni DCO polysynth (VST3 / AU / Standalone)

Originalni plugin čija je arhitektura po uzoru na klasične 6-glasne DCO polysynthe ranih 80-ih (tip Juno-60).
Jedan C++ kod builduje se za **Windows, macOS (Universal: Intel + Apple Silicon) i Linux**.

## Šta ima (po specifikacijama iz Juno-60 uputstva, str. 32)
| Sekcija | Kontrole |
|---|---|
| MEMORY | LED displej, BANK 1–7, PATCH 1–8, WRITE, MANUAL; 56 fabričkih patcheva iz uputstva (11 Strings 1 … 78 Synthesizer Drum) |
| ARPEGGIO | On/Off, Mode (Up / U&D / Down), Range 1–3, Rate 1.5–50 Hz, Clock (INT / HOST tempo 1/16), lampica STEP |
| LFO | Rate 0.3–20 Hz, Delay Time 0–2 s, Trig Mode AUTO/MAN + taster TRIGGER |
| DCO | Range 16'/8'/4', LFO, PWM, PWM Mode ENV/MAN/LFO, Pulse, Saw, Sub on/off + Sub Osc nivo, Noise |
| HPF | 4 pozicije (0 = bas boost, 1 = ravno, 2–3 high-pass) |
| VCF | Freq (veliko dugme), Res (0 do samooscilacije), Env polaritet NORM/INV, Env, LFO, Kybd 0–100% |
| VCA | ENV / GATE, Level (−5 … +5) |
| ENV | A 1 ms–3 s, D 2 ms–12 s, S 0–100%, R 2 ms–12 s |
| CHORUS | Off / I / II / I+II |
| CONTROLLERS | Volume, Tune ±50 c, Key Transpose ±12, Octave Transpose, Bend Sens DCO, Bend Sens VCF |
| HOLD | drži note i zaključava arpeggio; radi i sustain pedala (CC64) |
| MONITOR | VU metar izlaza (dBFS) i LFO metar |
| ZOOM | 50 / 75 / 100 / 125 / 150 % (i ručno mijenjanje veličine u tom rasponu) |

**Memorija:** BANK + PATCH učitava patch. WRITE (trepće) → izaberi BANK/PATCH → WRITE snima.
MANUAL u toku snimanja otkazuje, inače prebacuje displej na "--" (zvuk = trenutni položaj knobova).
Tačka na displeju znači da je patch izmijenjen. Patchevi se čuvaju u projektu DAW-a.
Volume, Tune, Key Transpose, Bend i HOLD nisu dio patcha (kao na originalu).

Selektori: klik prebacuje u sljedeću poziciju, klik na natpis bira tu poziciju, prevlačenje radi kao kod knoba.
Dupli klik na knob vraća podrazumijevanu vrijednost.

![VODA](docs/voda_gui.png)

**Demo:** [pad + arpeggio, 100 BPM](docs/audio/demo_pad_arp_delay_100bpm.mp3) · [bas arpeggio sa otvaranjem filtera, 80 BPM](docs/audio/demo_bass_arp_80bpm.mp3)
(skripte: `tools/demo_render.cpp`, `tools/demo_bass_render.cpp`; delay u demoima je dio miksa, ne plugina)

## Instalacija (Windows)
Na GitHubu otvori **Releases** i skini `VODA-Setup-1.0.0.exe`, pokreni ga i otvori VODA u DAW-u (VST3).
Bez instalera: `VODA-1.0.0-Windows-x64.zip`, a `VODA.vst3` kopiraj u `C:\Program Files\Common Files\VST3\`.

## Gotov plugin bez builda
Svaki push na GitHub automatski builduje plugin za Windows i Linux (GitHub Actions, `.github/workflows/build.yml`).
Na GitHubu otvori **Actions → posljednji "Build VODA" → Artifacts** i skini `VODA-Windows` ili `VODA-Linux`. Tag `vX.Y.Z` pravi i Release sa instalerom.
Tu je i izvještaj testova (`VODA-test-report-…`).

Na macOS-u nepotpisan plugin može biti blokiran: `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/VODA.vst3`

## Build
Treba: **CMake ≥ 3.22**, C++17 kompajler, Git. JUCE se skida sam.
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
```
* **Windows**: Visual Studio 2022 → `build/Voda_artefacts/Release/VST3/VODA.vst3` u `C:\Program Files\Common Files\VST3\`
* **macOS**: Xcode → VST3 i AU u `build/Voda_artefacts/Release/` → `~/Library/Audio/Plug-Ins/VST3/` i `.../Components/`
* **Linux**:
  ```bash
  sudo apt install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxinerama-dev \
       libxcursor-dev libxext-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev
  ```
  → `.vst3` u `~/.vst3/`

## Testovi
```bash
cmake --build build --config Release --target VodaTests
./build/VodaTests_artefacts/Release/VodaTests report.md
```
Test okreće svaku kontrolu kroz GUI i provjerava parametar, za svaki parametar renderuje zvuk i mjeri
efekat (visina, svjetlina, nivo, attack, stereo širina…), provjerava sve pozicije selektora, VU metre i memoriju.
Rezultat: `report.md` + slike `meter_low/mid/hot.png`.

`tests/render_test.cpp` je brzi test samog zvučnog motora bez JUCE-a.

## Struktura
```
Source/Engine.h            zvučni motor (čist C++)
Source/FactoryPatches.h    56 fabričkih patcheva (iz tabele u uputstvu, str. 25–28)
Source/PluginProcessor.*   parametri, MIDI, memorija, stanje
Source/PluginEditor.*      6U rack GUI
tests/plugin_test.cpp      kompletan test (GUI, zvuk, metri, memorija)
tools/factory_patch_chart.txt  prepis tabele patcheva
```

## Licenca
JUCE 8: AGPLv3 ili komercijalna licenca (besplatna „Starter“ do određenog prihoda).
