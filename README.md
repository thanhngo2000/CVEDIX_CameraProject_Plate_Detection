# CVEDIX Cameras RTSP Plate Detection (RK3566)

## Overview

This project delivers a real-time video analytics pipeline on the Rockchip RK3566 platform to detect and track vehicle license plates across multiple RTSP streams. It combines hardware-accelerated decoding, an RKNN-optimized quantized YOLO model, multi-object tracking (ByteTrack with optional OC-SORT), a web streaming service for visualization, and MQTT messaging for system integration.

## Key Components

- **Video ingestion**: uses FFmpeg or GStreamer readers to decode multiple RTSP streams, tuned for embedded deployments.
- **RKNN inference**: the `detector` module loads `yolo11n.rknn`, resizes frames via RGA, executes batched inference through `rknnPool`, and handles post-processing (NMS, plate filtering).
- **Object tracking**: the `track` module integrates ByteTrack (and optionally OC-SORT) to maintain plate identities across frames.
- **Watchdog supervision**: `watchdog` monitors producer/consumer heartbeats and flags stalled threads.
- **Messaging**: the `message` module encodes detected plate crops to JPEG → Base64 and publishes them through MQTT (Paho C/C++).
- **Web streaming**: `stream` spins up a Crow HTTP server that serves JPEG snapshots per camera with FPS and timestamp overlays.
- **On-screen display**: `osd` adds overlays and annotations before frames are published.

## Processing Pipeline

1. Load camera endpoints from `configs/camera.yaml`.
2. Each RTSP URL is opened by a dedicated `Reader` producer thread that pushes frames into `rknnPool`.
3. `rknnPool` manages a pool of detector workers running on the RKNN accelerator.
4. The consumer thread applies tracking, publishes plate payloads over MQTT, and updates the web dashboard streams.
5. The `Watchdog` checks heartbeats and logs or triggers recovery if a component times out.

## Dependencies & System Requirements

- Hardware: Rockchip RK3566 with RKNN NPU and RGA support.
- OS: Linux (validated on Orange Pi / Rockchip Debian images).
- Libraries: OpenCV, yaml-cpp, Eigen3, Crow, RKNN runtime, Rockchip RGA (`librga`), Rockchip MPP, FFmpeg (avcodec/avformat/avutil/swscale), GStreamer 1.0 with gstreamer-app helpers, Paho MQTT C/C++.
- Submodules: `byte_track`, `oc_sort`, `3rdparty/rknpu2`.

> Refer to `CMakeLists.txt` for exact include/library paths and environment variables (e.g., `/home/orangepi/Downloads/ffmpeg`).

## Quick Build Guide

```bash
git submodule update --init --recursive
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

During the build, CMake copies `configs/` into the build directory so the binary can read `configs/camera.yaml` at runtime.

## Run the Demo

1. Update `configs/camera.yaml` with your camera list:
   ```yaml
   cameras:
     - rtsp://user:pass@camera-01/stream1
     - rtsp://user:pass@camera-02/stream1
   ```
2. Ensure an MQTT broker is reachable at `tcp://localhost:1883`, or adjust the endpoint in `main.cc` / `message`.
3. Launch the application: `./inference`
4. Open the dashboard in a browser: `http://<device-ip>:8080`

## Directory Structure

- `main.cc`: program entry point orchestrating the multi-threaded pipeline.
- `include/`, `source/`: core modules (detector, reader, track, stream, osd, message, watchdog, etc.).
- `model/`: RKNN model binaries.
- `configs/`: runtime configuration files.
- `byte_track/`, `oc_sort/`: tracking algorithm implementations pulled via submodules.
- `3rdparty/`: RKNN SDK and auxiliary dependencies.

## Roadmap

- Add automatic restart hooks when the Watchdog detects timeouts.
- Extend configuration options (per-camera ROI, filtering rules).
- Persist detected plates for historical analytics and reporting.

---
