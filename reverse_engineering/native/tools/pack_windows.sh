#!/bin/bash
# pack_windows.sh: puts the Windows build in one folder, build/win/Battlezone PSP,
# with its launchers, libraries and licence texts. The program in it holds code
# made from the game, so the folder is for your own use.
set -e
cd "$(dirname "$0")/../../../build"
D="win/Battlezone PSP"; B=win/native/bin; PK=PortableKit
[ ! -e "$D" ] || { echo "build/$D is already there. Move or delete it first (your saves are in player1 and player2)."; exit 1; }
mkdir -p "$D/disc" "$D/licenses"
cp $B/{SDL3,avcodec-61,avutil-59,swresample-5}.dll "$D/"
x86_64-w64-mingw32-strip -o "$D/BattlezoneNative.exe" $B/BattlezoneNative.exe
cp ../reverse_engineering/native/windows/* "$D/"
printf 'Put your disc image (the .iso file) in this folder.\r\n' > "$D/disc/Put your .iso here.txt"
cp $B/FFmpeg-* "$D/licenses/"
cp $PK/LICENSE "$D/licenses/PortableKit-LICENSE.txt"
cp win/SDL/LICENSE.txt "$D/licenses/SDL3-LICENSE.txt"
cp $PK/third_party/imgui/LICENSE.txt "$D/licenses/DearImGui-LICENSE.txt"
cp $PK/third_party/xxhash/LICENSE* "$D/licenses/xxHash-LICENSE.txt"
cp $PK/third_party/tiny_aes/*LICENSE* "$D/licenses/tiny-AES-c-UNLICENSE.txt"
cp /usr/share/doc/gcc-mingw-w64-base/copyright "$D/licenses/GCC-runtime-copyright.txt"
echo "Ready: build/$D"
