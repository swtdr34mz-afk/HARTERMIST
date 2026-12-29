# HARTERMIST – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 3.0
- Fix: a note no longer rings on forever when the DAW ends it on another MIDI channel than it began, or begins it on two

## 2.9
- VOICE LIMIT, from 1 to all 8 voices, for a computer that is short of power: MENU, Global. Off as it comes, kept with your project and not with the sound. <!-- no-announce -->

## 2.8
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 2.7
- The BBD echoes stay as loud in mono as in stereo: left and right now come at the same time, the width cancels out in mono. <!-- no-announce -->

## 2.6
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 2.5
- The window opens smaller the first time: at most 70 % of the screen, so it fits inside a DAW's own frame; a size you have set yourself stays as it is <!-- no-announce -->

## 2.4
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 2.3
- The WAVE knob shows the wave by name (SAW, SQUARE, TRI, and the mix in between, e.g. SAW > SQUARE 40%); with LFO SYNC on BPM, the LFO rates show their note value (1/4, 1/8 ...). <!-- no-announce -->

## 2.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 2.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 2.0
- Version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 1.10
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.9.8
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 1.9.7
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.9.6
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.9.5
- Fix: DRIVE no longer swallows the resonance. On HIGH it used to push the signal about 16 dB over the filter's feedback, so turning RESONANCE up did next to nothing; the drive now has its own stage in front of the filter and the resonance sings through it (with DRIVE on HIGH as strong as without), while more of the input is given back to the filter so the sound keeps its body. Level as before.

## 1.9.4
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 1.9.3
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 1.9.2
- Sound: more analogue - the oscillators drift slowly like real VCOs (a gentle wander every few seconds instead of a fast wobble), and a new output stage keeps big chords clean: a limiter rides the level instead of clipping, a little low-end weight, shrill highs tamed, never past -3 dBFS. <!-- no-announce -->

## 1.9.1
- New: SKIN key at the top right - switch to CLASSIC, HARTERMIST's first panel (the brushed black face, the white-blue screen), as an extra look; the car stereo stays the default, the choice is kept for every window
- New: own MIDI Learn - right-click a knob, slider or button: MIDI Learn / Forget MIDI, then the DAW's own items in the same menu; works in every DAW and the assignments are saved with the project
- Fixed: with the cutoff all the way down, the start of each note no longer comes through as a soft click - shut is shut
- Fixed: the right-click menu opened far to the left of the mouse in FL Studio - it now opens right at the mouse

## 1.9.0
- Measured on a real Artemis (C0PYC4T recordings by Depattern - thank you!): the cutoff knob now sweeps like the hardware's (it was about two octaves too dark in the middle, and closes fully at the bottom), and the envelopes' attack, decay and release follow its curve (they were far too short in the first half of the knob).
- Your programs and projects sound as before: their cutoff and envelope knobs are moved to the matching spots of the new curves when they load.

## 1.8.9
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.8.8
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.8.7
- Smoother filter knobs (two smoothing stages, so DAW automation and the knob's steps glide without stairs) <!-- no-announce -->

## 1.8.6
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 1.8.5
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 1.8.4
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 1.8.3
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 1.8.2
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 1.8.1
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 1.8.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - Moonlit Pad (pad), Wild Brass (poly) and Huntress Bass (bass). HARTERMIST is an instrument to learn, not a preset dispenser
- Already had HARTERMIST? Your own programs stay right where they are, and the old factory programs are kept for you in Programs/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update

## 1.7.2
- Fix: the ping-pong delay sits as loud on the right as on the left

## 1.7.1
- New: VCM (settings menu > VCM): every voice gets its own small, fixed character - a few cents off, a filter a little brighter or darker, a touch louder or quieter - like a real instrument built from voice cards. OFF by default, so existing sounds stay as they are
- New: CLAP version in every download (Windows: put the .clap into C:\Program Files\Common Files\CLAP, Linux: ~/.clap; the Mac installer does it for you)
<!-- no-announce -->

## 1.7.0
- New: HARTERMIST for the MPC - the same engine on 8 touch pages (VCO, LFOs, filters, envelopes, all four effect pages with their sliders named for the algorithm, arpeggiator and sequencer, the menu), the factory programs with their mod matrix and sequence as MPC programs, the Q-Links on every page

## 1.6.11
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 1.6.10
- Fix: no more click when you switch DRIVE (OFF, LOW, MID, HIGH) while a note sounds: its gain glides over 12 ms now.
- Tests: the click test also switches DRIVE and brings the distortion in, and holds a driven wave's own edges for no click. <!-- no-announce -->

## 1.6.9
- Tests: a click test (wave, effect in/out, its type, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 1.6.8
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 1.6.7
- Fix: a note-on that simply comes twice (with one note-off) no longer leaves the note hanging. <!-- no-announce -->

## 1.6.6
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 1.6.5
- Fix: no more hanging notes when you change the program while holding keys (e.g. to a program with the arpeggiator or unison on, or back). Letting go of the keys now always ends the notes.

## 1.6.4
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 1.6.3
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 1.6.2
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 1.6.1
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 1.6.0
- New look: a 90s car stereo. Matte black faceplate, chrome-lettered name, orange speed stripes on the section titles, chrome trim
- A wide backlit LCD with 14-segment letters: the preset name big, place and tempo under it, ARP / SEQ / REC / PLAY icons and an eight-bar voice analyser; the effect pages' values in the same letters
- Black rubber keys with an orange backlit slit, black knobs with a chrome rim and an orange line, rubber slider caps
- Lettering now in Barlow

## 1.5.0
- New panel, HARTERMIST's own: tobacco-brown powder coat, sections on inset plates, new section order (control block on the left, OUTPUT over ENV on the right)
- New lettering: Barlow Condensed for all legends and the logo (replaces the old squared stroke letters)
- Champagne knob caps, square-shouldered slider caps with a printed scale, ivory buttons that light amber, amber screen
- SWTDR34MZ tag moved to the bottom right

## 1.4.3
- Fix: with SPREAD up, sounds no longer lean to the left or wander from left to right. A single note now sits in the middle and the next ones go right and left in turn; MONO sits in the middle. (Thanks MichealW WA for the report on the other synths - HARTERMIST had the same thing.)

## 1.4.2
<!-- no-announce -->
- The voice menu says 6 voices (classic).

## 1.4.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 1.4.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 1.3.0
New: PHONE REMOTE. Click PHONE under the name, switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets the filters, both envelopes, the oscillator and the LFOs, Arp / Seq / Legato, glide, PANIC and the programs - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 1.2.1
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 1.2.0
New: section zoom. Click a section's name (VCO or VCF; a small magnifier shows under the mouse) and that section fills the window, sharp and fully playable - handy on small screens and laptops. The X, ESC, a click beside it or on its name again brings back the whole panel. (The MPC version stays as it is.)

## 1.1.0
Sharing sounds made easy: the SAVE window has two new buttons.
- **Folder** opens the folder with your own programs in Explorer, Finder or the file manager.
- **Import...** takes in programs from someone else: pick one or more `.hartermist` files, or a `.zip` of them. They show up in the list right away; a program you already have is not replaced.

## 1.0.4
After saving a sound of your own, the plugin now stays on it (before, Cubase, FL Studio and other VST3 hosts switched to another patch, so the new one had to be loaded again).

## 1.0.3
New: HARTERMIST for Linux - VST3, LV2 and a standalone app (64-bit, built on Ubuntu 22.04). Checked with pluginval like the Windows version.

## 1.0.2
The window opens as large as you left it - also after closing and reopening the DAW (before, it came back at the smallest size). A new instance starts at the size you used last.
Saving your own sounds fixed: the save window now opens inside the plugin (before, it could open hidden behind the DAW's plugin window, so nothing got saved). If Windows keeps apps out of the Documents folder, your sounds are saved in AppData instead. A failed save now says so.

## 1.0.1
HARTERMIST 1.0.1

- Right-click any knob, slider or button: the host's own menu for that parameter (MIDI learn, automation, ...). A right click never changes a value, a right drag moves nothing.
- CC74 as a mod matrix source is centred on 64: at 64 it moves nothing, under 64 down, over 64 up (FL Studio and controllers such as the Launchkey send CC74 = 64 with their notes). CC121 sets it back to 64.
