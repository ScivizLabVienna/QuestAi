#!/bin/sh
set -eu
mkdir -p build
cpp=android/app/src/main/cpp
cc -std=c11 -O2 -Icore -c core/artist.c -o build/renderer-core.o
for piece in tide lattice; do
    style=0
    if [ "$piece" = lattice ]; then style=1; fi
    c++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$cpp" -Icore -Imodels \
        "-DART_MODEL=\"$piece.h\"" -DART_STYLE=$style tests/gl_check.cpp \
        "$cpp/artwork_host.cpp" build/renderer-core.o -l:libGLESv2.so.2 -l:libEGL.so.1 -o build/gl-check
    if [ "${PREVIEW_VIDEO:-0}" = 1 ]; then
        EGL_PLATFORM=surfaceless build/gl-check "build/$piece.ppm" build/frame.rgba build/voice.f32
        ffmpeg -y -hide_banner -loglevel error -f rawvideo -pix_fmt rgba -s 960x720 -r 30 -i build/frame.rgba \
            -f f32le -ar 48000 -ac 1 -i build/voice.f32 -vf 'vflip,fade=t=out:st=9.6:d=0.4' \
            -af 'volume=9,afade=t=out:st=9.6:d=0.4' -c:v libx264 -preset fast -crf 16 -pix_fmt yuv420p \
            -c:a aac -b:a 160k -movflags +faststart "build/$piece.mp4"
        rm -f build/frame.rgba build/voice.f32
    else
        EGL_PLATFORM=surfaceless build/gl-check "build/$piece.ppm"
    fi
done
