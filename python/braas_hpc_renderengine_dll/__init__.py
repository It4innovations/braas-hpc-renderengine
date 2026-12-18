#####################################################################################################################
# Copyright(C) 2011-2026 IT4Innovations National Supercomputing Center, VSB - Technical University of Ostrava
#
# This program is free software : you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
#
#####################################################################################################################

"""
BRAAS HPC Rendering Engine DLL Interface Module

This module provides a Python interface to the BRAAS HPC rendering engine DLL,
exposing rendering, network communication, camera operations, and statistics functions.
"""

import os
import sys
import ctypes
from ctypes import cdll, c_void_p, c_char_p, c_int32, c_uint32, c_float, c_bool, POINTER

####################################################################################################
# Platform specific library loading
if sys.platform == "win32":
    _renderengine_dll_name = "braas_hpc_renderengine.dll"
elif sys.platform == "darwin":
    _renderengine_dll_name = "libbraas_hpc_renderengine.dylib"
else:  # Linux and other Unix-like systems
    _renderengine_dll_name = "libbraas_hpc_renderengine.so"

# Load library (it has to be placed next to this file). A missing or incompatible library is
# reported as ImportError so that callers can handle it like any other unavailable module.
_renderengine_dll_name = os.path.join(os.path.dirname(__file__), _renderengine_dll_name)
try:
    _renderengine_dll = cdll.LoadLibrary(_renderengine_dll_name)
except OSError as e:
    raise ImportError(f"Cannot load the BRaaS-HPC render engine library '{_renderengine_dll_name}': {e}") from e

####################################################################################################
# Function definitions for _renderengine_dll

# Basic rendering functions
_renderengine_dll.resize.argtypes = [c_int32, c_int32]
_renderengine_dll.set_resolution.argtypes = [c_int32, c_int32]
_renderengine_dll.set_frame.argtypes = [c_int32]

# Pixel operations
_renderengine_dll.get_pixels.argtypes = [c_void_p]
_renderengine_dll.set_pixels.argtypes = [c_void_p, c_bool]

# Network communication
_renderengine_dll.recv_pixels_data.restype = c_int32
_renderengine_dll.send_pixels_data.restype = c_int32
_renderengine_dll.send_cam_data.restype = c_int32
_renderengine_dll.recv_cam_data.restype = c_int32
_renderengine_dll.set_timestep.argtypes = [c_int32]

# Pixel size operations
_renderengine_dll.set_pixsize.argtypes = [c_int32]
_renderengine_dll.get_pixsize.restype = c_int32

# GPU JPEG operations
_renderengine_dll.enable_gpujpeg.argtypes = [c_int32]
_renderengine_dll.enable_gpujpeg.restype = c_int32
_renderengine_dll.is_gpujpeg.restype = c_int32

# Server/Client connection
_renderengine_dll.client_init.argtypes = [c_char_p, c_int32, c_int32, c_int32]
_renderengine_dll.server_init.argtypes = [c_char_p, c_int32, c_int32, c_int32]
_renderengine_dll.client_close_connection.argtypes = []
_renderengine_dll.server_close_connection.argtypes = []

# Camera operations
_renderengine_dll.set_camera.argtypes = [c_void_p, c_float, c_float, c_float,
                                        c_float, c_float, c_int32, c_float, c_float, c_float, c_int32, c_float, c_float, c_int32]

_renderengine_dll.get_camera.argtypes = [c_void_p,
                                        POINTER(c_float), POINTER(c_float), POINTER(c_float),
                                        POINTER(c_float), POINTER(c_float), POINTER(c_int32),
                                        POINTER(c_float), POINTER(c_float), POINTER(c_float),
                                        POINTER(c_int32), POINTER(c_float), POINTER(c_float), POINTER(c_int32)]

# Rendering operations
_renderengine_dll.draw_texture.argtypes = []

# Statistics
_renderengine_dll.get_current_samples.restype = c_int32
_renderengine_dll.get_remote_fps.restype = c_float
_renderengine_dll.get_local_fps.restype = c_float

# Reset
_renderengine_dll.reset.argtypes = []

# Data transfer
_renderengine_dll.send_braas_hpc_renderengine_data_render.argtypes = [c_char_p, c_int32]
_renderengine_dll.recv_braas_hpc_renderengine_data.argtypes = [c_char_p, c_int32]

# Range queries
_renderengine_dll.get_braas_hpc_renderengine_range.argtypes = [c_void_p, c_void_p, c_void_p]
_renderengine_dll.set_braas_hpc_renderengine_range.argtypes = [c_void_p, c_void_p, c_void_p, c_int32, c_float]

# Texture operations
_renderengine_dll.get_texture_id.restype = c_int32

# Error handling
_renderengine_dll.com_error.restype = c_int32

# GPU Buffer access (a device pointer: 64 bit, c_ulong is only 32 bit on Windows)
_renderengine_dll.get_gpu_buffer.restype = ctypes.c_ulonglong

# Resolution operations
_renderengine_dll.get_width.restype = c_int32
_renderengine_dll.get_height.restype = c_int32

# Stream codecs / color management (optional - older libraries do not export them)
CODEC_LEGACY = 0        # original protocol (raw pixels or GPUJPEG, see set_pixsize/enable_gpujpeg)
CODEC_RAW_HALF = 1      # half4 scene linear, uncompressed
CODEC_LHC = 2           # half4 scene linear, LHC GPU codec (lossless / near lossless)
CODEC_JPEG_DISPLAY = 3  # server side color management + GPUJPEG (display referred)

_has_stream_api = hasattr(_renderengine_dll, "set_stream_codec")
if _has_stream_api:
    _renderengine_dll.set_stream_codec.argtypes = [c_int32, c_int32]
    _renderengine_dll.set_stream_codec.restype = c_int32
    _renderengine_dll.get_stream_codec.restype = c_int32
    _renderengine_dll.set_color_management.argtypes = [c_char_p, c_char_p, c_char_p, c_float, c_float]
    _renderengine_dll.is_display_referred.restype = c_int32
    _renderengine_dll.get_last_frame_size.restype = ctypes.c_ulonglong

# Pixel format negotiation / build information (optional - older libraries do not export them)
PIXSIZE_AUTO = 0  # set_pixsize(PIXSIZE_AUTO): follow the pixel format announced by the server

# get_pixel_format_source()
PIXFMT_SOURCE_NONE = 0          # no frame received yet
PIXFMT_SOURCE_ANNOUNCED = 1     # announced by the server
PIXFMT_SOURCE_FRAME_HEADER = 2  # frame protocol (stream codecs)
PIXFMT_SOURCE_CLIENT = 3        # older server without announcement: settings of the client
PIXFMT_SOURCE_DETECTED = 4      # older server without announcement: detected (Auto)

# get_build_features()
FEATURE_OPENGL = 1
FEATURE_GPUJPEG = 2
FEATURE_LHC = 4
FEATURE_HDR_BLOCK = 8
FEATURE_GPU = 16
FEATURE_PIXFMT_NEGOTIATION = 32
FEATURE_COPY_PIXELS = 64

_has_negotiation_api = hasattr(_renderengine_dll, "get_build_features")
if _has_negotiation_api:
    _renderengine_dll.get_build_features.restype = c_int32
    _renderengine_dll.get_pixel_format_source.restype = c_int32
    _renderengine_dll.get_last_error_message.restype = c_char_p

####################################################################################################
# Public API - Expose the DLL functions

# Basic rendering functions
resize = _renderengine_dll.resize
set_resolution = _renderengine_dll.set_resolution
set_frame = _renderengine_dll.set_frame

# Pixel operations
get_pixels = _renderengine_dll.get_pixels
set_pixels = _renderengine_dll.set_pixels

# Network communication
recv_pixels_data = _renderengine_dll.recv_pixels_data
send_pixels_data = _renderengine_dll.send_pixels_data
send_cam_data = _renderengine_dll.send_cam_data
recv_cam_data = _renderengine_dll.recv_cam_data
set_timestep = _renderengine_dll.set_timestep

# Pixel size operations
set_pixsize = _renderengine_dll.set_pixsize
get_pixsize = _renderengine_dll.get_pixsize

# GPU JPEG operations
enable_gpujpeg = _renderengine_dll.enable_gpujpeg
is_gpujpeg = _renderengine_dll.is_gpujpeg

# Server/Client connection
client_init = _renderengine_dll.client_init
server_init = _renderengine_dll.server_init
client_close_connection = _renderengine_dll.client_close_connection
server_close_connection = _renderengine_dll.server_close_connection

# Camera operations
set_camera = _renderengine_dll.set_camera
get_camera = _renderengine_dll.get_camera

# Rendering operations
draw_texture = _renderengine_dll.draw_texture

# Statistics
get_current_samples = _renderengine_dll.get_current_samples
get_remote_fps = _renderengine_dll.get_remote_fps
get_local_fps = _renderengine_dll.get_local_fps

# Reset
reset = _renderengine_dll.reset

# Data transfer
send_braas_hpc_renderengine_data_render = _renderengine_dll.send_braas_hpc_renderengine_data_render
recv_braas_hpc_renderengine_data = _renderengine_dll.recv_braas_hpc_renderengine_data

# Range queries
get_braas_hpc_renderengine_range = _renderengine_dll.get_braas_hpc_renderengine_range
set_braas_hpc_renderengine_range = _renderengine_dll.set_braas_hpc_renderengine_range

# Texture operations
get_texture_id = _renderengine_dll.get_texture_id

# Error handling
com_error = _renderengine_dll.com_error

# GPU Buffer access
get_gpu_buffer = _renderengine_dll.get_gpu_buffer

# Resolution operations
get_width = _renderengine_dll.get_width
get_height = _renderengine_dll.get_height

# Stream codecs / color management
# These wrappers also work with older libraries without the stream API (legacy protocol only).
def has_stream_api():
    """Return True if the loaded library supports the stream codecs (frame protocol)."""
    return _has_stream_api

def set_stream_codec(codec, quality=0):
    """Select the stream codec (CODEC_*) and its quality; call before client_init().

    Returns 0 on success, -1 if the codec is not supported by the library.
    """
    if not _has_stream_api:
        return -1 if codec != CODEC_LEGACY else 0
    return _renderengine_dll.set_stream_codec(int(codec), int(quality))

def get_stream_codec():
    """Return the selected stream codec (CODEC_LEGACY for older libraries)."""
    return _renderengine_dll.get_stream_codec() if _has_stream_api else CODEC_LEGACY

def set_color_management(display, view, look, exposure, gamma):
    """Pass Blender's scene color management to the server (used by CODEC_JPEG_DISPLAY)."""
    if _has_stream_api:
        _renderengine_dll.set_color_management(str(display).encode(), str(view).encode(), str(look).encode(),
                                               float(exposure), float(gamma))

def is_display_referred():
    """Return 1 if the last frame was already color managed by the server (draw it without OCIO)."""
    return _renderengine_dll.is_display_referred() if _has_stream_api else 0

def get_last_frame_size():
    """Return the payload size in bytes of the last received frame (0 if unknown)."""
    return _renderengine_dll.get_last_frame_size() if _has_stream_api else 0

# Pixel format negotiation / build information
# These wrappers also work with older libraries (no negotiation: the pixel size has to match the server).
def has_pixel_format_negotiation():
    """Return True if the library follows the pixel format announced by the server (set_pixsize(0) = Auto)."""
    return _has_negotiation_api

def get_build_features():
    """Return the FEATURE_* bit mask of the library (estimated for older libraries)."""
    if _has_negotiation_api:
        return _renderengine_dll.get_build_features()
    # older libraries: get_texture_id() is -1 when built without OpenGL (WITH_CLIENT_EPOXY=OFF)
    return FEATURE_OPENGL if _renderengine_dll.get_texture_id() != -1 else 0

def has_opengl():
    """Return True if the library can draw the frames (draw_texture) - built with WITH_CLIENT_EPOXY."""
    return (get_build_features() & FEATURE_OPENGL) != 0

# Drawing with any GPU API: the caller copies the frames (copy_pixels) instead of draw_texture()
_has_copy_pixels_api = hasattr(_renderengine_dll, "copy_pixels")
if _has_copy_pixels_api:
    _renderengine_dll.set_opengl_display.argtypes = [c_int32]
    _renderengine_dll.copy_pixels.argtypes = [c_void_p, ctypes.c_ulonglong, POINTER(c_int32), POINTER(c_int32),
                                              POINTER(c_int32)]
    _renderengine_dll.copy_pixels.restype = c_int32
    _renderengine_dll.get_frame_counter.restype = ctypes.c_ulonglong

def has_copy_pixels():
    """Return True if the frames can be copied with copy_pixels() and drawn with any GPU API."""
    return _has_copy_pixels_api

def set_opengl_display(enabled):
    """False: the library does not call OpenGL, the caller draws the frames (copy_pixels). Call before client_init."""
    if _has_copy_pixels_api:
        _renderengine_dll.set_opengl_display(1 if enabled else 0)

def copy_pixels(pixels, size):
    """Copy the last frame into pixels (address, size in bytes).

    Return (result, width, height, pixel_bits): result 0 = copied, 1 = size too small, -1 = no frame yet.
    The frame is RGBA with pixel_bits 8 (unsigned byte), 16 (half float) or 32 (float) per channel,
    bottom row first.
    """
    width, height, bits = c_int32(0), c_int32(0), c_int32(0)
    result = _renderengine_dll.copy_pixels(pixels, size, ctypes.byref(width), ctypes.byref(height),
                                           ctypes.byref(bits))
    return result, width.value, height.value, bits.value

def get_frame_counter():
    """Return the number of frames received on the current connection."""
    return _renderengine_dll.get_frame_counter() if _has_copy_pixels_api else 0

def get_pixel_format_source():
    """Return where the pixel format of the current connection comes from (PIXFMT_SOURCE_*)."""
    return _renderengine_dll.get_pixel_format_source() if _has_negotiation_api else PIXFMT_SOURCE_CLIENT

def get_last_error_message():
    """Return the last connection/protocol error as a message for the user ("" = none)."""
    if not _has_negotiation_api:
        return ""
    message = _renderengine_dll.get_last_error_message()
    return message.decode("utf-8", "replace") if message else ""

####################################################################################################
# Module exports
__all__ = [
    # Basic rendering functions
    'resize',
    'set_resolution',
    'set_frame',
    # Pixel operations
    'get_pixels',
    'set_pixels',
    # Network communication
    'recv_pixels_data',
    'send_pixels_data',
    'send_cam_data',
    'recv_cam_data',
    'set_timestep',
    # Pixel size operations
    'set_pixsize',
    'get_pixsize',
    # GPU JPEG operations
    'enable_gpujpeg',
    'is_gpujpeg',
    # Server/Client connection
    'client_init',
    'server_init',
    'client_close_connection',
    'server_close_connection',
    # Camera operations
    'set_camera',
    'get_camera',
    # Rendering operations
    'draw_texture',
    # Statistics
    'get_current_samples',
    'get_remote_fps',
    'get_local_fps',
    # Reset
    'reset',
    # Data transfer
    'send_braas_hpc_renderengine_data_render',
    'recv_braas_hpc_renderengine_data',
    # Range queries
    'get_braas_hpc_renderengine_range',
    'set_braas_hpc_renderengine_range',
    # Texture operations
    'get_texture_id',
    # Error handling
    'com_error',
    # GPU Buffer access
    'get_gpu_buffer',
    # Resolution operations
    'get_width',
    'get_height',
    # Stream codecs / color management
    'CODEC_LEGACY',
    'CODEC_RAW_HALF',
    'CODEC_LHC',
    'CODEC_JPEG_DISPLAY',
    'has_stream_api',
    'set_stream_codec',
    'get_stream_codec',
    'set_color_management',
    'is_display_referred',
    'get_last_frame_size',
    # Pixel format negotiation / build information
    'PIXSIZE_AUTO',
    'PIXFMT_SOURCE_NONE',
    'PIXFMT_SOURCE_ANNOUNCED',
    'PIXFMT_SOURCE_FRAME_HEADER',
    'PIXFMT_SOURCE_CLIENT',
    'PIXFMT_SOURCE_DETECTED',
    'FEATURE_OPENGL',
    'FEATURE_GPUJPEG',
    'FEATURE_LHC',
    'FEATURE_HDR_BLOCK',
    'FEATURE_GPU',
    'FEATURE_PIXFMT_NEGOTIATION',
    'FEATURE_COPY_PIXELS',
    'has_pixel_format_negotiation',
    'get_build_features',
    'has_opengl',
    'has_copy_pixels',
    'set_opengl_display',
    'copy_pixels',
    'get_frame_counter',
    'get_pixel_format_source',
    'get_last_error_message',
]

