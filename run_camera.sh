#!/bin/bash

# Compile the camera program
echo "Compiling camera.cpp..."
export PKG_CONFIG_PATH=/usr/lib/x86_64-linux-gnu/pkgconfig
g++ camera.cpp -o camera `pkg-config --cflags opencv4` -lopencv_core -lopencv_imgproc -lopencv_highgui -lopencv_imgcodecs -lopencv_videoio

# Check if compilation was successful
if [ $? -eq 0 ]; then
    echo "Compilation successful!"
    echo "Starting camera application... (Press 'q' to quit)"
    ./camera
else
    echo "Compilation failed!"
    exit 1
fi
