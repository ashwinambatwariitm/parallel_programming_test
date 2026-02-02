# SAVEOUTPUT Macro Usage

## Overview
The pthread pipeline detector has a compile-time flag `SAVEOUTPUT` to enable/disable MP4 output saving.

## Compilation Modes

### 1. Default Mode (Display Only - No Saving)
```bash
./compile_pthread.sh
```
- ✅ Shows video window with detections
- ✅ Displays FPS overlay
- ✅ Console statistics
- ❌ No output file saved
- **Best for:** Testing, real-time monitoring, Raspberry Pi (saves storage)

### 2. Save Output Mode (With MP4 Saving)
```bash
./compile_pthread.sh save
```
- ✅ Shows video window with detections
- ✅ Displays FPS overlay
- ✅ Console statistics
- ✅ **Saves output to `output_detections.mp4`**
- **Best for:** Creating demo videos, archiving results

## Running the Program

### Display Only Mode
```bash
./run_pthread.sh
# or
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH
./road_anomaly_pthread model.onnx video.mp4
```

Output:
```
Loading model: model.onnx
Loading video: video.mp4
Model loaded successfully!
Starting 3-thread pipeline...
✓ Capture thread started
Captured 100 frames
...
✓ Display complete: 692 frames
  Average FPS: 8.1
```

### Save Output Mode
```bash
# First compile with save flag
./compile_pthread.sh save

# Then run
./run_pthread.sh
```

Output:
```
Loading model: model.onnx
Loading video: video.mp4
Video: 1280x720 @ 25.0 FPS
Output: output_detections.mp4
Model loaded successfully!
Starting 3-thread pipeline...
✓ Saving output to: output_detections.mp4
✓ Capture thread started
Captured 100 frames
...
✓ Output video saved: output_detections.mp4
✓ Display complete: 692 frames
  Average FPS: 8.1
```

## Output File Details

When compiled with `save` flag:
- **Filename:** `output_detections.mp4` (hardcoded in source)
- **Location:** Current working directory
- **Codec:** MPEG-4 Part 2 (`mp4v`)
- **Resolution:** Same as input video (e.g., 1280x720)
- **FPS:** Same as input video (e.g., 25 FPS)
- **Content:** 
  - All detections with bounding boxes
  - Class labels with confidence scores
  - Green FPS counter overlay

## How It Works

The `SAVEOUTPUT` macro uses C++ preprocessor directives:

```cpp
#ifdef SAVEOUTPUT
    // VideoWriter initialization
    cv::VideoWriter writer;
    writer.open("output_detections.mp4", ...);
    
    // In processing loop
    writer.write(frame);
    
    // On completion
    writer.release();
#endif
```

When **not defined** (default):
- VideoWriter code is completely removed at compile time
- Zero performance overhead
- No file I/O operations

When **defined** (`-DSAVEOUTPUT`):
- VideoWriter is created and writes every frame
- Minimal performance impact (~0.1 FPS slower)
- Output file grows during processing

## Performance Impact

| Mode | FPS | Disk Usage | Use Case |
|------|-----|------------|----------|
| Display Only | **8.1** | 0 MB | Real-time monitoring |
| With Saving | **8.0** | ~150 MB (for 692 frames @ 720p) | Recording results |

## Customizing Output Path

To change output filename, edit source code:

```cpp
#ifdef SAVEOUTPUT
    std::string outputPath = "output_detections.mp4";  // Change this
    ...
#endif
```

Or modify to accept command-line argument:
```cpp
std::string outputPath = (argc >= 4) ? argv[3] : "output_detections.mp4";
```

## Examples

### Record a demo video
```bash
./compile_pthread.sh save
./run_pthread.sh
ls -lh output_detections.mp4
```

### Quick testing without storage
```bash
./compile_pthread.sh
./run_pthread.sh
```

### Raspberry Pi deployment (no saving)
```bash
# On Pi, compile without save to reduce SD card wear
./compile_pthread.sh
./road_anomaly_pthread best.onnx video.mp4
```

## Troubleshooting

**Q: Output file is 0 bytes**  
A: Check if VideoWriter opened successfully. Look for "✓ Saving output to:" message.

**Q: No output file created**  
A: Make sure you compiled with `save` flag: `./compile_pthread.sh save`

**Q: Output file corrupted**  
A: Ensure program completes normally. Press ESC or let it finish all frames.

**Q: Want different codec (H.264)**  
A: Change fourcc to `'a','v','c','1'` or `'H','2','6','4'` (requires ffmpeg/x264)
