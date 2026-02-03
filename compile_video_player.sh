#!/bin/bash

# Compile the video player program
export PKG_CONFIG_PATH=/usr/lib/x86_64-linux-gnu/pkgconfig

echo "Compiling video_player.cpp..."
g++ video_player.cpp -o video_player `pkg-config --cflags --libs opencv4`

echo "Compiling video_player_llm.cpp..."
g++ video_player_llm.cpp -o video_player_llm `pkg-config --cflags --libs opencv4`

# Check if compilation was successful
if [ $? -eq 0 ]; then
    echo "Compilation successful!"
    echo ""
    echo "Usage: ./video_player <path_to_video.mp4>"
    echo "Controls:"
    echo "  - Press 'q' or ESC to quit"
    echo "  - Press SPACE to pause/resume"
else
    echo "Compilation failed!"
    exit 1
fi
