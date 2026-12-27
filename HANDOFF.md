# HANDOFF - HARTERMIST

## MPC-Version (9.12.2026)
- mpc/ wie bei SCH1T/DR34MLESS: Wrapper `mpc/plugin/src/HartermistMpc.cpp` (Programmwechsel lädt Matrix + Sequenz der
  Werksprogramme), Seiten `mpc/skin/render_skin.cpp` (Render.cpp/Look.cpp; Effekt-Legenden je Algorithmus als Lamps),
  `make_skin.py` -> `mpc/plugin/skins/`, Host-Test `mpc/test/`.
- Lokal: Host-Test 16/16, SDK-Validator --strict 0 Fehler. CPU höher als bei den anderen: QUALITY ab Werk ECO.
- Nach dem Release: Homepage-Karte (MPC-Sektion) und Open-MPC-Katalog-PR (mpc/catalog/hartermist.json).
- VOICE LIMIT (`voice_limit`, MENU, Global): kept with the project, never with a sound; it is the last parameter of the list, a new one goes behind it. The engine gets it every block (`setVoiceLimit`; tests: "voice limit").
