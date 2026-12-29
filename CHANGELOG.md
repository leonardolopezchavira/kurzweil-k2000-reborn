# Changelog

## Unreleased

- Settings has a choice of color: black, as before, or indigo, as on the K2VX. It is remembered, for the app and the plugin alike.
- The app has a new icon: K2, 00 in a green square, and REBORN in amber on black polished aluminum with circuit board traces, after the K2VX's lettering.

## 1.2.0

- Settings has a button for each setup ROM of OS v3.87C in the ROM folder: K2VX v5.00, v1.0, v1.2TS and v6.0. Each has its own
  memory. The memory that version 1.1.0 or older saved for v3.87C goes to the setup ROM that version used.
- In this fork, the v3.87C memory of version 1.1.0 goes to setup ROM v1.2TS, which that version always used.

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
