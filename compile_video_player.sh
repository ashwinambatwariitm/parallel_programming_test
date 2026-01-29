#!/bin/bash

# Compile the video player program
echo "Compiling video_player.cpp..."
export PKG_CONFIG_PATH=/usr/lib/x86_64-linux-gnu/pkgconfig
g++ video_player.cpp -o video_player `pkg-config --cflags opencv4` -lopencv_core -lopencv_imgproc -lopencv_highgui -lopencv_imgcodecs -lopencv_videoio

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
