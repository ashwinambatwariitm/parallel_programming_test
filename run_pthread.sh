#!/bin/bash

# Set library path
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH

# Model and video paths
MODEL="/home/ambatwar/Desktop/IITM_SYSTEMCOMMAND/ARM/training_result/rdd2022_yolov8-20260126T122318Z-3-001/rdd2022_yolov8/yolov8n_gpu2/weights/best.onnx"
VIDEO="/home/ambatwar/Desktop/IITM_SYSTEMCOMMAND/ARM/input/mixkit-potholes-in-a-rural-road-25208-hd-ready.mp4"

echo "=========================================="
echo "Running Pthread Pipeline Detector"
echo "=========================================="
echo "Model: $MODEL"
echo "Video: $VIDEO"
echo "=========================================="
echo ""

./road_anomaly_pthread "$MODEL" "$VIDEO"
