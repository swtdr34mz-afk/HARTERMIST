# HARTERMIST for the MPC

An 8-voice analogue-modelling polysynth by **swtdr34mz**, the same engine as the HARTERMIST VST3.

## Installieren

1. Den Ordner `swtdr34mz - VST - HARTERMIST` in den Ordner `VST2 Plugins` auf einem Laufwerk der MPC kopieren
   (USB-Stick, SD-Karte oder interne SSD) - oder über den OpenMPC Plugin Manager.
2. Auf der MPC: *Preferences → Enhancements (Beta) → Enable Enhancements and External Plugin Support* einschalten
   (MPC OS 3.10.1 oder neuer), neu starten.
3. Eine Plugin-Spur anlegen, als Plugin **HARTERMIST** (Hersteller swtdr34mz) wählen.

## Seiten (Funktionstasten)

| Taste | Seite | 2× gedrückt |
|---|---|---|
| 1 | **OSC**: Sub/Noise, VCO1/VCO2, Wave, PW, VCO2, Detune, Glide, FM, Sync, FM Mode | **LFO**: LFO 1, LFO 2, Routing (LFO 1 > VCO, Sync) |
| 2 | **VCF**: Cutoff, Resonance, Env, FFM, Poles, Track, FFM Source; High Pass | **ENV**: Filter- und Amp-Hüllkurve, Shared, Spread, Level |
| 3 | **FX**: Distortion, Modulation (Typ und fünf Regler) | **SPACE**: Delay, Reverb |
| 4 | **ARP**: Arpeggiator, Sequencer, BPM | – |
| 5 | **MENU**: Play Mode, Legato, Glide, VCO1 Tune, Bend Range, Amp Velocity, Instability; Voices, Quality; Level, Drive, INIT | – |

Die Namen der fünf Effekt-Regler wechseln mit dem gewählten Typ, wie am VST. Ein Programm bringt seine Mod-Matrix und
seine Sequenz mit. **QUALITY** steht ab Werk auf ECO; HIGH nur, wenn die CPU-Anzeige viel Luft hat. **VOICES**: 6 auf
den 32-Bit-MPCs, 8 auf MPC XL / Live III ab Werk.

Unofficial and independent: HARTERMIST is its own instrument, not made, endorsed or supported by any synthesizer maker.
