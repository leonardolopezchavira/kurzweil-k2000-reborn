# K2000 Reborn

An emulator of the Kurzweil K2000 that runs its original operating system. Early work: the OS boots
and plays its programs into a WAV file, through the original firmware of its effects unit.

ROMs are not included. `python tools/get_roms.py <folder with your ROM dumps>` copies the files it needs to `roms/`:
engine and setup ROMs, the display font, the eight sample ROMs and the effects unit's ROM.

Build and test (Windows; on Linux use `-G Ninja -DCMAKE_BUILD_TYPE=Release`):

    cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64
    cmake --build build-msvc --config Release
    build-msvc\Release\k2_tests.exe
    python tests/check_k2emu.py build-msvc/Release/k2emu.exe roms k2.nv
    python tests/check_programs.py build-msvc/Release/k2emu.exe roms k2.nv

The last two need a saved memory file, made below. The last one plays all 199 programs.

Try it: `build-msvc\Release\k2emu.exe --run 3000 --press enter --run 45000 --screen` goes from blank memory to the
program page. Add `--ram-out k2.nv` to keep the memory (files from before the effects unit have to be made again), then
hear the vibes program:

    build-msvc\Release\k2emu.exe --ram-in k2.nv --run 3000 --midi C054 --run 1000 --wav vibes.wav --midi 903C64 --run 2000 --midi 803C40 --run 3000

`k2emu` alone lists its options.

Licence: AGPLv3. Not affiliated with Kurzweil or Young Chang.
