# Changelog

## Not released yet

- macOS: while the standalone app is open, it has a MIDI input and output of its own, "K2000 Reborn". An editor on the same
  Mac connects to them without a MIDI interface. The answers to the editor don't go to the MIDI output of the Options button.

## 1.1.0

- macOS 11 or later on Apple Silicon: the standalone app and the VST3.
- The factory sounds of setup ROM v6.0 (Acoustic Piano, Stage Piano, ...) with OS v3.87C. With both setup ROMs in the
  folder, Settings switches between them; each has its own memory.
- The Orchestral and Contemporary sound ROM options, with setup ROM K2VX v5 and OS v3.87C: 400 more programs, 600 to 999.
  They are one more choice in Settings, with its own memory.
- Samples played backwards from above their end sound; a few keys of three drum programs of setup ROM v6.0 need it.
- ROM dumps read as a larger chip, with the contents repeated or behind empty space, are recognized.
- A folder dropped on the window may hold the hidden files that macOS leaves in folders; they are passed over.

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
