# K2000 Reborn: guide

![The panel](panel.png)

## 1. ROM files

K2000 Reborn runs the original software of the Kurzweil K2000. None of it is included: you need dumps of your K2000's
ROMs, in one folder (or one level below it). Their names don't matter; they are known by their content. In all:

- the engine ROMs, two files of 512 KB for each OS version: v3.87C, v1.0C, or both;
- the setup ROMs, two files of 128 KB;
- the display's font, 1 KB, and the effects unit's ROM, 64 KB;
- the eight sample ROMs, 1 MB each.

Unpack .zip files first.

## 2. First start

Press **Settings**, then **Choose the ROM folder**. A message names what is missing. The very first start sets up the
memory and takes some seconds.

The VST3: copy the folder `K2000 Reborn.vst3` to `C:\Program Files\Common Files\VST3` (Linux: `~/.vst3`) and let your DAW
scan for plugins. In the standalone app, choose your sound card and MIDI inputs with the **Options** button at the top.

## 3. The panel

- Click buttons, drag sliders and wheels. Keys play louder toward their lower end.
- A right click presses a button together with its neighbour, as two fingers do on the real one: arrows, Chan/Bank, plus
  and minus, soft buttons 1+2, 3+4, 5+6. On a foot switch it holds the pedal.
- The mouse wheel over the display or the big wheel turns the Alpha Wheel.
- Drag a corner to change the size.

The volume starts at 80 %: fully up, the loudest passages go over full scale.

## 4. OS versions

v3.87C is used when its ROMs are there, else v1.0C. Settings switches between them. Each has its own memory with its own
programs, and both are kept. A DAW project opens with the version it was saved with.

## 5. Disks and files

The three drives are below the keyboard. Click one to open an image, make an empty one or eject.

- **Floppy**: images of 720K and 1.44M.
- **SCSI 0, SCSI 1**: hard disk images, CDs as `.iso` or as `.cue` with `.bin`.
- **Loose files**: drop `.KRZ`, `.K25`, `.K26`, `.MID`, `.WAV` or `.AIF` files, or a folder of them, on the window. They
  become a read-only disk at SCSI 1. Names are shortened to the 8 letters the K2000 knows.

To load (v3.87C):

1. Press **Disk**.
2. Turn the wheel until **CurrentDisk** shows the drive: Floppy, SCSI 0 or SCSI 1.
3. Press the soft button **Load**, choose a file with the wheel, press **OK**.
4. Choose the bank, for example 200...299, press **OK**, then **Append** or **Fill**.
5. Press **Program** and go to the bank: 2, 0, 0, Enter.

To save, put in a disk of your own (**New floppy** or **New hard disk** make formatted ones) and press **Save**. What the
K2000 writes goes straight into the image file, so keep copies of images you care about. A disk can't be taken out while the K2000 writes on it. An image that is
write-protected, or open in another program or another K2000 Reborn, is read only.

## 6. What is saved where

- **DAW project**: the K2000's memory, your samples, the panel's controls, and the paths of the disks. If a disk has
  moved, a message names it, and the project remembers it.
- **Standalone app**: the memory and samples in `%APPDATA%\K2000 Reborn` (Linux: `~/.config/K2000 Reborn`), every minute
  and on closing.

## 7. What differs from a real K2000

- Samples survive switching off. On the real one only the programs do.
- 64 MB of sample RAM and the P/RAM option are always fitted. There is no sampling input.
- Macintosh disks and the K2500's own features are not supported.
- OS v1.0C hangs when a disk is taken out while it loads, or can't be read; this is in the original software. Settings,
  **Restart machine** starts it again. v3.87C shows an error instead.
