# Road Anomaly Detection - C++ ONNX Runtime Implementation

Real-time road anomaly detection using YOLOv8n with ONNX Runtime for high-performance inference on CPU.

## Overview

This C++ application performs real-time detection of road anomalies including:
- Longitudinal cracks
- Transverse cracks
- Alligator cracks
- Other corruption
- Potholes

**Performance**: ~7-8 FPS on CPU with 1280x720 video input

## Prerequisites

### System Requirements
- Ubuntu/Linux (tested on Ubuntu)
- C++17 compatible compiler (g++ 7.0+)
- OpenCV 4.x
- ONNX Runtime 1.20.1+
- pthread library

### Required Libraries

1. **OpenCV 4.x**
   ```bash
   sudo apt-get update
   sudo apt-get install libopencv-dev
   ```

2. **ONNX Runtime 1.20.1** (manual installation required)

## Installation

### Step 1: Install ONNX Runtime

```bash
# Download ONNX Runtime
cd /tmp
wget https://github.com/microsoft/onnxruntime/releases/download/v1.20.1/onnxruntime-linux-x64-1.20.1.tgz

# Extract
tar -xzf onnxruntime-linux-x64-1.20.1.tgz

# Install headers and libraries
sudo cp -r onnxruntime-linux-x64-1.20.1/include/* /usr/local/include/
sudo cp onnxruntime-linux-x64-1.20.1/lib/*.so* /usr/local/lib/
sudo ldconfig
```

### Step 2: Verify Installation

```bash
# Check ONNX Runtime headers
ls /usr/local/include/onnxruntime*

# Check ONNX Runtime libraries
ls /usr/local/lib/libonnxruntime*
```

### Step 3: Prepare ONNX Model

The model must be exported with compatible ONNX opset (14):

```bash
# Activate your Python environment with ultralytics
source /path/to/your/.venv/bin/activate

# Run the model re-export script
python reexport_model_compatible.py
```

This will create a compatible ONNX model at:
```
/home/ambatwar/Desktop/IITM_SYSTEMCOMMAND/ARM/training_result/rdd2022_yolov8-20260126T122318Z-3-001/rdd2022_yolov8/yolov8n_gpu2/weights/best.onnx
```

## Configuration

Edit `road_anomaly_detector.cpp` to change:

```cpp
// Model path
const std::string MODEL_PATH = "/path/to/your/best.onnx";

// Video path (or set to "" for camera)
const std::string VIDEO_PATH = "/path/to/your/video.mp4";

// Detection parameters
const int INPUT_SIZE = 416;              // Model input size (must match training)
const float CONFIDENCE_THRESHOLD = 0.35f; // Adjust 0.25-0.5 for sensitivity
const float DOWNSCALE_FACTOR = 1.0f;     // Set to 1.0 for best accuracy, 0.75 for speed
const int CAMERA_ID = 0;                 // Camera device ID if using camera
```

## Compilation

### Option 1: Using the Compile Script

```bash
chmod +x compile_road_detector.sh
./compile_road_detector.sh
```

### Option 2: Manual Compilation

```bash
g++ -std=c++17 road_anomaly_detector.cpp -o road_anomaly_detector \
    -I/usr/include/opencv4 \
    -L/usr/lib/x86_64-linux-gnu \
    -lopencv_core -lopencv_imgproc -lopencv_highgui -lopencv_videoio -lopencv_imgcodecs \
    -I/usr/local/include/onnxruntime \
    -L/usr/local/lib \
    -lonnxruntime \
    -lpthread
```

## Running the Detector

### Option 1: Using the Run Script (Recommended)

```bash
chmod +x run_road_detector.sh
./run_road_detector.sh
```

### Option 2: Direct Execution

```bash
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH
./road_anomaly_detector
```

## Usage Controls

While the detector is running:

| Key | Action |
|-----|--------|
| **ESC** | Exit the application |
| **s** or **S** | Save current frame as JPEG |
| **SPACE** | Pause/Resume video playback |
| **q** | Quit |

## Output

### Real-time Display
- Bounding boxes around detected anomalies
- Class labels with confidence scores
- FPS counter
- Frame count and detection count
- Progress bar (for video files)

### Console Output
```
Frame    30/692 (  4.3%) | FPS:   7.65 | Det:    28 | Inf: 118.5ms
Frame    60/692 (  8.7%) | FPS:   8.26 | Det:    93 | Inf: 100.8ms
```

### Saved Images
- Filename format: `detection_YYYYMMDD_HHMMSS.jpg`
- Location: Current working directory

## File Structure

```
PARALLEL_PROGRAMMING/
├── road_anomaly_detector.cpp      # Main C++ source code
├── compile_road_detector.sh       # Compilation script
├── run_road_detector.sh           # Run script with library paths
├── reexport_model_compatible.py   # Python script to re-export ONNX model
├── road_anomaly_detector          # Compiled executable (after compilation)
└── README.md                      # This file
```

## Troubleshooting

### ONNX Runtime Not Found

**Error**: `fatal error: onnxruntime_cxx_api.h: No such file or directory`

**Solution**: Follow Step 1 in Installation to install ONNX Runtime

### Model IR Version Error

**Error**: `Unsupported model IR version: 10, max supported IR version: 9`

**Solution**: Re-export the model with compatible opset:
```bash
python reexport_model_compatible.py
```

### Library Not Found at Runtime

**Error**: `error while loading shared libraries: libonnxruntime.so.1.20.1`

**Solution**: Set library path:
```bash
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH
```

Or use the provided `run_road_detector.sh` script.

### OpenCV Linking Errors

**Error**: Multiple undefined references to `av_*` and `dc1394_*`

**Solution**: Use system OpenCV instead:
```bash
# Verify OpenCV is installed
pkg-config --modversion opencv4

# Use the provided compile script which handles this
./compile_road_detector.sh
```

### Low Detection Accuracy

**Solutions**:
1. **Adjust confidence threshold**: Lower to 0.25 for more detections, raise to 0.4-0.5 to reduce false positives
2. **Disable downscaling**: Set `DOWNSCALE_FACTOR = 1.0f` for better accuracy
3. **Check model path**: Ensure using the re-exported compatible model
4. **Verify input size**: Must match training (416x416 for this model)

### Poor Performance / Low FPS

**Solutions**:
1. **Enable downscaling**: Set `DOWNSCALE_FACTOR = 0.75f` or `0.5f`
2. **Increase confidence threshold**: Set to 0.4-0.5 to process fewer detections
3. **Reduce video resolution**: Use lower resolution input video

## Performance Optimization

### For Better Accuracy
```cpp
const float CONFIDENCE_THRESHOLD = 0.35f;
const float DOWNSCALE_FACTOR = 1.0f;
```

### For Better Speed
```cpp
const float CONFIDENCE_THRESHOLD = 0.4f;
const float DOWNSCALE_FACTOR = 0.5f;
```

## Technical Details

### Model Information
- **Architecture**: YOLOv8n (nano)
- **Input Size**: 416x416 RGB
- **Output Shape**: (1, 9, 3549)
  - 9 = 4 bbox coords + 5 classes
  - 3549 = number of anchor points
- **Classes**: 5 road anomaly types
- **Format**: ONNX opset 14

### Coordinate System
- Model outputs bounding boxes in pixel space [0-416]
- Coordinates are scaled to match original frame dimensions
- Format: center-x, center-y, width, height → converted to x1,y1,x2,y2

### Post-processing
- Non-Maximum Suppression (NMS) threshold: 0.4
- Confidence filtering
- Bounding box clamping to frame bounds

## Development

### Modifying Detection Parameters

Edit these constants in `road_anomaly_detector.cpp`:

```cpp
const float CONFIDENCE_THRESHOLD = 0.35f;  // Detection sensitivity
const float DOWNSCALE_FACTOR = 1.0f;       // Input preprocessing
const int INPUT_SIZE = 416;                // Model input size
```

### Adding New Classes

1. Update `CLASS_NAMES` vector
2. Update `CLASS_COLORS` vector
3. Re-train and re-export model with new classes

### Compiling with Debug Info

```bash
g++ -std=c++17 -g -O0 road_anomaly_detector.cpp -o road_anomaly_detector_debug \
    [... other flags ...]
```

## Credits

- **YOLOv8**: Ultralytics (https://github.com/ultralytics/ultralytics)
- **ONNX Runtime**: Microsoft (https://github.com/microsoft/onnxruntime)
- **Dataset**: RDD2022 Road Damage Dataset

## License

See project license file.

## Support

For issues or questions:
1. Check the Troubleshooting section
2. Verify all dependencies are correctly installed
3. Ensure model is compatible (opset 14)
4. Check that paths in the code match your system
