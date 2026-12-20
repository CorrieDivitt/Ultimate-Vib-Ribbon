# Release notes

What changed in each release.

## 1.4.0 (2026-12-20): more kinds of music files

Downloads (same as 1.3, new version numbers):

- **Windows, monitor and PC VR**: `Ultimate-Vib-Ribbon-Windows-1.4.0.zip`
- **Meta Quest 3**: `Vib-Ribbon-VR-Quest-1.4.0.zip`
- **Android phones and tablets**, **experimental, feedback welcome**: `Vib-Ribbon-Android-1.4.0-experimental.zip`

New:

- **More kinds of music files**: WAV (also RF64 and Wave64), AIFF, Apple Lossless and AAC (.m4a, .aac: the usual iTunes purchase), Ogg Vorbis, Opus, and DSD (.dsf and .dff, from Super Audio CDs and hi-res stores) join MP3 and FLAC. AAC is decoded by Windows or Android itself, so it is read on Windows, the Quest and Android phones (not yet in the Steam Frame's own build).
- **Back to the top of the music list**: in the music picker, Back (or the button you gave it) jumps to Done at the top; pressed there, it leaves as before. Handy in a long folder of songs.

Changed:

- Your own music now takes less memory while it loads: each song is decoded in small pieces instead of whole at once. Songs sound and play exactly as before, with the same courses.

Your settings and high scores carry over, and your songs give the same courses as before. The Quest and Android APKs install over 1.3 (same signing key).

## 1.3.0 (2026-12-15): Korean names, SD cards, quieter menus

Downloads (same as 1.2, new version numbers):

- **Windows, monitor and PC VR**: `Ultimate-Vib-Ribbon-Windows-1.3.0.zip`
- **Meta Quest 3**: `Vib-Ribbon-VR-Quest-1.3.0.zip`
- **Android phones and tablets**, **experimental, feedback welcome**: `Vib-Ribbon-Android-1.3.0-experimental.zip`

New:

- **Korean file and folder names in your own music.** They used to show as `????`. Every Hangul syllable is now drawn in the game's line style, built from its letters, and single letters (ㅋㅋ) show too. Names copied from a Mac, which store Korean as separate letters, show the same. Thanks to the player who asked.
- **SD cards and other storage on Android (experimental).** The music picker used to stop at the phone's own storage. Go up past its top to see a list of every storage: the phone's own, and each SD card or USB drive. We have not been able to test this on a phone with an SD card yet; please tell us whether it works on yours.

Changed:

- **Moving through our menus plays the title screen's cursor sound** (the music picker, Options and Controls), instead of the confirm click on every move. Confirming still clicks.

Your settings and high scores carry over. The Quest and Android APKs install over 1.2 (same signing key).

## 1.2.0 (2026-12-10): Japanese names

Downloads (same as 1.1, new version numbers):

- **Windows, monitor and PC VR**: `Ultimate-Vib-Ribbon-Windows-1.2.0.zip`
- **Meta Quest 3**: `Vib-Ribbon-VR-Quest-1.2.0.zip`
- **Android phones and tablets**, **experimental, feedback welcome**: `Vib-Ribbon-Android-1.2.0-experimental.zip`

New:

- **Japanese file and folder names in your own music.** They used to show as `????`. Katakana now show in the Japanese font from your own disc (the one the original's Japanese text uses), hiragana as the matching katakana (that font has no hiragana), and kanji as lines drawn from KanjiVG's stroke data (6,702 kanji, built into the game). Japanese punctuation and full-width letters show too. Thanks to the player who reported it.

Changed:

- Long dashes, minus signs, the wave dash (〜) and curly apostrophes (’) in names show as - and ' instead of ?.
- With SteamVR, the refresh rate option shows the rate set in Steam's settings, since SteamVR does not let games change it.
- Early Steam Frame work: the Quest APK starts on the Frame and uses the Frame's own controllers. The Frame is not supported yet; a proper version comes later.

Your settings and high scores carry over. The Quest and Android APKs install over 1.1 (same signing key).

## 1.1.0 (2026-12-07): your own controls

Downloads (same as 1.0, new version numbers):

- **Windows, monitor and PC VR**: `Ultimate-Vib-Ribbon-Windows-1.1.0.zip`
- **Meta Quest 3**: `Vib-Ribbon-VR-Quest-1.1.0.zip`
- **Android phones and tablets**, **experimental, feedback welcome**: `Vib-Ribbon-Android-1.1.0-experimental.zip`

New:

- **Options > Controls**: give any action any button, separately for the gamepad, the keyboard and the VR controllers (on PC VR and the Quest), in songs and in the menus. Confirm then a button sets it, Right then a button adds a second (up to four), Left removes the last. Taking a button that was another action's only one swaps the two, so nothing is ever left without a button. Reset to defaults asks first. On a phone, block, pit, loop and wave can be moved between the four touch buttons.

Changed:

- Touch controllers: the right stick no longer changes the scroll speed when flicked sideways; give Scroll speed + and - buttons in Options > Controls if you want them.
- Change disc now sits just above Resume in the options.

Your settings and high scores carry over. The Quest and Android APKs install over 1.0 (same signing key).

## 1.0.0 (2026-11-22): first release

Downloads:

- **Windows, monitor and PC VR** (`Ultimate-Vib-Ribbon-Windows-1.0.0.zip`, portable): `Vib-Ribbon Launcher.exe` starts either the VR version (PC VR through OpenXR: Meta Quest Link, Virtual Desktop or SteamVR) or the flat monitor version, with display settings and the controls shown.
- **Meta Quest 3** (`Vib-Ribbon-VR-Quest-1.0.0.zip`: the APK to sideload, with QUEST.txt): the standalone VR version.
- **Android phones and tablets** (`Vib-Ribbon-Android-1.0.0-experimental.zip`: the APK, with ANDROID.txt), **experimental, feedback welcome**: the flat version with on-screen buttons (obstacle shapes or the PlayStation buttons) or a gamepad, sideways only. The disc image is imported in the game by picking the folder that holds it. It has been tried on few devices so far: please report what phone or tablet you used and what worked or did not.

All versions need your own copy of the PAL disc (SCES-02873) as a disc image (a .cue and its .bin files); nothing of the game is included.

Highlights:

- An in-game options menu on every screen (Start on a gamepad, P or Tab on the keyboard), with the camera moved by the analog sticks everywhere.
- Camera beside Vibri (the default on Windows and in VR) or the original's; Original look restores the original's settings.
- Difficulty Easy, Normal, Hard and Extreme (an obstacle on nearly every beat) for the disc's songs and your own music, **experimental, feedback welcome** (Normal is the original's courses exactly; high scores kept at Normal).
- Scroll speed changed mid-song with L2/R2 (Page Up/Page Down on the keyboard).
- Exit on the title menu.
- Your own music on the Quest from its Music folder; on a phone, the disc imported by picking its folder.
- On the Quest, a clear message instead of a black screen when the disc image is missing.
