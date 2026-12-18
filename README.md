# BRaaS-HPC RenderEngine

A high-performance client-server rendering engine library designed for HPC (High-Performance Computing) environments. This library enables distributed rendering capabilities, optimized for remote visualization and network-based rendering workflows.

## Overview

**BRaaS-HPC RenderEngine** is a C++ shared library with Python bindings that provides:

- **Client-Server Architecture**: TCP-based network communication for distributed rendering
- **Camera Synchronization**: Real-time camera data transmission between client and server
- **Pixel Buffer Management**: Efficient pixel data transfer with support for different pixel formats
- **OpenGL Integration**: Optional OpenGL/Epoxy support for texture rendering
- **Cross-Platform**: Supports Windows, Linux, and macOS

### Key Features

- **Network Rendering**: Stream rendered images between rendering servers and client applications
- **Multiple Pixel Formats**: Support for U8, U16, and F32 pixel formats
- **Real-time Performance Monitoring**: Built-in FPS counters for local and remote rendering
- **Flexible Architecture**: Can operate as both client and server

## What is it for?

This library is designed for scenarios where:

1. **Remote Rendering**: You need to render on a powerful HPC cluster and stream results to a lighter client
2. **Blender Integration**: Integrate HPC rendering capabilities into Blender or other 3D applications
3. **Distributed Visualization**: Stream high-resolution rendered frames across networks
4. **Scientific Visualization**: Handle large-scale data visualization with remote rendering

### Typical Use Cases

- **Remote HPC Rendering**: Render complex scenes on supercomputer clusters, stream to local workstations
- **Interactive Visualization**: Real-time visualization of scientific data with low latency
- **Cloud Rendering Services**: Build rendering-as-a-service infrastructure
- **Virtual Production**: Stream rendered frames for virtual production pipelines

## Architecture

The library consists of:

- **Core C++ Engine** (`src/`): Main rendering engine with TCP communication
- **Python Bindings** (`python/braas_hpc_renderengine_dll/`): Python wrapper for easy integration

### Communication Flow

```
Server (Renderer)                    Client (Viewer)
     |                                      |
     |<------- Camera Data (TCP) -----------|
     |                                      |
     |-------- Pixel Data (TCP) ----------->|
     |                                      |
```

## Prerequisites

### Required

- **CMake** 3.20 or higher
- **C++20** compatible compiler
  - Windows: Visual Studio 2022 (or 2019 16.11+)
  - Linux: GCC 10+ or Clang 12+
  - macOS: Xcode 13+
- **Python 3** with `ctypes` (for the Python bindings; Blender 5.2+ bundles Python 3.13)

### Optional

- **CUDA Toolkit** 11.0+ (GPUJPEG with the CUDA backend, HDR block codec, LHC codec)
- **ROCm/HIP** or **SYCL** (GPUJPEG with the HIP or SYCL backend)
- **Epoxy** library (for OpenGL texture rendering, required by the Blender add-on)
- **OpenGL** 3.3+ (for texture operations)

## Building from Source

### 1. Clone the Repository

```bash
git clone --recursive https://github.com/It4innovations/braas-hpc-renderengine.git
cd braas-hpc-renderengine
```

### 2. Configure Build Options

The build system provides several configuration options:

| Option | Default | Description |
|--------|---------|-------------|
| `WITH_CLIENT_EPOXY` | OFF | Enable Epoxy/OpenGL support (needs `EPOXY_INCLUDE_DIR` and `EPOXY_LIBRARIES`) |
| `WITH_CLIENT_GPUJPEG` | OFF | Enable GPUJPEG compression (builds the `submodules/braas-hpc-gpujpeg` submodule) |
| `GPUJPEG_USE_HIP` | OFF | Build GPUJPEG with the HIP backend (AMD GPUs, `ROCM_PATH`) |
| `GPUJPEG_USE_SYCL` | OFF | Build GPUJPEG with the SYCL backend (Intel/other GPUs) |
| `WITH_CLIENT_LHC` | ON with CUDA GPUJPEG, else OFF | LHC linear half codec and server side color management (CUDA only) |
| `WITH_LHC_TESTS` | OFF | Build the `test_half_codec` round-trip test/benchmark |
| `WITH_CLIENT_HDR_BLOCK_CODEC` | OFF | Enable the HDR block codec (CUDA) |

Without any option the library is built for the CPU only (raw pixels, no compression).

### 3. Build on Windows

```powershell
# Create build directory
mkdir build
cd build

# Configure (basic build)
cmake ..

# Configure with Epoxy support
cmake -DWITH_CLIENT_EPOXY=ON -DEPOXY_INCLUDE_DIR="C:\path\to\epoxy\include" -DEPOXY_LIBRARIES="C:\path\to\epoxy\lib\epoxy.lib" ..

# Build
cmake --build . --config Release

# Install (optional)
cmake --install . --prefix "C:\Program Files\braas_hpc_renderengine"
```

### 4. Build on Linux/macOS

```bash
# Create build directory
mkdir build
cd build

# Configure (basic build)
cmake ..

# Configure with Epoxy support
cmake -DWITH_CLIENT_EPOXY=ON -DEPOXY_INCLUDE_DIR="/path/to/epoxy/include" -DEPOXY_LIBRARIES="/path/to/epoxy/lib/libepoxy.a" ..

# Build
make -j$(nproc)

# Install (optional)
sudo make install
```

### Build Output

After building, you'll find:

- **Shared Library**:
  - Windows: `braas_hpc_renderengine.dll`
  - Linux: `libbraas_hpc_renderengine.so`
  - macOS: `libbraas_hpc_renderengine.dylib`
- **Headers** (installed): `renderengine_api.h`, `renderengine_data.h`
- **Python Module**: `python/braas_hpc_renderengine_dll/`

## Installation

### System-wide Installation

After building, install the library system-wide:

```bash
# Linux/macOS
sudo cmake --install build

# Windows (run as Administrator)
cmake --install build --prefix "C:\Program Files\braas_hpc_renderengine"
```

### Python Package Installation

To use the Python bindings, you need to place the shared library in the Python module directory
(the wrapper loads it from its own directory):

```bash
# Copy the built library to the Python module
cp build/src/Release/braas_hpc_renderengine.dll python/braas_hpc_renderengine_dll/  # Windows (Visual Studio generator)
cp build/src/libbraas_hpc_renderengine.so python/braas_hpc_renderengine_dll/  # Linux
cp build/src/libbraas_hpc_renderengine.dylib python/braas_hpc_renderengine_dll/  # macOS
```

Then add the Python module to your PYTHONPATH:

```bash
export PYTHONPATH=/path/to/braas-hpc-renderengine/python:$PYTHONPATH
```

For the Blender add-on ([braas-hpc-renderengine-addon](https://github.com/It4innovations/braas-hpc-renderengine-addon)),
the whole `braas_hpc_renderengine_dll` folder (including the library and, with GPUJPEG, `gpujpeg.dll`/`libgpujpeg.so`)
goes into the add-on folder `braas_hpc_renderengine/`: `make_release.py` of the add-on repository builds the release
zip this way. The library of the add-on needs `WITH_CLIENT_EPOXY=ON` (OpenGL), otherwise the viewport stays black. If the library cannot be loaded, the wrapper raises `ImportError`.

## Usage

### C++ API

#### Server-Side Example

```cpp
#include "renderengine_api.h"

int main() {
    // Initialize server on port 7001
    server_init(nullptr, 7001, 1920, 1080);
    
    // Main rendering loop
    while (running) {
        // Receive camera data from client
        if (recv_cam_data() == 0) {
            // Render frame
            unsigned char* pixels = render_scene();
            
            // Send pixels to client
            set_pixels(pixels, false);
            send_pixels_data();
        }
    }
    
    // Cleanup
    server_close_connection();
    return 0;
}
```

#### Client-Side Example

```cpp
#include "renderengine_api.h"

int main() {
    // Connect to server at localhost:7001
    client_init("localhost", 7001, 1920, 1080);
        
    // Main loop
    while (running) {
        // Update camera
        float view_matrix[16] = { /* ... */ };
        set_camera(view_matrix, 50.0f, 0.1f, 100.0f,
                   36.0f, 24.0f, 0, 1.0f, 0.0f, 0.0f,
                   0, 0.0f, 0.0f, 1);
        
        // Send camera to server
        send_cam_data();
        
        // Receive rendered pixels
        if (recv_pixels_data() == 0) {
            unsigned char* pixels = new unsigned char[1920 * 1080 * 4];
            get_pixels(pixels);
            
            // Display pixels
            display_image(pixels);
            
            delete[] pixels;
        }
    }
    
    // Cleanup
    client_close_connection();
    return 0;
}
```

### Python API

#### Server Script

```python
import braas_hpc_renderengine_dll as render_engine
import numpy as np

# Initialize server
render_engine.server_init(None, 7001, 1920, 1080)

try:
    while True:
        # Receive camera data
        if render_engine.recv_cam_data() == 0:
            # Render your scene here
            pixels = render_scene()  # Your rendering function
            
            # Send pixels to client
            render_engine.set_pixels(pixels.ctypes.data, False)
            render_engine.send_pixels_data()
            
            # Print statistics
            fps = render_engine.get_local_fps()
            print(f"FPS: {fps:.2f}")
finally:
    render_engine.server_close_connection()
```

#### Client Script

```python
import braas_hpc_renderengine_dll as render_engine
import numpy as np

# Connect to server
render_engine.client_init(b"localhost", 7001, 1920, 1080)

try:
    while True:
        # Set camera parameters
        view_matrix = np.eye(4, dtype=np.float32)
        render_engine.set_camera(
            view_matrix.ctypes.data,
            50.0,   # lens
            0.1,    # near clip
            100.0,  # far clip
            36.0,   # sensor width
            24.0,   # sensor height
            0,      # sensor fit
            1.0,    # zoom
            0.0, 0.0,  # camera offset
            0,      # use view camera
            0.0, 0.0,  # shift
            1       # perspective
        )
        
        # Send camera to server
        render_engine.send_cam_data()
        
        # Receive pixels
        if render_engine.recv_pixels_data() == 0:
            width = render_engine.get_width()
            height = render_engine.get_height()
            pixels = np.zeros((height, width, 4), dtype=np.uint8)
            render_engine.get_pixels(pixels.ctypes.data)
            
            # Display image
            display_image(pixels)
            
            # Get statistics
            fps = render_engine.get_remote_fps()
            print(f"Remote FPS: {fps:.2f}")
finally:
    render_engine.client_close_connection()
```

## API Reference

### Connection Management

| Function | Description |
|----------|-------------|
| `client_init(server, port, width, height)` | Initialize client connection |
| `server_init(server, port, width, height)` | Initialize server |
| `client_close_connection()` | Close client connection |
| `server_close_connection()` | Close server connection |

### Camera Operations

| Function | Description |
|----------|-------------|
| `set_camera(...)` | Set camera parameters (view matrix, lens, clipping, etc.) |
| `get_camera(...)` | Get current camera parameters |
| `send_cam_data()` | Send camera data over network |
| `recv_cam_data()` | Receive camera data from network |

### Pixel Operations

| Function | Description |
|----------|-------------|
| `set_pixels(pixels, device)` | Set pixel buffer (host or device memory) |
| `get_pixels(pixels)` | Get pixel buffer |
| `send_pixels_data()` | Send pixel data over network |
| `recv_pixels_data()` | Receive pixel data from network |
| `resize(width, height)` | Resize buffers |
| `set_resolution(width, height)` | Set resolution |
| `set_pixsize(size)` | Set bits per channel (8=U8, 16=half float, 32=F32); client: 0 = Auto (follow the server) |
| `get_pixsize()` | Get current bits per channel (client: the format negotiated with the server) |
| `copy_pixels(buf, size, &w, &h, &bits)` | Client: copy the last received frame (RGBA, `bits` per channel: 8 = U8, 16 = half float, 32 = float) into `buf` of `size` bytes; returns 0 = copied, 1 = `buf` too small (`w`, `h`, `bits` are set, call again with `w*h*bits/2` bytes), -1 = no frame yet |
| `get_frame_counter()` | Client: number of frames received since `client_init()`; a new value means a new frame for `copy_pixels()` |
| `set_opengl_display(on)` | Client: 1 (default) = keep the OpenGL texture for `draw_texture()`, 0 = no OpenGL calls (frames are taken with `copy_pixels()`); call it before `client_init()` |

### Pixel Format Negotiation

With the legacy codec the server decides the pixel format (`set_pixsize` / `enable_gpujpeg` before
`server_init`); the client does not have to match it:

1. The client announces in every camera update that it understands the announcement
   (`renderengine_data.stream.protocol = RENDERENGINE_PROTOCOL_PIXFMT`; this was padding, older clients send 0).
2. The server then sends a 32 byte `renderengine_pixel_format` (magic `PFMT`, pixel bits 8/16/32, encoding
   raw/GPUJPEG/HDR block, width, height) in front of every legacy frame. Older clients get the original wire format.
3. The client reads the first 32 bytes of every frame and tells apart a frame header (`FRAM`, stream codecs),
   the announcement (`PFMT`), or neither (older server: the bytes are given back to the stream). It reallocates
   its buffers for the announced format (the GL texture follows in `draw_texture()`), whatever `set_pixsize` says.
4. Older servers without the announcement: with `set_pixsize(8/16/32)` the client uses its settings (original
   behavior). With `set_pixsize(0)` (Auto) it detects GPUJPEG (size + JPEG SOI marker) or assumes raw RGBA8 and
   checks after the first frame that no more data arrived; a larger frame (e.g. float pixels) stops the
   connection with an error message instead of showing garbage.

The stream codecs follow the `pixel_bits` of the frame header too (e.g. a server falling back from JPEG to raw
half), and a server whose pixels are not half floats (`set_pixsize(8)`/`(32)`) converts them for the stream codecs.

| Function | Description |
|----------|-------------|
| `get_pixel_format_source()` | 0 no frame yet, 1 announced, 2 frame header, 3 older server: client settings, 4 older server: detected |
| `get_last_error_message()` | Last connection/protocol error as a message for the user ("" = none) |
| `get_build_features()` | Bit mask: 1 OpenGL (`WITH_CLIENT_EPOXY`), 2 GPUJPEG, 4 LHC, 8 HDR block codec, 16 GPU buffers, 32 negotiation, 64 `copy_pixels()` |

### Stream Codecs

The client chooses how the server encodes the frames with `set_stream_codec(codec, quality)`
(call before `client_init`). The choice travels with every camera update (`renderengine_data.stream`),
so the server follows the client. Every non-legacy frame starts with a `renderengine_frame_header`.

| Codec | Value | Data | Quality parameter |
|-------|-------|------|-------------------|
| `CODEC_LEGACY` | 0 | original protocol (`set_pixsize` / `enable_gpujpeg` on both sides) | - |
| `CODEC_RAW_HALF` | 1 | half4 scene linear, uncompressed | - |
| `CODEC_LHC` | 2 | half4 scene linear, LHC GPU codec | mantissa bits 1..10 (10 = lossless) |
| `CODEC_JPEG_DISPLAY` | 3 | server side color management + GPUJPEG, display referred | JPEG quality 1..100 |

**LHC (linear half codec, `src/half_codec.cu`)** quantizes on the half float bit pattern (bounded
*relative* error 2^-(bits+1), 10 bits = bit exact), decorrelates G, R-G, B-G, predicts every
32-pixel row group with the best of five predictors (up, left, planar, smoothed up, temporal) and
bit-plane packs the residuals with `__ballot_sync`. Encoder and decoder keep the previous frame on the
GPU, so a converging (accumulating) image gets cheaper every frame. 1080p encode/decode takes about
0.2-0.3 ms on an RTX PRO 6000 Blackwell. Test/benchmark: `-DWITH_LHC_TESTS=ON` -> `test_half_codec`.

**JPEG_DISPLAY** reproduces Blender's viewport color management on the server: the client sends
`set_color_management(display, view, look, exposure, gamma)`, the renderer bakes the OCIO
look + view + display transform into a 3D LUT (`TcpConnection::set_display_lut`, see
`src/display_transform.h`) and the library applies exposure -> LUT -> gamma on the GPU before GPUJPEG.
`is_display_referred()` tells the client to draw the texture without OCIO.

Both are enabled by `WITH_CLIENT_LHC` (CUDA only; on by default when GPUJPEG uses CUDA). Client and
server must be built from the same version (`renderengine_data` grew by the stream settings).

### Statistics

| Function | Description |
|----------|-------------|
| `get_current_samples()` | Get current sample count |
| `get_remote_fps()` | Get remote rendering FPS |
| `get_local_fps()` | Get local FPS |
| `com_error()` | Check for communication errors |

### Utility

| Function | Description |
|----------|-------------|
| `reset()` | Reset render engine state |
| `set_frame(frame)` | Set current frame number |
| `set_timestep(timestep)` | Set simulation timestep |
| `get_width()` | Get current width |
| `get_height()` | Get current height |

## GUI Integration

While this library doesn't provide a built-in GUI, it's designed to integrate with:

### Blender Integration

The library can be integrated into Blender as a render engine addon:

1. Import the Python module in your Blender addon
2. Use `client_init()` to connect to a remote HPC render server
3. Implement `RenderEngine` class methods to send camera data and receive pixels
4. Display received pixels in the viewport (`view_draw`):
   - with Blender's OpenGL GPU backend and `WITH_CLIENT_EPOXY`, the library uploads the frame into an OpenGL
     texture that `draw_texture()` binds (CUDA-OpenGL interop, no CPU copy);
   - with any GPU backend (Vulkan, Metal, OpenGL), call `set_opengl_display(0)` before `client_init()`, take every new
     frame (`get_frame_counter()`) with `copy_pixels()` and upload it into a `gpu.types.GPUTexture`
     (`RGBA16F`/`RGBA32F`) of the Blender GPU module

The ready-made add-on is [braas-hpc-renderengine-addon](https://github.com/It4innovations/braas-hpc-renderengine-addon) (Blender 5.2+).

**Example Blender Integration Flow:**
```
Blender Client                   HPC Server
     |                                |
     |----- Camera/Scene Data ------->|
     |                                |
     |                           [Renders Frame]
     |                                |
     |<----- Rendered Pixels ---------|
     |                                |
[Display in Viewport/Render Result]
```

### Custom GUI Applications

For custom applications:

1. Initialize the library as a client
2. Capture user input (camera movements, settings)
3. Send updates to server via `set_camera()` and `send_cam_data()`
4. Receive rendered frames via `recv_pixels_data()` and `get_pixels()`
5. Display using your GUI framework (Qt, GTK, Dear ImGui, etc.)

### OpenGL Texture Rendering

If built with `WITH_CLIENT_EPOXY=ON`:

```cpp
// Get OpenGL texture ID
int texture_id = get_texture_id();

// Draw texture to current OpenGL context
draw_texture();
```

This enables direct rendering to OpenGL windows without CPU memory copies. If the OpenGL context does not run on
the CUDA GPU (e.g. Mesa or a second GPU), the CUDA-OpenGL interop cannot be registered; the library then copies the
frame through the CPU (`glBufferSubData`) and prints a message once.

Without OpenGL (`set_opengl_display(0)`, or a build without `WITH_CLIENT_EPOXY`) use `copy_pixels()`:

```cpp
static unsigned long long last = 0;
if (get_frame_counter() != last) {
    int w, h, bits;
    int r = copy_pixels(buf.data(), buf.size(), &w, &h, &bits);
    if (r == 1) { buf.resize((size_t)w * h * bits / 2); r = copy_pixels(buf.data(), buf.size(), &w, &h, &bits); }
    if (r == 0) { last = get_frame_counter(); /* upload buf (w x h RGBA, bits per channel) */ }
}
```

## Network Configuration

### Port Configuration

`client_init()`/`server_init()` use a single TCP connection (the data socket) for both the camera
data and the pixels; its port is the `port` argument. Defaults used when a port is 0:
- **Data (camera + pixels)**: 7000
- **Camera socket** (only used by `init_sockets_cam`): 7001

These are only the library fallbacks. The Blender add-ons always pass the port explicitly: the BRaaS-HPC RenderEngine add-on (**Server** panel, **Port**, default 8000) on the client, and BRaaS-HPC-Interactive starts the server on the same port.

### Environment Variables

You can override default settings using environment variables (used when the corresponding argument is empty/0):

```bash
# Server name
export SOCKET_SERVER_NAME_CAM=render-node.example.org
export SOCKET_SERVER_NAME_DATA=render-node.example.org

# Port numbers
export SOCKET_SERVER_PORT_CAM=7001
export SOCKET_SERVER_PORT_DATA=7000
```

### Security

The protocol is neither authenticated nor encrypted, and the server listens on all network interfaces.
Do not expose the ports to untrusted networks: on HPC clusters connect through an SSH tunnel
(e.g. `ssh -L 7000:<compute-node>:7000 <login-node>`) and keep the ports closed in the firewall otherwise.
Sizes received from the peer (resolution, frame and payload sizes) are validated before they are used.

### Firewall Configuration

Ensure your firewall allows TCP connections on the configured ports only from trusted hosts
(or use an SSH tunnel, see above):

**Linux (ufw):**
```bash
sudo ufw allow from <client-ip> to any port 7000 proto tcp
sudo ufw allow from <client-ip> to any port 7001 proto tcp
```

**Windows (PowerShell as Administrator):**
```powershell
New-NetFirewallRule -DisplayName "BRaaS HPC Render Engine" -Direction Inbound -Protocol TCP -LocalPort 7000,7001 -RemoteAddress <client-ip> -Action Allow
```

## Performance Tips

1. **Use a Stream Codec**: LHC (lossless/near lossless half float) or GPUJPEG reduce the bandwidth considerably
2. **Adjust Pixel Format**: Use U8 for preview, F32 for final renders
3. **Network Optimization**: Use low-latency networks (10GbE or faster) for best results
4. **Time Steps**: `set_timestep()` selects one of up to 100 port offsets (one connection per time step)

## Troubleshooting

### Connection Issues

**Problem**: Cannot connect to server
- Check firewall settings
- Verify server is running and listening on correct port
- Ensure network connectivity: `ping server_address`

**Problem**: Connection drops frequently
- Check network stability
- Increase timeout values in code if needed
- Verify server resources (CPU/memory)

# License
This software is licensed under the terms of the [GNU General Public License v3.0 or later](https://github.com/It4innovations/braas-hpc-renderengine/blob/main/LICENSE). The GPUJPEG submodule (`submodules/braas-hpc-gpujpeg`, based on CESNET GPUJPEG) keeps its own BSD-style license (see its `COPYING`).

# Acknowledgement
This work was supported by the Ministry of Education, Youth and Sports of the Czech Republic through the e-INFRA CZ (ID:90254).

This work was supported by the SPACE project. This project has received funding from the European High- Performance Computing Joint Undertaking (JU) under grant agreement No 101093441. This project has received funding from the Ministry of Education, Youth and Sports of the Czech Republic (ID: MC2304).

# Development
AI agent harnesses were used for selected development, testing, and optimization tasks.
