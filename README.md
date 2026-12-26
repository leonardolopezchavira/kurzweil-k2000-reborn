# K2000 Reborn

![The panel](docs/panel.png)

An emulator of the Kurzweil K2000 that runs its original operating system (v3.87C or v1.0C) and the original firmware of
its effects unit: a standalone app and a VST3 for Windows and Linux. It has 64 MB of sample RAM and reads K2000 files,
floppy, hard disk and CD images. How to use it: [guide](docs/guide.md).

ROMs are not included. `python tools/get_roms.py <folder with your ROM dumps>` copies the files it needs to `roms/`:
engine and setup ROMs, the display font, the eight sample ROMs and the effects unit's ROM.

Build and test (Windows; on Linux use `-G Ninja -DCMAKE_BUILD_TYPE=Release`):

    cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64
    cmake --build build-msvc --config Release
    build-msvc\Release\k2_tests.exe
    python tests/check_k2emu.py build-msvc/Release/k2emu.exe roms k2.nv
    python tests/check_programs.py build-msvc/Release/k2emu.exe roms k2.nv

The last two need a saved memory file, made below. The last one plays all 199 programs.

## The app and the VST3

    cmake -S . -B build-app -G "Visual Studio 17 2022" -A x64 -DK2_BUILD_APP=ON -DK2_ASIO_SDK_DIR=<ASIO SDK folder>
    cmake --build build-app --config Release

JUCE 8.0.16 is downloaded, or taken from `-DFETCHCONTENT_SOURCE_DIR_JUCE=<folder>`. Without the ASIO SDK the app has the
Windows audio drivers only. Both programs are then in `build-app/app/K2000Reborn_artefacts/Release`. On the first start,
press Settings and choose the folder with your ROM files; their names don't matter. The first start takes some seconds.

## Disks

Below the keyboard are the K2000's three drives. Click one to open an image, make an empty one, or eject; or drop files on
the window. Then load on the K2000's own Disk page.

- Floppy: images of 720K or 1.44M.
- SCSI 0 and SCSI 1: hard disk images, `.iso`, or `.cue` with its `.bin`.
- Loose files (`.KRZ`, `.K25`, `.K26`, `.MID`, `.WAV`, `.AIF`) and folders become a read-only disk at SCSI 1.

What the K2000 saves goes straight into the image file. An image that is write-protected, or open in another program, is
read only. Your samples are saved with the DAW's project, unlike on the real K2000; of the disks only their paths are.
OS v1.0C can hang when a disk is taken out while it loads, or can't be read: Settings, Restart machine.

## The OS versions

The ROM files of one version are enough. v1.0C needs its two engine ROMs (`eng_hi`, `eng_lo`); v3.87C needs its own
(`eng387_hi`, `eng387_lo`) and the setup ROMs (`su_hi`, `su_lo`). Both need the font, the effects ROM and the sample ROMs.
With both versions in the folder v3.87C runs first, and Settings switches between them; each has its own memory. A project opens with the version it was saved with.

## Installing

Install the VST3 by copying the folder `K2000 Reborn.vst3` to `C:\Program Files\Common Files\VST3` (needs an
administrator). Settings and the app's memory are in `%APPDATA%\K2000 Reborn` (Linux:
`~/.config/K2000 Reborn`); a plugin's memory is in its DAW project.

The checks: `build-app\...\k2_app_tests.exe app_`. `speed` instead of `app_` measures the plugin (a minute, on a quiet
computer).

Releases: `tools/dist.ps1` on Windows, `tools/dist.sh` on Linux.

## k2emu, without a window

Try it: `build-msvc\Release\k2emu.exe --run 3000 --press enter --run 45000 --screen` goes from blank memory to the
program page. Add `--ram-out k2.nv` to keep the memory (files from before the effects unit have to be made again), then
hear the vibes program:

    build-msvc\Release\k2emu.exe --ram-in k2.nv --run 3000 --midi C054 --run 1000 --wav vibes.wav --midi 903C64 --run 2000 --midi 803C40 --run 3000

`k2emu` alone lists its options.

The panel's lettering is Nimbus Sans Narrow, copyright (URW)++ Design & Development, AGPLv3 with a font exception.

Licence: AGPLv3. Not affiliated with Kurzweil or Young Chang.
