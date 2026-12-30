# K2000 Reborn for macOS

This repository is a fork of [K2000 Reborn](https://github.com/rommix0/kurzweil-k2000-reborn), an emulator of the Kurzweil K2000 synthesizer. This fork supplies a version for Mac computers with Apple Silicon.

This fork contains all the changes of the initial project up to version 1.2.1. Version 1.2.1 of the initial project also contains the changes that started in this fork: the macOS build, setup ROM v6.0, the larger ROM files, the correction for samples in reverse and the indigo panel.

This README tells you only about the changes in this fork. For all other information, refer to the [README of the initial project](https://github.com/rommix0/kurzweil-k2000-reborn#readme) and to the [guide](docs/guide.md).

![The Settings page shows the five versions that you can select](docs/settings-mac.png)

## Changes in this fork

### macOS

- The standalone app, the VST3 and the Audio Unit operate on a Mac with Apple Silicon (M1 or newer). macOS 11 or newer is necessary.
- The sound calculations give the same results on macOS as on Linux. We compared a sound file from the two systems, and the files were identical.
- To do a right-click on the panel, you can hold the Control key and click.
- The app keeps its memory and samples in `~/Library/Application Support/K2000 Reborn`.
- You can drop a folder on the window. The app ignores the hidden files that macOS puts in folders.

### Factory sounds of setup ROM v6.0

- OS v3.87C can use setup ROM v6.0. The first programs of this ROM are Acoustic Piano and Stage Piano.
- To use these sounds, click **v6.0** on the **Settings** page.

### Orchestral and Contemporary sounds

- OS v3.87C can use the Orchestral and Contemporary sound ROMs. Setup ROM K2VX v5 is also necessary.
- These ROMs add 400 programs. Their numbers are 600 thru 999. Programs 1 thru 199 are the programs of setup ROM v6.0.
- To use these sounds, click **VP + ROM** on the **Settings** page. This is the button for setup ROM K2VX v5.00.

Each version on the **Settings** page has a different memory. If you change the version, the app keeps the data of the other versions.

### Color of the panel

- The panel can be black or indigo. The indigo panel looks like the Kurzweil K2VX.
- To change the color, click **Settings**. Then click **Black** or **Indigo**. The app and the plug-ins use the same color.

![The indigo panel](docs/panel-indigo.png)

### Icon

- The app has a new icon. It looks like the letters on the Kurzweil K2VX.

### Names of the buttons

The names of some buttons on the **Settings** page are different in each version:

| Version 1.1.0 | Version 1.2.0 | Version 1.2.1 and newer |
|---|---|---|
| OS v3.87C | v1.2TS | K2000 + ROM |
| v3.87C, setup 6.0 | v6.0 | v6.0 |
| v3.87C, Orch. + Contemp. | K2VX v5.00 | VP + ROM |

- The **K2000 + ROM** button operates with setup ROM v1.2TS. It also operates with a setup ROM that has the programs 600 thru 999 in addition. The [guide](docs/guide.md#1-rom-files) tells you how to make this setup ROM from your ROM files.

### Memory from version 1.1.0 of this fork

- The app finds the memory and the samples of version 1.1.0 and uses them with the correct button. This is also true for the projects of your DAW.

### ROM files

- The app finds the new ROM files in your ROM folder. It identifies a file by its contents, not by its name.
- Some ROM files are larger than the ROM. They contain empty space or more than one copy of the data. The app can use these files.

### Corrections of the sound

- Stereo samples play on the two sides. Before version 1.2.2, you heard only the left side.
- Portamento is in tune. Before version 1.2.2, some programs played an incorrect second note during the glide, for example program 40 (JR's Lead).
- The highest treble of the samples is almost the same as on a real K2000. Before version 1.2.2, it was too bright.
- The K2000 can play a sample in reverse from a point after the end of the sample. The initial program made no sound for these samples. Now you can hear them. Three drum programs of setup ROM v6.0 use this function on some keys.

## Installation on a Mac

**The ROM files are not included.** You must have the ROM files of a K2000. The [guide](docs/guide.md#1-rom-files) gives a list of the files.

Apple did not notarize this app. Thus, macOS stops the app until you do step 3.

1. Download the ZIP file for macOS from the [Releases page](https://github.com/leonardolopezchavira/kurzweil-k2000-reborn/releases).
2. Double-click the ZIP file. A folder with the app, the VST3 and the Audio Unit appears.
3. Remove the macOS block from the folder:
   1. Open **Terminal**.
   2. Type `xattr -dr com.apple.quarantine ` with a space at the end.
   3. Drag the folder onto the Terminal window.
   4. Push the Return key.
4. To use the standalone app, drag **K2000 Reborn.app** to the **Applications** folder. Then double-click it.
5. To use the VST3, copy **K2000 Reborn.vst3** to `~/Library/Audio/Plug-Ins/VST3`. Then scan for plug-ins in your DAW.
6. To use the Audio Unit, for example in Logic Pro or GarageBand, copy **K2000 Reborn.component** to `~/Library/Audio/Plug-Ins/Components`. Then start your DAW again.
7. Click **Settings**. Then click **Choose the ROM folder** and select the folder that contains your ROM files.

If macOS asks for access to the folder with your ROM files or disk images, click **Allow**.

## Build the app on a Mac

CMake and the Xcode command line tools are necessary. To install the command line tools, type `xcode-select --install` in Terminal.

To build the app and the plug-ins, type these commands:

```sh
cmake -S . -B build-app -DCMAKE_BUILD_TYPE=Release -DK2_BUILD_APP=ON
cmake --build build-app --parallel
```

CMake puts the app and the plug-ins in `build-app/app/K2000Reborn_artefacts/Release`. macOS does not stop an app that you build on your Mac.

To make the ZIP file for a release, type `tools/dist-mac.sh`.

## Tests

- We used the app on a MacBook Air (M1) with a MIDI keyboard.
- We used the VST3 in Ableton Live 12 Suite.
- We loaded files from two SCSI disk images.
- We compared some of the programs with a real K2000 that has OS v3.87.
- We used OS v3.87C and OS v1.0C on the Mac. The programs had the correct sound.

## License

The license is [AGPLv3](LICENSE), the same as for the initial project. This project has no connection with Kurzweil or Young Chang.
