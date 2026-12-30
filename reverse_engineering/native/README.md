# Battlezone PSP as a native program

Turns the program on your own Battlezone disc into C++, and builds it for Linux or Windows. The game then runs as an ordinary desktop program, without a PSP emulator. It still plays from your disc image.

The recompiler and the PSP system layer are [PortableKit](https://github.com/TeamGDB/PortableKit) (MIT). This folder holds what Battlezone needs on top of it.

**No game files and no generated game code are in this repository.** The functions in `game/` are written by hand, but they follow what the game's own code does step by step. You need the USA release (ULUS-10156) as an `.iso` file, made from your own disc. The generated C++ and the finished program are made from the game's code, so keep both to yourself. Everything the steps below make goes into `build/`, which Git ignores.

## What is here

| Path | What it is |
| --- | --- |
| `CMakeLists.txt` | The build |
| `host/` | The game's identity and keys, its hooks, a network test, and the Windows log file |
| `game/` | Six of the game's functions rewritten by hand as C++: damage, combo hits, contact impulses, hovering, driving and the end of a nitro |
| `patches/` | Changes to PortableKit: ad hoc game mode and matching, network pacing, movie frames, and vector maths that gives the same bits on every system |
| `tools/`, `windows/` | The Windows toolchain, packing script, launchers and player's readme |
| `tests/` | Tests to run with your disc image |

## Build on Linux

You need a C++20 compiler, CMake 3.20 or newer, Ninja, Git and Python 3. For a window, sound and movies you also need SDL3, the Vulkan headers and loader, and `glslangValidator`. On Ubuntu 24.04 the last two are `libvulkan-dev` and `glslang-tools`; SDL3 has to be built from [its source](https://github.com/libsdl-org/SDL) (release 3.2.28 was used here).

Run everything from the top of this repository.

1. Get PortableKit and patch it:

   ```bash
   git clone https://github.com/TeamGDB/PortableKit build/PortableKit
   git -C build/PortableKit checkout 33800c4060c53f3233e08f8ab2cc4590a0872063
   git -C build/PortableKit apply "$PWD"/reverse_engineering/native/patches/*.patch
   ```

2. Build the program without any game code, and the recompiler:

   ```bash
   cmake -S reverse_engineering/native -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSPRECOMP_GENERATED_OPT_LEVEL=1
   cmake --build build/native --target BattlezoneNative psp_recomp
   ```

   Look for `Vulkan renderer enabled` in what the first command prints. If it says `renderer disabled`, the build has no window: add `-DCMAKE_PREFIX_PATH=<where SDL3 is installed>`. FFmpeg is downloaded and built with it; `-DPORTABLEKIT_FFMPEG=system` uses your own.

3. Set the game up from your disc image. This checks that it is the right release and takes the executable out of it:

   ```bash
   export BZPSP_DATA_DIR="$PWD/build/play"
   build/native/bin/BattlezoneNative --install "/path/to/your disc.iso" --in-place
   ```

4. Turn the executable into C++, and build again. This is the slow part: about 140 large files.

   ```bash
   build/native/portablekit/psp_recomp build/play/EBOOT.ELF --auto build/corpus/generated 0x08804000
   python3 reverse_engineering/native/tools/hook_units.py build/corpus/generated
   cmake -S reverse_engineering/native -B build/native
   cmake --build build/native --target BattlezoneNative
   ```

5. Play, with `BZPSP_DATA_DIR` set as in step 3:

   ```bash
   build/native/bin/BattlezoneNative
   ```

   Esc opens the menu, with the keys and the network page. `windows/README.txt` lists the default keys and says how two PCs play together.

The disc image is only read. Leave it where it was in step 3. Saves are in `build/play/ms0`.

## Build for Windows

The Windows program is cross-compiled on Linux, or in WSL, with MinGW-w64 (`g++-mingw-w64-x86-64-posix` on Ubuntu). Do steps 1 to 4 above first: this build uses the same C++ from `build/corpus`.

1. Build SDL3 for Windows:

   ```bash
   T="$PWD/reverse_engineering/native/tools/mingw.cmake"; W="$PWD/build/win"
   git clone --branch release-3.2.28 --depth 1 https://github.com/libsdl-org/SDL "$W/SDL"
   cmake -S "$W/SDL" -B "$W/SDL-build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$T" -DCMAKE_BUILD_TYPE=Release -DSDL_TESTS=OFF -DCMAKE_INSTALL_PREFIX="$W/prefix"
   cmake --build "$W/SDL-build" --target install
   ```

2. Give it the Vulkan headers, and a link library for the `vulkan-1.dll` that comes with Windows graphics drivers:

   ```bash
   cp -r /usr/include/vulkan /usr/include/vk_video "$W/prefix/include/"
   { echo 'LIBRARY vulkan-1.dll'; echo 'EXPORTS'
     nm -D --defined-only /usr/lib/x86_64-linux-gnu/libvulkan.so.1 | awk '$3 ~ /^vk/ { sub(/@.*/, "", $3); print $3 }' | grep -vE 'Xlib|Xcb|Wayland'
     echo vkCreateWin32SurfaceKHR; echo vkGetPhysicalDeviceWin32PresentationSupportKHR; } > "$W/vulkan-1.def"
   x86_64-w64-mingw32-dlltool -d "$W/vulkan-1.def" -l "$W/prefix/lib/libvulkan-1.dll.a"
   ```

3. Build the game and put it in a folder with its launchers:

   ```bash
   cmake -S reverse_engineering/native -B "$W/native" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$T" -DCMAKE_BUILD_TYPE=Release \
     -DPORTABLEKIT_RELEASE=ON -DPSPRECOMP_GENERATED_OPT_LEVEL=1 -DSDL3_DIR="$W/prefix/lib/cmake/SDL3" \
     -DVulkan_INCLUDE_DIR="$W/prefix/include" -DVulkan_LIBRARY="$W/prefix/lib/libvulkan-1.dll.a"
   cmake --build "$W/native" --target BattlezoneNative
   reverse_engineering/native/tools/pack_windows.sh
   ```

Copy `build/win/Battlezone PSP` to the Windows PC and follow the `README.txt` in it. People who play together need builds from the same version of this folder, whichever system each of them uses.

## The rewritten functions

The program uses the functions in `game/` in place of the game's own. `BZPSP_ORIGINAL=all`, or a comma-separated list of their names, runs the game's own code instead. To add one:

1. Add `BZ_FUNCTION(address, name)` to `host/replaced_functions.inc`, or `BZ_POINT` for one that tests only stub.
2. Write it in `game/` as a coroutine. It calls the game's other functions with `co_await call(...)`.
3. Run `tools/hook_units.py` again, as after every fresh recompile, and build.
4. Add its inputs to `host/bz_replacement_test.cpp`. Keep the comparison on random inputs: it finds mistakes that the recorded traces miss.

## Tests

- `tests/repltest.sh build/native/bin/BattlezoneNative "/path/to/your disc.iso"`: each function in `game/` against the golden traces in `../port/golden`, and against the game's own code on 20,000 random inputs. No window.
- `tests/nettest.sh build/native/bin/BattlezoneNative "/path/to/your disc.iso"`: two copies on one machine go through the game's own lobby and lockstep code and must see the same inputs. No window.
- PortableKit's own tests, with those the patches add: `cmake -S build/PortableKit -B build/pk-tests -G Ninja && cmake --build build/pk-tests && ctest --test-dir build/pk-tests`.

## State

Seen working on Linux with software graphics: the opening movie, the menus, a single player match, and a multiplayer match between two copies that kept every tank in the same place for 7,703 steps. The Windows build did the same under Wine, for a shorter time, and has not been run on Windows itself yet.

Not tested: a real graphics card, a match played to its end, more than two people, two separate PCs, the internet, saving, and the tournament. It does not play with a real PSP or with PPSSPP.

From a clean checkout of this folder, only the Linux build without a window has been repeated: steps 1 to 4, and the tests above. The window and the Windows steps were last run before the folder moved here.
