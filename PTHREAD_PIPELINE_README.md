# Pthread Pipeline Road Anomaly Detector

## Overview
Multi-threaded road anomaly detection using a 3-stage pthread pipeline for maximum throughput.

## Architecture

```
┌─────────────┐      ┌──────────────┐      ┌─────────────┐
│   Thread 1  │─────▶│   Thread 2   │─────▶│  Thread 3   │
│   Capture   │ Q1   │  Inference   │ Q2   │   Display   │
│  (CV read)  │      │ (ONNX YOLOv8)│      │(Draw + Show)│
└─────────────┘      └──────────────┘      └─────────────┘
```

### Pipeline Stages

1. **Capture Thread**
   - Reads frames from video file using OpenCV
   - Pushes raw frames to Queue 1
   - Runs independently of inference speed

2. **Inference Thread**
   - Pops frames from Queue 1
   - Runs YOLOv8 ONNX inference (416x416)
   - Post-processes detections (NMS, coordinate scaling)
   - Draws bounding boxes and labels
   - Pushes annotated frames to Queue 2

3. **Display Thread**
   - Pops annotated frames from Queue 2
   - Shows video window with detections
   - Calculates and displays FPS overlay
   - Handles ESC key for early exit

### Thread-Safe Queues
- `FrameQueue` class with pthread mutex/condvar
- Blocking pop() waits for available frames
- stop() signals end of stream to downstream threads

## Performance Benefits

**Single-threaded bottleneck:**
- Capture (5ms) + Inference (120ms) + Display (5ms) = **130ms/frame** ≈ **7.7 FPS**

**Pthread pipeline:**
- All stages run concurrently
- Throughput limited by slowest stage (inference at 120ms)
- Theoretical max: **1000/120 = 8.3 FPS**
- **Actual: ~8 FPS** (minimal queue overhead)

**Speedup:** ~1.05x on laptop, potentially higher on multi-core Pi 4

## Files

- `road_anomaly_yolov8_pi_pthread.cpp` - Main source code
- `compile_pthread.sh` - Build script
- `run_pthread.sh` - Run script with correct paths

## Compilation

```bash
./compile_pthread.sh
```

Compiles with:
- `-pthread` for POSIX threads
- `-O3` optimization
- OpenCV 4.x
- ONNX Runtime 1.20.1

## Usage

```bash
./run_pthread.sh
```

Or manually:
```bash
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH
./road_anomaly_pthread <model.onnx> <video.mp4>
```

## Configuration

Edit constants in source:
```cpp
static const int   INPUT_SIZE     = 416;   // Model input size
static const float CONF_THRESHOLD = 0.35f; // Detection confidence
static const float NMS_THRESHOLD  = 0.40f; // NMS IoU threshold
```

ONNX Runtime threads:
```cpp
opt.SetIntraOpNumThreads(2);  // Threads per operator
opt.SetInterOpNumThreads(1);  // Parallel operators
```

## Output

Console shows:
```
Loading model: /path/to/best.onnx
Loading video: /path/to/video.mp4
Model loaded successfully!
Starting 3-thread pipeline...
  Thread 1: Video capture
  Thread 2: ONNX inference
  Thread 3: Display output
Press ESC in video window to quit
✓ Capture thread started
Captured 100 frames
Captured 200 frames
...
Captured 600 frames
✓ Capture complete: 692 frames
✓ Display complete: 692 frames
  Average FPS: 8.1
Pipeline completed.
```

Video window shows:
- Real-time detection bounding boxes (color-coded by class)
- Class labels with confidence scores
- **FPS overlay** in green (top-left corner)

## Raspberry Pi 4 Deployment

1. Cross-compile or compile natively on Pi
2. Install ONNX Runtime 1.20.1 (ARM64 build)
3. Adjust thread counts for 4 cores:
   ```cpp
   opt.SetIntraOpNumThreads(3);  // Use 3 of 4 cores
   ```
4. Expected performance: **5-6 FPS** at 1280x720

## Advantages

✅ **Concurrent execution** - All stages run in parallel  
✅ **Better CPU utilization** - Distributes load across cores  
✅ **Smooth playback** - Display thread not blocked by inference  
✅ **Low latency** - Minimal queue overhead (< 1ms)  
✅ **Graceful shutdown** - stop() signal propagates through pipeline  

## Known Limitations

- **Queue memory** - Holds 2 frames max (current + next)
- **No frame skipping** - All frames processed sequentially
- **Inference bottleneck** - Limited by YOLO inference time (~120ms)
- **Single inference thread** - Could parallelize with multiple workers

## Future Optimizations

1. **Multi-worker inference** - Multiple threads processing queue
2. **Frame skipping** - Process every Nth frame for higher FPS
3. **TensorRT** - GPU acceleration on Jetson/NVIDIA hardware
4. **Dynamic batching** - Batch multiple frames for throughput
5. **Priority queue** - Process newer frames first

## Comparison with Other Versions

| Version | FPS | Threads | Features |
|---------|-----|---------|----------|
| `road_anomaly_detector.cpp` | 7.7 | 1 | Simple, no parallelism |
| `road_anomaly_yolov8_pi_safe.cpp` | 7.8 | 1 | Performance tracking |
| `road_anomaly_yolov8_pi_pthread.cpp` | **8.1** | **3** | **Pipeline parallelism** |

## Troubleshooting

**Problem:** Video window doesn't open  
**Solution:** Check DISPLAY environment variable, run on machine with GUI

**Problem:** Low FPS (< 5)  
**Solution:** Reduce INPUT_SIZE to 320, lower CONF_THRESHOLD

**Problem:** libonnxruntime.so not found  
**Solution:** `export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH`

**Problem:** Threads hanging  
**Solution:** Ensure all queues are stopped on error/completion

## Technical Details

**Model:** YOLOv8n (Nano) trained on RDD2022 dataset  
**Input:** 1280x720 BGR (downscaled to 416x416 RGB for inference)  
**Output:** [1, 9, 3549] transposed format (9 = bbox + 5 classes)  
**Classes:** longitudinal_crack, transverse_crack, alligator_crack, other_corruption, pothole  
**NMS:** IoU threshold 0.40, confidence threshold 0.35  

## License
Educational use - IITM System Command
