# Changelog

## Unreleased

- Settings has a choice of color: black, as before, or indigo, as on the K2VX. It is remembered, for the app and the plugin alike.
- The macOS archive leaves out macOS's own file metadata, which some unzip programs left inside the app and the VST3, breaking
  their signatures.
- Who used version 1.2.0 without choosing a setup ROM stays with the one it used, and its memory. Version 1.2.1 went to v1.2TS.
- The v3.87C memory of version 1.1.0 and older, in a file or a DAW project, goes to the setup ROM that version used again: K2VX
  v5.00 if it is there, else v1.0, else v1.2TS. One that 1.2.1 already gave to v1.2TS in the standalone app stays there.
- Setup ROMs v1.2TS and K2000 + ROM can be in the ROM folder together: K2000 + ROM is used, and their halves are not mixed.
- The guide tells about the K2000 + ROM files. The Windows build from GitHub contains the guide.

## 1.2.1

- Setup ROM v1.2TS (the original K2000 base bank, programs 1–199 including 127 `Touch Down`) is used by default when its
  pair is in the ROM folder. If v1.2TS is not there, K2VX v5.00 is used, then v1.0, then v6.0. Each Setup keeps its own
  memory and factory memory, so switching does not mix presets or samples. The one v3.87C memory of version 1.1.0 and
  older goes to v1.2TS when present, else the first setup ROM in that order.
- Verified the K2VX v5.00 banks with RM-1 Orchestral and RM-2 Contemporary fitted: base 1–199, VX 600–799, Contemporary
  800–899 and Orchestral 900–999 all sound.
- With K2VX v5.00 selected, K2VP presets (`K2VPBASE.KRZ`) load through Disk mode into user bank 200–398; all 199 VP
  programs were checked and sound.

## 1.2.0

- Settings has a button for each setup ROM of OS v3.87C in the ROM folder: K2VX v5.00, v1.0, v1.2TS and v6.0. Each has its own
  memory. The memory that version 1.1.0 or older saved for v3.87C goes to the setup ROM that version used.

From the fork by leonardolopezchavira:

- It builds on macOS 11 or later: the standalone app and the VST3 (`tools/dist-mac.sh` makes the Apple Silicon archive).
- Setup ROM v6.0 is recognized (Acoustic Piano, Stage Piano, ...).
- Samples played backwards from above their end sound; a few keys of three drum programs of setup ROM v6.0 need it.
- ROM dumps read as a larger chip, with the contents repeated or behind empty space, are recognized.
- A folder dropped on the window may hold the hidden files that macOS leaves in folders; they are passed over.

## 1.1.0

- The panel's **Keyboard** button hides the keys, sliders, wheels and pedals; the choice is remembered.
- The mouse wheel goes the way of the program list: down for the next program, up for the one before.
- Optional RM-1 Orchestral and RM-2 Contemporary sample ROMs: the four 2 MB chips of each module are recognized by
  content and played at the bank positions the OS uses (see the guide). The Setup ROM versions with the Orchestral and
  Contemporary programs (v1.0 and K2VX v5.00) are recognized too. Without the expansion chips, base programs still work
  normally; expanded layers are silent.

## 1.0.0

The first release: a standalone app and a VST3 for Windows and Linux.

- Runs the K2000's own operating system, v3.87C or v1.0C, and the firmware of its effects unit, from your ROM files. One
  version's files are enough; with both, Settings switches.
- 24 voices, all 31 algorithms, effects, sequencer, MIDI in and out, the DAW's clock.
- The front panel with its display, five octaves of keys, wheels, pressure and pedals, lettered
  like the original. The display can be light or dark.
- A level boost for the mix, up to 18 dB, that holds the peaks below full scale.
- A floppy and two SCSI drives: floppy, hard disk and CD images, and loose K2000, MIDI, WAV and AIFF files.
- 64 MB of sample RAM. Samples are saved with the DAW's project.
- Five stereo outputs: the mix, and the output pairs A to D.
