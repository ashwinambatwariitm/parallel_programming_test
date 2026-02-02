#!/bin/bash

echo "=========================================="
echo "Compiling Pthread Pipeline Version"
echo "=========================================="

# Check if SAVEOUTPUT flag is passed
SAVE_FLAG=""
if [ "$1" == "save" ]; then
    SAVE_FLAG="-DSAVEOUTPUT"
    echo "Mode: WITH MP4 output saving"
else
    echo "Mode: Display only (no saving)"
    echo "To enable output saving: ./compile_pthread.sh save"
fi
echo ""

g++ -std=c++17 road_anomaly_yolov8_pi_pthread.cpp -o road_anomaly_pthread \
    $SAVE_FLAG \
    -I/usr/include/opencv4 \
    -I/usr/local/include/onnxruntime \
    -L/usr/lib/x86_64-linux-gnu \
    -L/usr/lib/aarch64-linux-gnu \
    -L/usr/local/lib \
    -lopencv_core -lopencv_imgproc -lopencv_highgui -lopencv_videoio -lopencv_imgcodecs \
    -lonnxruntime \
    -pthread \
    -O3 \
    2>&1

if [ $? -eq 0 ]; then
    echo ""
    echo "✅ Compilation successful!"
    echo ""
    echo "Usage:"
    echo "  export LD_LIBRARY_PATH=/usr/local/lib:\$LD_LIBRARY_PATH"
    echo "  ./road_anomaly_pthread <model.onnx> <video.mp4>"
    echo ""
    echo "Example:"
    echo "  ./road_anomaly_pthread \\"
    echo "    /home/ambatwar/Desktop/IITM_SYSTEMCOMMAND/ARM/training_result/rdd2022_yolov8-20260126T122318Z-3-001/rdd2022_yolov8/yolov8n_gpu2/weights/best.onnx \\"
    echo "    /home/ambatwar/Desktop/IITM_SYSTEMCOMMAND/ARM/input/mixkit-potholes-in-a-rural-road-25208-hd-ready.mp4"
else
    echo ""
    echo "❌ Compilation failed!"
    exit 1
fi
