#!/bin/bash
set -e
export PATH="$PWD/toolchain/usr/bin:$PATH"
export M=JUCE-7.0.12/modules
export CXX=x86_64-w64-mingw32-g++-posix
compile_module(){
 name=$(basename "$1" .cpp)
 if [[ ! -f $name.o || $1 -nt $name.o || src/config.h -nt $name.o ]]; then
 $CXX -std=c++17 -fpermissive -D_WIN32_WINNT=0x0A00 -O1 -Wa,-mbig-obj -I$M -I$M/juce_audio_processors/format_types/VST3_SDK -include src/config.h -c "$1" -o "$name.o" 2>"$name.log" || { head -20 "$name.log"; return 1; }
 fi
}
export -f compile_module
for m in gui_basics graphics audio_processors gui_extra core audio_basics data_structures events; do echo $M/juce_$m/juce_$m.cpp; done >modules
echo $M/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp >>modules
cat modules | xargs -P4 -n1 bash -c 'compile_module "$0"'
compile_module src/Onyx.cpp
x86_64-w64-mingw32-windres --preprocessor=x86_64-w64-mingw32-gcc-posix --preprocessor-arg=-E --preprocessor-arg=-xc -i src/version.rc -O coff -o version.o
$CXX -shared -static -s -o OnyxPrismaSaturationTape1.vst3 *.o -lwinmm -lwininet -lole32 -loleaut32 -luuid -lgdi32 -lcomdlg32 -lcomctl32 -lshlwapi -lversion -limm32 -ldwmapi -lws2_32 -lrpcrt4 -lwinhttp -lwindowscodecs -ldwrite -ld2d1 -ld3d11 -ldxgi -ldxguid -lpropsys -lsetupapi -lbcrypt
