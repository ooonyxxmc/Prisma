M=JUCE-7.0.12/modules
g++ -std=c++17 -O1 -Ilinux/usr/include -Ilinux/usr/include/freetype2 -I$M -include src/config.h src/preview.cpp $(ls linux/juce*.o |grep -v client) -l:libfreetype.so.6 -ldl -pthread -o preview && ./preview
