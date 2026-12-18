// #####################################################################################################################
// # Copyright(C) 2011-2026 IT4Innovations National Supercomputing Center, VSB - Technical University of Ostrava
// #
// # This program is free software : you can redistribute it and/or modify
// # it under the terms of the GNU General Public License as published by
// # the Free Software Foundation, either version 3 of the License, or
// # (at your option) any later version.
// #
// # This program is distributed in the hope that it will be useful,
// # but WITHOUT ANY WARRANTY; without even the implied warranty of
// # MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.See the
// # GNU General Public License for more details.
// #
// # You should have received a copy of the GNU General Public License
// # along with this program.  If not, see <https://www.gnu.org/licenses/>.
// #
// #####################################################################################################################

#ifndef __BRAAS_HPC_API_H__
#define __BRAAS_HPC_API_H__

#if defined(__APPLE__)
#	define BRAAS_HPC_EXPORT_DLL
#	define BRAAS_HPC_EXPORT_STD
#elif defined(_WIN32)
#	ifdef braas_hpc_renderengine_EXPORTS
#		define BRAAS_HPC_EXPORT_DLL __declspec(dllexport)
#	else
#		define BRAAS_HPC_EXPORT_DLL __declspec(dllimport)
#	endif
#	define BRAAS_HPC_EXPORT_STD __stdcall
#else
#	define BRAAS_HPC_EXPORT_DLL
#	define BRAAS_HPC_EXPORT_STD
#endif

// get_build_features()
#define RENDERENGINE_FEATURE_OPENGL 1                  // WITH_CLIENT_EPOXY: draw_texture() works
#define RENDERENGINE_FEATURE_GPUJPEG 2                 // WITH_CLIENT_GPUJPEG
#define RENDERENGINE_FEATURE_LHC 4                     // WITH_CLIENT_LHC
#define RENDERENGINE_FEATURE_HDR_BLOCK 8               // WITH_CLIENT_HDR_BLOCK_CODEC
#define RENDERENGINE_FEATURE_GPU 16                    // CUDA/HIP buffers
#define RENDERENGINE_FEATURE_PIXFMT_NEGOTIATION 32     // renderengine_pixel_format
#define RENDERENGINE_FEATURE_COPY_PIXELS 64            // copy_pixels(): draw the frames with any GPU API

#ifdef __cplusplus
extern "C"
{
#endif

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD resize(int width, int height);
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_resolution(int width, int height);
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_frame(int frame);

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD get_pixels(void* pixels);
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_pixels(void* pixels, bool device);
	BRAAS_HPC_EXPORT_DLL unsigned long long int BRAAS_HPC_EXPORT_STD get_gpu_buffer();

	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD recv_pixels_data();
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD send_pixels_data();
	
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD send_cam_data();
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD recv_cam_data();

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_timestep(int timestep);

	// 8, 16 or 32 bit RGBA channels; 0 = Auto (client: follow the server, see get_pixel_format_source())
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_pixsize(int ps);
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_pixsize();
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD enable_gpujpeg(int enabled);
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD is_gpujpeg();

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD client_init(const char *server, int port, int w, int h);
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD server_init(const char* server, int port, int w, int h);

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD client_close_connection();
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD server_close_connection();

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_camera(void *view_martix,
														  float lens,
														  float nearclip,
														  float farclip,
														  float sensor_width,
														  float sensor_height,
														  int sensor_fit,
														  float view_camera_zoom,
														  float view_camera_offset0,
														  float view_camera_offset1,
														  int use_view_camera,
														  float shift_x,
														  float shift_y,
														  int view_perspective);

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD get_camera(void* view_martix,
		float* lens,
		float* nearclip,
		float* farclip,
		float* sensor_width,
		float* sensor_height,
		int* sensor_fit,
		float* view_camera_zoom,
		float* view_camera_offset0,
		float* view_camera_offset1,
		int* use_view_camera,
		float* shift_x,
		float* shift_y,
		int* view_perspective);

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD draw_texture();

	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_current_samples();
	BRAAS_HPC_EXPORT_DLL float BRAAS_HPC_EXPORT_STD get_remote_fps();
	BRAAS_HPC_EXPORT_DLL float BRAAS_HPC_EXPORT_STD get_local_fps();

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD reset();

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD  send_braas_hpc_renderengine_data_render(const char* data, int size);
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD  recv_braas_hpc_renderengine_data(const char* data, int size);

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD  get_braas_hpc_renderengine_range(
		void* world_bounds_spatial_lower,
		void* world_bounds_spatial_upper,
		void* scalars_range);

	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD  set_braas_hpc_renderengine_range(
		void* world_bounds_spatial_lower,
		void* world_bounds_spatial_upper,
		void* scalars_range,
		int samples,
		float fps
		);

	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_texture_id();

	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD com_error();

	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_width();
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_height();

	// Pixel stream codec requested from the server (RENDERENGINE_CODEC_* in renderengine_data.h).
	// quality: LHC mantissa bits 1..10 (10 = lossless), JPEG 1..100, 0 = default.
	// Sets the texture format too, call before client_init(). Returns 0 on success.
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD set_stream_codec(int codec, int quality);
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_stream_codec();

	// Blender color management applied by the server for RENDERENGINE_CODEC_JPEG_DISPLAY.
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_color_management(const char* display,
		const char* view, const char* look, float exposure, float gamma);

	// 1 if the last received frame is already display referred (draw it without OCIO).
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD is_display_referred();

	// Compressed size of the last received frame in bytes (non-legacy codecs).
	BRAAS_HPC_EXPORT_DLL unsigned long long BRAAS_HPC_EXPORT_STD get_last_frame_size();

	// Pixel format negotiation (client). set_pixsize(0) = Auto: follow the pixel format the server
	// announces in front of every frame (renderengine_pixel_format). With 8/16/32 the client still
	// follows a server that announces its format; the setting is used for older servers only.
	// Where the pixel format of the current connection comes from:
	// 0 = no frame yet, 1 = announced by the server, 2 = frame header (stream codecs),
	// 3 = older server, settings of the client, 4 = older server, detected (Auto).
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_pixel_format_source();

	// Last connection/protocol error as a message for the user ("" = none).
	BRAAS_HPC_EXPORT_DLL const char* BRAAS_HPC_EXPORT_STD get_last_error_message();

	// Compile time features of the library (RENDERENGINE_FEATURE_* bit mask).
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD get_build_features();

	// Drawing without the OpenGL texture of the library (e.g. Blender with the Metal or Vulkan GPU
	// backend): set_opengl_display(0) before client_init() keeps the library from calling OpenGL,
	// the caller copies the last frame with copy_pixels() and draws it itself.
	BRAAS_HPC_EXPORT_DLL void BRAAS_HPC_EXPORT_STD set_opengl_display(int enabled);
	// Copies the last frame (RGBA, pixel_bits 8 = unsigned byte, 16 = half float, 32 = float per
	// channel, bottom row first) into pixels. Returns 0 on success, 1 if size (bytes) is too small,
	// -1 if there is no frame yet; width, height and pixel_bits are set in any case.
	BRAAS_HPC_EXPORT_DLL int BRAAS_HPC_EXPORT_STD copy_pixels(void* pixels, unsigned long long size,
		int* width, int* height, int* pixel_bits);
	// Number of frames received on the current connection (a new frame changes it)
	BRAAS_HPC_EXPORT_DLL unsigned long long BRAAS_HPC_EXPORT_STD get_frame_counter();


#ifdef __cplusplus
}
#endif
#endif
