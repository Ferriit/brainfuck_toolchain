#!/usr/bin/env bash

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 <input.bf> <output>"
    exit 1
fi

fbfc -nl -stub examples/sdl_stub/stub.s "$1" -o "$2"
if [[ $? -ne 0 ]]; then
    exit 1
fi

gcc "$2.o" examples/sdl_stub/stub.c -o "$2" -no-pie $(sdl2-config --cflags --libs) -lm
