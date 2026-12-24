# K2000 Reborn

An emulator of the Kurzweil K2000 that runs its original operating system. Early work: the OS boots headless.

ROMs are not included. `python tools/get_roms.py <folder with your ROM dumps>` copies the files it needs to `roms/`.

Build and test (Windows; on Linux use `-G Ninja -DCMAKE_BUILD_TYPE=Release`):

    cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64
    cmake --build build-msvc --config Release
    build-msvc\Release\k2_tests.exe

Licence: AGPLv3. Not affiliated with Kurzweil or Young Chang.
