#!/usr/bin/env python3
"""
Re-export ONNX model with compatible opset version for ONNX Runtime
Opset 11-14 works with most versions of ONNX Runtime
"""

from ultralytics import YOLO

# Path to the original model
MODEL_PATH = '/home/ambatwar/Desktop/IITM_SYSTEMCOMMAND/ARM/training_result/rdd2022_yolov8-20260126T122318Z-3-001/rdd2022_yolov8/yolov8n_gpu2/weights/best.pt'

print("=" * 70)
print("Re-exporting ONNX Model with Compatible Opset")
print("=" * 70)
print(f"Loading model: {MODEL_PATH}")

# Load the model
model = YOLO(MODEL_PATH)

# Export to ONNX with opset 14 (widely compatible)
# opset 14 is supported by ONNX Runtime 1.10+
# Keep imgsz=416 to match your training
print("\nExporting to ONNX (opset 14, imgsz=416)...")
export_path = model.export(
    format='onnx', 
    opset=14,              # Compatible opset version
    imgsz=416,             # Match training size
    dynamic=False,         # Static shapes for better compatibility
    simplify=True          # Simplify for better performance
)

print(f"\n✅ Model exported successfully!")
print(f"📁 Saved to: {export_path}")
print("\nYou can now use this model with the C++ detector.")
print("Update MODEL_PATH in road_anomaly_detector.cpp to:")
print(f"  {export_path}")
print("=" * 70)
