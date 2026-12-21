set -e
mkdir -p linux
export M=JUCE-7.0.12/modules
export FLAGS="-std=c++17 -fPIC -O2 -Ilinux/usr/include -Ilinux/usr/include/freetype2 -I$M -I$M/juce_audio_processors/format_types/VST3_SDK -include src/config.h"
cat modules | xargs -P4 -n1 bash -c 'n=linux/$(basename "$0" .cpp); test -f $n.o || g++ $FLAGS -c "$0" -o "$n.o" 2>"$n.log"'
g++ $FLAGS -c src/Onyx.cpp -o linux/Onyx.o
g++ -shared -Wl,--version-script=exports.map -Wl,-Bsymbolic-functions -s -o linux/OnyxPrismaSaturationTape1.so linux/*.o -l:libfreetype.so.6 -ldl -pthread -Wl,--no-undefined
