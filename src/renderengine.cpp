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

#include "renderengine_api.h"
#include "renderengine_data.h"

//#ifdef _WIN32
//#	include <glad/glad.h>
//#endif
#ifdef WITH_CLIENT_EPOXY
#	include <epoxy/gl.h>
#	if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
#		if defined(__HIP_PLATFORM_AMD__)
#			include <hip/hip_runtime.h>
#			include <hip/hip_gl_interop.h>
#		else
#			include <cuda_gl_interop.h>
#			include <cuda_runtime.h>
#		endif
#	endif
#else
#	if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
#		if defined(__HIP_PLATFORM_AMD__)
#			include <hip/hip_runtime.h>
#		elif defined(GPUJPEG_USE_SYCL)
			// SYCL backend - no runtime header needed here
#		else
#			include <cuda_runtime.h>
#		endif
#	endif
#endif

#ifdef WITH_CLIENT_HDR_BLOCK_CODEC
#include "hdr_block_codec.h"
#endif

#include "renderengine_tcp.h"

#include <iostream>
#include <string.h>
#include <string>
#include <stdlib.h>
//#include <vector>

// Platform-specific timing includes
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach/mach_time.h>
#else
#include <time.h>
#endif

#include <chrono>
#include <thread>
#include <mutex>
#include <vector>

#include <cstdint>
#include <type_traits>

static_assert(std::is_standard_layout_v<renderengine_cam>,
	"renderengine_cam must be standard layout");

static_assert(std::is_trivially_copyable_v<renderengine_cam>,
	"renderengine_cam must be trivially copyable");

static_assert(alignof(renderengine_cam) == 16,
	"renderengine_cam must be 16-byte aligned");

static_assert(sizeof(renderengine_cam) % 16 == 0,
	"renderengine_cam size must be multiple of 16");

static_assert(std::is_standard_layout_v<renderengine_data>,
	"renderengine_data must be standard layout");

static_assert(std::is_trivially_copyable_v<renderengine_data>,
	"renderengine_data must be trivially copyable");

static_assert(alignof(renderengine_data) == 16,
	"renderengine_data must be 16-byte aligned");

static_assert(sizeof(renderengine_data) % 16 == 0,
	"renderengine_data size must be multiple of 16");

static_assert(alignof(renderengine_data) == 16,
	"renderengine_data must be 16-byte aligned");

static_assert(std::is_standard_layout_v<BRaaSHPCDataState>,
	"BRaaSHPCDataState must be standard layout");

static_assert(std::is_trivially_copyable_v<BRaaSHPCDataState>,
	"BRaaSHPCDataState must be trivially copyable");

static_assert(alignof(BRaaSHPCDataState) == 16,
	"BRaaSHPCDataState must be 16-byte aligned");

static_assert(sizeof(BRaaSHPCDataState) % 16 == 0,
	"BRaaSHPCDataState size must be multiple of 16");

static_assert(alignof(BRaaSHPCDataState) == 16,
	"BRaaSHPCDataState must be 16-byte aligned");


#define TCP_PIX_SIZE_F32 sizeof(float)
#define TCP_PIX_SIZE_U16 sizeof(unsigned short)
#define TCP_PIX_SIZE_U8 sizeof(unsigned char)

#ifdef WITH_CLIENT_HDR_BLOCK_CODEC
size_t PIX_SIZE = TCP_PIX_SIZE_U16;
#else
size_t PIX_SIZE = TCP_PIX_SIZE_U8;
#endif

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC)
bool USE_GPUJPEG = true;
#else
bool USE_GPUJPEG = false;
#endif

// largest width/height accepted from the peer (recv_cam_data)
#define RENDERENGINE_MAX_RESOLUTION 32768

#define CHECK_MAGIC_NUMBER(data) \
	if ((data).magic_number != 999) { \
		std::cerr << "Magic number mismatch! (" << __FILE__ << ":" << __LINE__ << ")" << std::endl; \
	} \

//////////////////////////

#ifdef _WIN32
int setenv(const char* name, const char* value, int overwrite)
{
	int errcode = 0;
	if (!overwrite) {
		size_t envsize = 0;
		errcode = getenv_s(&envsize, NULL, 0, name);
		if (errcode || envsize)
			return errcode;
	}
	return _putenv_s(name, value);
}
#endif

TcpConnection tcpConnection;

//unsigned int g_renderengine_data.width = 2;
//unsigned int g_renderengine_data.height = 1;

unsigned char* g_pixels_buf = NULL;
void* g_pixels_buf_d = NULL;
void* g_pixels_buf_recv_d = NULL;

#ifdef WITH_CLIENT_EPOXY
GLuint g_bufferId;   // ID of PBO
GLuint g_textureId;  // ID of texture
#endif

renderengine_data g_renderengine_data;
renderengine_data g_renderengine_data_recv;
BRaaSHPCDataState g_hs_data_state;
renderengine_frame_header g_frame_header;  // last received frame (non-legacy codecs)
bool g_pixels_on_device = false;           // where set_pixels() stored the last frame
size_t g_alloc_pix_size = 0;               // PIX_SIZE the buffers/texture were allocated with

double g_previousTime[3] = { 0, 0, 0 };
int g_frameCount[3] = { 0, 0, 0 };
char fname[1024];

float g_right_eye = 0.035f;

struct stl_tri;
stl_tri* polys = NULL;
size_t polys_size = 0;

//int current_samples = 0;

int active_gpu = 1;
float local_fps = 0;

// Pixel format negotiation (client side, see renderengine_pixel_format)
#define PIXFMT_SOURCE_NONE 0           // no frame received yet on this connection
#define PIXFMT_SOURCE_ANNOUNCED 1      // the server announced its pixel format
#define PIXFMT_SOURCE_FRAME_HEADER 2   // frame protocol (stream codecs): the frame header describes it
#define PIXFMT_SOURCE_CLIENT 3         // older server without announcement: the settings of the client
#define PIXFMT_SOURCE_DETECTED 4       // older server without announcement: detected by the client (Auto)

bool g_pixsize_auto = false;           // set_pixsize(0): follow the server
size_t g_pixsize_manual = PIX_SIZE;    // set_pixsize(8/16/32): used for servers without announcement
bool g_gpujpeg_manual = USE_GPUJPEG;   // enable_gpujpeg(): used for servers without announcement
int g_pixfmt_source = PIXFMT_SOURCE_NONE;
bool g_verify_legacy_guess = false;    // Auto + older server: check that the guessed frame size was right
std::string g_last_error;              // last protocol error, for the user interface

// buffers/texture are reallocated by the render thread (pixel format of the server) and used by the
// drawing thread
std::recursive_mutex g_buffers_mutex;

// set_opengl_display(0): the caller draws the frames itself (copy_pixels), no OpenGL calls
bool g_opengl_display = true;
// frames received on the current connection (copy_pixels() callers upload only new frames)
unsigned long long g_frame_counter = 0;

#ifdef WITH_CLIENT_EPOXY
// what the GL texture and PBO were allocated for (draw_texture() follows the buffers lazily)
bool g_gl_allocated = false;
int g_gl_width = 0;
int g_gl_height = 0;
size_t g_gl_pix_size = 0;
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
// CUDA-OpenGL interop: not available when the OpenGL context is not on the NVIDIA GPU (e.g. a display
// GPU of another vendor or software OpenGL), then the frames go to the PBO through the CPU
bool g_gl_interop = false;
bool g_gl_interop_reported = false;
std::vector<char> g_gl_staging;
#endif
#endif

static void set_last_error(const std::string& message)
{
	g_last_error = message;
	fprintf(stderr, "BRaaS-HPC renderengine: %s\n", message.c_str());
}

/////////////////////////
// Platform-specific high-resolution timer
static double get_current_time()
{
#ifdef _WIN32
	// Windows: Use QueryPerformanceCounter
	static LARGE_INTEGER frequency;
	static bool initialized = false;
	if (!initialized) {
		QueryPerformanceFrequency(&frequency);
		initialized = true;
	}
	LARGE_INTEGER counter;
	QueryPerformanceCounter(&counter);
	return (double)counter.QuadPart / (double)frequency.QuadPart;
#elif defined(__APPLE__)
	// macOS: Use mach_absolute_time
	static mach_timebase_info_data_t timebase;
	static bool initialized = false;
	if (!initialized) {
		mach_timebase_info(&timebase);
		initialized = true;
	}
	uint64_t time = mach_absolute_time();
	return (double)time * (double)timebase.numer / (double)timebase.denom / 1e9;
#else
	// Linux: Use clock_gettime with CLOCK_MONOTONIC
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
#endif
}

void displayFPS(int type, int tot_samples = 0)
{
	double currentTime = get_current_time();
	g_frameCount[type]++;

	local_fps = (double)g_frameCount[type] / (currentTime - g_previousTime[type]);

	if (currentTime - g_previousTime[type] >= 3.0)
	{		
		if (local_fps > 0.01)
		{
			char sTemp[1024];

			//int* samples = (int*)&g_renderengine_data.step_samples;

			sprintf(sTemp,
				"FPS: %.2f, Total Samples: %d, Res: %d x %d",
				local_fps,
				tot_samples,
				g_renderengine_data.width,
				g_renderengine_data.height);
			printf("%s\n", sTemp);
		}
		g_frameCount[type] = 0;
		g_previousTime[type] = get_current_time();
	}
}
//////////////////////////
void check_exit()
{
}

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)

// GPU abstraction macros
#if defined(__HIP_PLATFORM_AMD__)
	#define gpuError_t hipError_t
	#define gpuSuccess hipSuccess
	#define gpuSetDevice hipSetDevice
	#define gpuGetErrorName hipGetErrorName
	#define gpuGetErrorString hipGetErrorString
	#define gpuGLRegisterBufferObject hipGLRegisterBufferObject
	#define gpuMalloc hipMalloc
	#define gpuFree hipFree
	#define gpuFreeHost hipHostFree
	#define gpuHostAlloc hipHostMalloc
	#define gpuHostAllocMapped hipHostMallocMapped
	#define gpuMemcpy hipMemcpy
	#define gpuMemcpyHostToDevice hipMemcpyHostToDevice
	#define gpuMemcpyDeviceToDevice hipMemcpyDeviceToDevice
	#define gpuMemcpyDeviceToHost hipMemcpyDeviceToHost
#elif defined(GPUJPEG_USE_SYCL)
	// For SYCL, use the gpujpeg device compatibility layer
	// Forward declare the functions we need from gpujpeg
	typedef int gpuError_t;
	#define gpuSuccess 0
	extern "C" {
		gpuError_t gpuSetDevice(int device);
		gpuError_t gpuMalloc(void** ptr, size_t size);
		gpuError_t gpuFree(void* ptr);
		gpuError_t gpuFreeHost(void* ptr);
		gpuError_t gpuMallocHost(void** ptr, size_t size);
		gpuError_t gpuMemcpy(void* dst, const void* src, size_t count, int kind);
		const char* gpuGetErrorString(gpuError_t error);
	}
	// Define any missing macros for SYCL
	#define gpuGetErrorName(err) "SYCL_ERROR"
	#define gpuGLRegisterBufferObject(buffer) (0)
	// Use gpuMallocHost as the equivalent of gpuHostAlloc for SYCL
	#define gpuHostAlloc(ptr, size, flags) gpuMallocHost(ptr, size)
	#define gpuHostAllocMapped 0
	// Define memory copy kinds as constants (matching gpujpeg_device_compat.h enum values)
	#define gpuMemcpyHostToDevice 1
	#define gpuMemcpyDeviceToDevice 3
	#define gpuMemcpyDeviceToHost 2
#else
	#define gpuError_t cudaError_t
	#define gpuSuccess cudaSuccess
	#define gpuSetDevice cudaSetDevice
	#define gpuGetErrorName cudaGetErrorName
	#define gpuGetErrorString cudaGetErrorString
	#define gpuGLRegisterBufferObject cudaGLRegisterBufferObject
	#define gpuMalloc cudaMalloc
	#define gpuFree cudaFree
	#define gpuFreeHost cudaFreeHost
	#define gpuHostAlloc cudaHostAlloc
	#define gpuHostAllocMapped cudaHostAllocMapped
	#define gpuMemcpy cudaMemcpy
	#define gpuMemcpyHostToDevice cudaMemcpyHostToDevice
	#define gpuMemcpyDeviceToDevice cudaMemcpyDeviceToDevice
	#define gpuMemcpyDeviceToHost cudaMemcpyDeviceToHost
#endif

#define cuda_assert(stmt) \
  { \
    if (stmt != gpuSuccess) { \
      char err[1024]; \
      snprintf(err, sizeof(err), \
              "CUDA error: %s: %s in %s, line %d", \
              gpuGetErrorName(stmt), \
              gpuGetErrorString(stmt), \
              #stmt, \
              __LINE__); \
      std::string message(err); \
      fprintf(stderr, "%s\n", message.c_str()); \
      check_exit(); \
    } \
  } \
  (void)0

bool gpu_error_(gpuError_t result, const std::string& stmt)
{
	if (result == gpuSuccess)
		return false;

	char err[1024];
	snprintf(err, sizeof(err),
		"CUDA error at %s: %s: %s",
		stmt.c_str(),
		gpuGetErrorName(result),
		gpuGetErrorString(result));
	std::string message(err);
	fprintf(stderr, "%s\n", message.c_str());
	return true;
}

#define gpu_error(stmt) gpu_error_(stmt, #stmt)

void gpu_error_message(const std::string& message)
{
	fprintf(stderr, "%s\n", message.c_str());
}

//#else
//#	define cuda_assert(stmt) ((void)0)
//#   define gpu_error_(result, stmt) false
#endif

void cuda_set_device()
{
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	cuda_assert(gpuSetDevice(0));
#endif
}

#ifdef WITH_CLIENT_EPOXY
// GL texture + PBO for the current size and texel size (needs the GL context of the caller)
static void setup_gl()
{
	GLuint pboIds[1];      // IDs of PBO
	GLuint textureIds[1];  // ID of texture

	glGenTextures(1, textureIds);
	g_textureId = textureIds[0];

	glBindTexture(GL_TEXTURE_2D, g_textureId);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

	if (PIX_SIZE == TCP_PIX_SIZE_F32) {
		glTexImage2D(GL_TEXTURE_2D,
			0,
			GL_RGBA32F,
			g_renderengine_data.width,
			g_renderengine_data.height,
			0,
			GL_RGBA,
			GL_FLOAT,
			NULL);
	}
	else if (PIX_SIZE == TCP_PIX_SIZE_U16) {
		glTexImage2D(GL_TEXTURE_2D,
			0,
			GL_RGBA16F,
			g_renderengine_data.width,
			g_renderengine_data.height,
			0,
			GL_RGBA,
			GL_HALF_FLOAT,
			NULL);
	}
	else { // TCP_PIX_SIZE_U8
		glTexImage2D(GL_TEXTURE_2D,
			0,
			GL_RGBA,
			g_renderengine_data.width,
			g_renderengine_data.height,
			0,
			GL_RGBA,
			GL_UNSIGNED_BYTE,
			NULL);
	}

	glBindTexture(GL_TEXTURE_2D, 0);

	glGenBuffers(1, pboIds);
	g_bufferId = pboIds[0];

	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, g_bufferId);

	glBufferData(GL_PIXEL_UNPACK_BUFFER,
		(size_t)g_renderengine_data.width * g_renderengine_data.height * 4 * PIX_SIZE,
		0,
		GL_DYNAMIC_COPY);

	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	g_gl_interop = !gpu_error(gpuGLRegisterBufferObject(g_bufferId));
	if (!g_gl_interop && !g_gl_interop_reported) {
		g_gl_interop_reported = true;
		printf("CUDA-OpenGL interop is not available (the OpenGL context is not on the NVIDIA GPU): "
			"the frames are copied to the texture through the CPU\n");
	}
#endif

	g_gl_allocated = true;
	g_gl_width = g_renderengine_data.width;
	g_gl_height = g_renderengine_data.height;
	g_gl_pix_size = PIX_SIZE;
}

static void free_gl()
{
	if (!g_gl_allocated)
		return;

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	if (g_gl_interop)
		cuda_assert(cudaGLUnregisterBufferObject(g_bufferId));
	g_gl_interop = false;
#endif
	glDeleteBuffers(1, &g_bufferId);
	glDeleteTextures(1, &g_textureId);
	g_gl_allocated = false;
}
#endif

void setup_texture(bool use_gl)
{
	cuda_set_device();

#ifdef WITH_CLIENT_EPOXY
	if (use_gl)
		setup_gl();
#endif

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	cuda_assert(gpuMalloc(&g_pixels_buf_recv_d, (size_t)g_renderengine_data.width * g_renderengine_data.height * 4 * PIX_SIZE));	
	printf("Setup texture %d x %d, Pointer: %zu (Size: %zu)\n", g_renderengine_data.width, g_renderengine_data.height, (size_t)g_pixels_buf_recv_d, (size_t)g_renderengine_data.width * g_renderengine_data.height * 4 * PIX_SIZE);
#endif
}

void free_texture(bool use_gl)
{
	cuda_set_device();

#ifdef WITH_CLIENT_EPOXY
	if (use_gl)
		free_gl();
#endif

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	printf("Free texture Pointer: %zu\n", (size_t)g_pixels_buf_recv_d);
	cuda_assert(gpuFree(g_pixels_buf_recv_d));
	g_pixels_buf_recv_d = NULL;
#endif	
}

void to_ortho(bool use_gl)
{
#ifdef WITH_CLIENT_EPOXY
	if (use_gl) {
		// set viewport to be the entire window
		glViewport(0, 0, (GLsizei)g_renderengine_data.width, (GLsizei)g_renderengine_data.height);

		// set orthographic viewing frustum
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();

		glOrtho(0, 1, 0, 1, -1, 1);

		//glOrtho(0, 0.5, 0, 1, -1, 1);
		//glOrtho(0.5, 1, 0, 1, -1, 1);

		// switch to modelview matrix in order to set scene
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
	}
#endif
}

void draw_texture_internal(bool use_gl)
{
	std::lock_guard<std::recursive_mutex> lock(g_buffers_mutex);
	cuda_set_device();
#ifdef WITH_CLIENT_EPOXY
	if (use_gl) {
		// the render thread reallocates the buffers when the server sends another pixel format:
		// (re)create the GL objects here, where the GL context is current
		if (!g_gl_allocated || g_gl_width != g_renderengine_data.width ||
			g_gl_height != g_renderengine_data.height || g_gl_pix_size != PIX_SIZE) {
			free_gl();
			setup_gl();
		}
		if (g_pixels_buf == NULL)
			return;

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
		const size_t frame_bytes = (size_t)g_renderengine_data.width * g_renderengine_data.height * 4 * PIX_SIZE;
		if (g_gl_interop) {
			cuda_assert(cudaGLMapBufferObject((void**)&g_pixels_buf_d, g_bufferId));
			cuda_assert(cudaMemcpy(g_pixels_buf_d, g_pixels_buf_recv_d, frame_bytes, cudaMemcpyDeviceToDevice));
			cuda_assert(cudaGLUnmapBufferObject(g_bufferId));
		}
		else {
			// the decoded frame is in the device buffer (the host buffer may hold compressed data)
			g_gl_staging.resize(frame_bytes);
			cuda_assert(gpuMemcpy(g_gl_staging.data(), g_pixels_buf_recv_d, frame_bytes, gpuMemcpyDeviceToHost));
			glBindBuffer(GL_PIXEL_UNPACK_BUFFER, g_bufferId);
			glBufferSubData(GL_PIXEL_UNPACK_BUFFER, 0, frame_bytes, g_gl_staging.data());
			glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
		}
#else
		// Without CUDA, copy from CPU buffer to PBO using OpenGL
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, g_bufferId);
		glBufferSubData(GL_PIXEL_UNPACK_BUFFER,
			0,
			(size_t)g_renderengine_data.width * g_renderengine_data.height * 4 * PIX_SIZE,
			g_pixels_buf);
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
#endif

		//download texture from pbo
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, g_bufferId);
		glBindTexture(GL_TEXTURE_2D, g_textureId);
//		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, g_renderengine_data.width, g_renderengine_data.height,
//			GL_RGBA,
//
//#ifdef TCP_PIX_SIZE_F32
//			GL_FLOAT,
//#elif defined(TCP_PIX_SIZE_U16)
//			GL_HALF_FLOAT,
//#else //TCP_PIX_SIZE_U8
//			GL_UNSIGNED_BYTE,
//#endif
//
//			NULL);
		if (PIX_SIZE == TCP_PIX_SIZE_F32) {
			glTexSubImage2D(GL_TEXTURE_2D,
				0,
				0,
				0,
				g_renderengine_data.width,
				g_renderengine_data.height,
				GL_RGBA,
				GL_FLOAT,
				NULL);
		}
		else if (PIX_SIZE == TCP_PIX_SIZE_U16) {
			glTexSubImage2D(GL_TEXTURE_2D,
				0,
				0,
				0,
				g_renderengine_data.width,
				g_renderengine_data.height,
				GL_RGBA,
				GL_HALF_FLOAT,
				NULL);
		}
		else { // TCP_PIX_SIZE_U8
			glTexSubImage2D(GL_TEXTURE_2D,
				0,
				0,
				0,
				g_renderengine_data.width,
				g_renderengine_data.height,
				GL_RGBA,
				GL_UNSIGNED_BYTE,
				NULL);
		}

		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, g_textureId);
		//glBindBuffer(GL_PIXEL_UNPACK_BUFFER, g_bufferId);
		////glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

		//return;

		////glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

		//// bind the texture and PBO
		//glBindTexture(GL_TEXTURE_2D, g_textureId);
		//glBindBuffer(GL_PIXEL_UNPACK_BUFFER, g_bufferId);

		//// copy pixels from PBO to texture object
		//// use offset instead of pointer.
		//glTexSubImage2D(GL_TEXTURE_2D,
		//	0,
		//	0,
		//	0,
		//	g_renderengine_data.width,
		//	g_renderengine_data.height,
		//	GL_RGBA,
		//	GL_UNSIGNED_BYTE,
		//	0);

		//glBindBuffer(GL_ARRAY_BUFFER, 0);
		//glBindTexture(GL_TEXTURE_2D, 0);
	}
#endif
}

void draw_texture() {
	draw_texture_internal(g_opengl_display);
}

//////////////////////////
void set_frame(int frame)
{
	g_renderengine_data.frame = frame;
}

void set_resolution(int width, int height)
{
	g_renderengine_data.width = width;
	g_renderengine_data.height = height;
}

void resize_internal(int width, int height, bool use_gl)
{
	// reallocate also when the texel size changed (e.g. another stream codec with the same viewport size)
	std::lock_guard<std::recursive_mutex> lock(g_buffers_mutex);

	if (width == g_renderengine_data.width && height == g_renderengine_data.height && g_pixels_buf &&
		g_alloc_pix_size == PIX_SIZE)
		return;

	cuda_set_device();

	if (g_pixels_buf)
	{		
		free_texture(use_gl);
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
		cuda_assert(gpuFreeHost(g_pixels_buf));
#else
		free(g_pixels_buf);
#endif
	}

	g_renderengine_data.width = width;
	g_renderengine_data.height = height;

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	cuda_assert(gpuHostAlloc((void**)&g_pixels_buf, (size_t)width * height * PIX_SIZE * 4, gpuHostAllocMapped));
#else
	g_pixels_buf = (unsigned char*)malloc((size_t)width * height * PIX_SIZE * 4);
#endif
	g_alloc_pix_size = PIX_SIZE;

	//int* size = (int*)&g_renderengine_data.width;
	//g_renderengine_data.width = width;
	//g_renderengine_data.height = height;
	setup_texture(use_gl);
}

void resize(int width, int height)
{
	resize_internal(width, height, g_opengl_display);
}

static_assert(sizeof(renderengine_frame_header) == 32, "renderengine_frame_header must be 32 bytes");
static_assert(sizeof(renderengine_pixel_format) == 32,
	"renderengine_pixel_format must have the size of renderengine_frame_header");

static const char* pixfmt_encoding_name(int encoding)
{
	switch (encoding) {
	case RENDERENGINE_ENCODING_RAW: return "raw";
	case RENDERENGINE_ENCODING_GPUJPEG: return "GPUJPEG";
	case RENDERENGINE_ENCODING_HDR_BLOCK: return "HDR block codec";
	default: return "unknown";
	}
}

// Client: reallocates the pixel buffers for another texel size. Runs in the render thread, the GL
// texture follows in draw_texture().
static void client_set_pix_size(size_t pix_size)
{
	if (pix_size == PIX_SIZE && g_alloc_pix_size == PIX_SIZE)
		return;

	std::lock_guard<std::recursive_mutex> lock(g_buffers_mutex);
	PIX_SIZE = pix_size;
	resize_internal(g_renderengine_data.width, g_renderengine_data.height, false);
}

// Client: payload of a legacy frame, encoded as PIX_SIZE / USE_GPUJPEG say
static void recv_legacy_payload()
{
	if (USE_GPUJPEG) {
#ifdef WITH_CLIENT_HDR_BLOCK_CODEC
		int format = HDR_BLOCK_CODEC_FORMAT;
#else
		int format = (int)PIX_SIZE * 8;
#endif
		tcpConnection.recv_gpujpeg(
			(char*)g_pixels_buf_recv_d, (char*)g_pixels_buf, g_renderengine_data.width, g_renderengine_data.height, format);
	}
	else {
		tcpConnection.recv_data_data((char*)g_pixels_buf,
			(size_t)g_renderengine_data.width * g_renderengine_data.height * PIX_SIZE * 4 /*, false*/);

#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
		if (!tcpConnection.is_error()) {
			cuda_assert(gpuMemcpy(g_pixels_buf_recv_d, //g_pixels_buf_d,
				g_pixels_buf,
				(size_t)g_renderengine_data.width * g_renderengine_data.height * PIX_SIZE * 4,
				gpuMemcpyHostToDevice));  // cudaMemcpyDefault gpuMemcpyHostToDevice
		}
#endif
	}
}

// Client: frame protocol (stream codecs), the header was read by recv_pixels_data()
static bool recv_frame_protocol(const renderengine_frame_header& header)
{
	char* payload = tcpConnection.recv_frame_payload(header);
	if (payload == NULL)
		return false;

	// follow the texel size the server actually sends (e.g. its fallback from the color managed
	// JPEG to raw half): otherwise every frame would be skipped and the viewport stays black
	if (header.width == g_renderengine_data.width && header.height == g_renderengine_data.height &&
		(header.pixel_bits == 8 || header.pixel_bits == 16) && (size_t)header.pixel_bits != PIX_SIZE * 8) {
		printf("Frame protocol: the server sends %d bit pixels (codec %d), switching from %d bit\n",
			header.pixel_bits, header.codec, (int)PIX_SIZE * 8);
		client_set_pix_size((size_t)header.pixel_bits / 8);
	}
	g_pixfmt_source = PIXFMT_SOURCE_FRAME_HEADER;

	char* dmem = NULL;
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	dmem = (char*)g_pixels_buf_recv_d;
#endif
	const int rc = tcpConnection.decode_frame(header, payload, dmem, (char*)g_pixels_buf,
		g_renderengine_data.width, g_renderengine_data.height, (int)PIX_SIZE * 8);
	g_frame_header = header;
	if (rc == 2) {
		// lost the temporal reference -> ask the server for a key frame with the next camera update
		g_renderengine_data.stream.request_keyframe = 1;
	}
	else if (rc == 0) {
		g_renderengine_data.stream.request_keyframe = 0;
	}
	return true;
}

// Client: legacy frame announced by renderengine_pixel_format
static bool recv_announced_legacy(const renderengine_pixel_format& pf)
{
	if ((pf.pixel_bits != 8 && pf.pixel_bits != 16 && pf.pixel_bits != 32) ||
		pf.encoding < RENDERENGINE_ENCODING_RAW || pf.encoding > RENDERENGINE_ENCODING_HDR_BLOCK ||
		pf.width < 0 || pf.height < 0 || pf.width > RENDERENGINE_MAX_RESOLUTION || pf.height > RENDERENGINE_MAX_RESOLUTION) {
		set_last_error("Invalid pixel format announced by the server (" + std::to_string(pf.pixel_bits) +
			" bit, encoding " + std::to_string(pf.encoding) + ").");
		tcpConnection.set_error();
		return false;
	}

	// can this library decode the payload?
	bool supported = pf.encoding == RENDERENGINE_ENCODING_RAW;
#if defined(WITH_CLIENT_GPUJPEG)
	supported = supported || pf.encoding == RENDERENGINE_ENCODING_GPUJPEG;
#elif defined(WITH_CLIENT_HDR_BLOCK_CODEC)
	supported = supported || pf.encoding == RENDERENGINE_ENCODING_HDR_BLOCK;
#endif
	if (!supported) {
		set_last_error(std::string("The server sends ") + pixfmt_encoding_name(pf.encoding) +
			" compressed frames, but this client library was built without it. Disable GPUJPEG on the server "
			"or use a client library built with WITH_CLIENT_GPUJPEG.");
		tcpConnection.set_error();
		return false;
	}

	if (pf.width != g_renderengine_data.width || pf.height != g_renderengine_data.height) {
		// frame of another size (should not happen in the lockstep protocol): drop it
		size_t size = (size_t)pf.width * pf.height * 4 * (pf.pixel_bits / 8);
		if (pf.encoding != RENDERENGINE_ENCODING_RAW) {
			size_t compressed = 0;
			tcpConnection.recv_data_data((char*)&compressed, sizeof(compressed));
			size = compressed;
		}
		printf("recv_pixels_data: skipping a frame of %d x %d (expected %d x %d)\n",
			pf.width, pf.height, g_renderengine_data.width, g_renderengine_data.height);
		tcpConnection.discard(size);
		return !tcpConnection.is_error();
	}

	const bool gpujpeg = pf.encoding != RENDERENGINE_ENCODING_RAW;
	if (g_pixfmt_source != PIXFMT_SOURCE_ANNOUNCED || (size_t)pf.pixel_bits != PIX_SIZE * 8 || gpujpeg != USE_GPUJPEG) {
		printf("Pixel format of the server: %d bit RGBA, %s%s\n", pf.pixel_bits, pixfmt_encoding_name(pf.encoding),
			(!g_pixsize_auto && ((size_t)pf.pixel_bits != g_pixsize_manual * 8 || gpujpeg != g_gpujpeg_manual)) ?
			" (differs from the client settings, using the format of the server)" : "");
	}
	USE_GPUJPEG = gpujpeg;
	client_set_pix_size((size_t)pf.pixel_bits / 8);
	g_pixfmt_source = PIXFMT_SOURCE_ANNOUNCED;

	recv_legacy_payload();
	return !tcpConnection.is_error();
}

// Client: legacy frame of a server that does not announce its pixel format (older library or
// another implementation of the protocol). head: first 32 bytes of the frame (given back already).
static bool recv_unannounced_legacy(const unsigned char* head)
{
	if (g_pixfmt_source == PIXFMT_SOURCE_NONE) {
		if (!g_pixsize_auto) {
			// original behavior: the settings of the client have to match the server
			printf("The server does not announce its pixel format: using the client settings (%d bit%s)\n",
				(int)g_pixsize_manual * 8, g_gpujpeg_manual ? ", GPUJPEG" : "");
			USE_GPUJPEG = g_gpujpeg_manual;
			client_set_pix_size(g_pixsize_manual);
			g_pixfmt_source = PIXFMT_SOURCE_CLIENT;
		}
		else {
			// Auto: a GPUJPEG frame starts with its size and the JPEG SOI marker, otherwise assume
			// raw RGBA8 (e.g. hayStack) and verify after the frame that the server did not send more
			unsigned long long size = 0;
			memcpy(&size, head, sizeof(size));
			const bool jpeg = size > 2 && size <= ((unsigned long long)g_renderengine_data.width * g_renderengine_data.height * 16 + 65536) &&
				head[8] == 0xFF && head[9] == 0xD8;
			if (jpeg) {
#if defined(WITH_CLIENT_GPUJPEG)
				USE_GPUJPEG = true;
#else
				set_last_error("The server sends GPUJPEG compressed frames (without announcing its pixel format), "
					"but this client library was built without GPUJPEG.");
				tcpConnection.set_error();
				return false;
#endif
			}
			else {
				USE_GPUJPEG = false;
				g_verify_legacy_guess = true;
			}
			printf("The server does not announce its pixel format (older server): assuming 8 bit RGBA, %s\n",
				jpeg ? "GPUJPEG" : "raw");
			client_set_pix_size(TCP_PIX_SIZE_U8);
			g_pixfmt_source = PIXFMT_SOURCE_DETECTED;
		}
	}

	recv_legacy_payload();
	return !tcpConnection.is_error();
}

int recv_pixels_data()
{
	cuda_set_device();

	// The first 32 bytes tell the frame apart: frame header (stream codecs), pixel format
	// announcement (legacy codec, newer server) or the frame itself (legacy codec, older server).
	unsigned char head[32];
	tcpConnection.recv_data_data((char*)head, sizeof(head));
	if (tcpConnection.is_error())
		return 1;

	int magic = 0, magic_check = 0;
	memcpy(&magic, head, sizeof(int));
	memcpy(&magic_check, head + sizeof(int), sizeof(int));

	bool ok;
	if (magic == RENDERENGINE_FRAME_MAGIC) {
		renderengine_frame_header header;
		memcpy(&header, head, sizeof(header));
		ok = recv_frame_protocol(header);
	}
	else if (magic == RENDERENGINE_PIXFMT_MAGIC && magic_check == ~RENDERENGINE_PIXFMT_MAGIC) {
		renderengine_pixel_format pf;
		memcpy(&pf, head, sizeof(pf));
		ok = recv_announced_legacy(pf);
	}
	else {
		if (g_renderengine_data.stream.codec != RENDERENGINE_CODEC_LEGACY && g_pixfmt_source == PIXFMT_SOURCE_NONE)
			printf("The server does not support the stream codec %d, it sends the legacy format\n", g_renderengine_data.stream.codec);
		tcpConnection.unread((const char*)head, sizeof(head));
		ok = recv_unannounced_legacy(head);
	}
	if (!ok || tcpConnection.is_error())
		return 1;

	tcpConnection.recv_data_data((char*)&g_hs_data_state, sizeof(BRaaSHPCDataState));
	if (tcpConnection.is_error())
		return 1;

	if (g_verify_legacy_guess) {
		// the server waits for the next camera now: more data means the frame was larger than assumed
		g_verify_legacy_guess = false;
		if (tcpConnection.wait_readable(500)) {
			set_last_error("Pixel format mismatch: the server does not announce its pixel format (older server "
				"library) and sends larger frames than 8 bit RGBA. Select the pixel size of the server "
				"(e.g. 32 for float RGBA) instead of Auto in the add-on preferences.");
			tcpConnection.set_error();
			return 1;
		}
	}

	g_frame_counter++;

//#ifdef _WIN32
	displayFPS(1, get_current_samples());
//#endif	

	return 0;
}

// Server: float/byte RGBA -> half RGBA for the frame protocol (it streams half4 pixels)
static unsigned short float_to_half_bits(float value)
{
	// round to nearest even (F. Giesen, float_to_half_fast3_rtne)
	const uint32_t f32infty = 255u << 23;
	const uint32_t f16max = (127u + 16u) << 23;
	const uint32_t denorm_magic_u = ((127u - 15u) + (23u - 10u) + 1u) << 23;
	float denorm_magic;
	memcpy(&denorm_magic, &denorm_magic_u, sizeof(float));

	uint32_t u;
	memcpy(&u, &value, sizeof(u));
	const uint32_t sign = u & 0x80000000u;
	u ^= sign;

	unsigned short o;
	if (u >= f16max) {
		o = (u > f32infty) ? 0x7e00 : 0x7c00;  // NaN -> qNaN, Inf/overflow -> Inf
	}
	else if (u < (113u << 23)) {
		// subnormal or zero: align the mantissa with a magic addition (rounds to nearest even)
		float f;
		memcpy(&f, &u, sizeof(f));
		f += denorm_magic;
		memcpy(&u, &f, sizeof(u));
		o = (unsigned short)(u - denorm_magic_u);
	}
	else {
		const uint32_t mant_odd = (u >> 13) & 1u;
		u += ((uint32_t)(15 - 127) << 23) + 0xfffu;
		u += mant_odd;
		o = (unsigned short)(u >> 13);
	}
	return (unsigned short)(o | (sign >> 16));
}

static std::vector<unsigned short> g_half_frame;

static char* frame_as_half(char* src)
{
	const size_t count = (size_t)g_renderengine_data.width * g_renderengine_data.height * 4;
	const char* host = src;
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	if (g_pixels_on_device) {
		cuda_assert(gpuMemcpy(g_pixels_buf, src, count * PIX_SIZE, gpuMemcpyDeviceToHost));
		host = (const char*)g_pixels_buf;
	}
#endif
	g_half_frame.resize(count);
	if (PIX_SIZE == TCP_PIX_SIZE_F32) {
		const float* in = (const float*)host;
		for (size_t i = 0; i < count; i++)
			g_half_frame[i] = float_to_half_bits(in[i]);
	}
	else {  // TCP_PIX_SIZE_U8: same values as the RGBA8 texture of the legacy protocol (0..1)
		unsigned short lut[256];
		for (int i = 0; i < 256; i++)
			lut[i] = float_to_half_bits(i / 255.0f);
		const unsigned char* in = (const unsigned char*)host;
		for (size_t i = 0; i < count; i++)
			g_half_frame[i] = lut[in[i]];
	}
	return (char*)g_half_frame.data();
}

int send_pixels_data()
{
	cuda_set_device();

	if (g_renderengine_data.stream.codec != RENDERENGINE_CODEC_LEGACY) {
		// server side of the frame protocol: it streams half4 scene linear pixels, other pixel
		// formats of the server (set_pixsize) are converted
		char* src = g_pixels_on_device ? (char*)g_pixels_buf_recv_d : (char*)g_pixels_buf;
		if (PIX_SIZE != TCP_PIX_SIZE_U16) {
			static bool reported = false;
			if (!reported) {
				printf("send_pixels_data: converting %d bit pixels to half for the stream codec %d\n",
					(int)PIX_SIZE * 8, g_renderengine_data.stream.codec);
				reported = true;
			}
			src = frame_as_half(src);
		}
		tcpConnection.send_frame(g_renderengine_data.stream, src, g_renderengine_data.width, g_renderengine_data.height);
	}
	else {
		if (g_renderengine_data.stream.protocol >= RENDERENGINE_PROTOCOL_PIXFMT) {
			// the client understands the announcement: tell it what follows
			renderengine_pixel_format pf;
			pf.pixel_bits = get_pixsize();
			pf.encoding = RENDERENGINE_ENCODING_RAW;
			if (USE_GPUJPEG) {
#ifdef WITH_CLIENT_HDR_BLOCK_CODEC
				pf.encoding = RENDERENGINE_ENCODING_HDR_BLOCK;
#else
				pf.encoding = RENDERENGINE_ENCODING_GPUJPEG;
#endif
			}
			pf.width = g_renderengine_data.width;
			pf.height = g_renderengine_data.height;
			tcpConnection.send_data_data((char*)&pf, sizeof(pf));
		}

		if (USE_GPUJPEG) {
#ifdef WITH_CLIENT_HDR_BLOCK_CODEC
			int format = HDR_BLOCK_CODEC_FORMAT;
#else
			int format = (int)PIX_SIZE * 8;
#endif
			tcpConnection.send_gpujpeg(
				(char*)g_pixels_buf_recv_d, (char*)g_pixels_buf, g_renderengine_data.width, g_renderengine_data.height, format);
		}
		else {
			tcpConnection.send_data_data((char*)g_pixels_buf,
				(size_t)g_renderengine_data.width * g_renderengine_data.height * PIX_SIZE * 4 /*, false*/);
		}
	}

	tcpConnection.send_data_data((char*)&g_hs_data_state, sizeof(BRaaSHPCDataState));

//#ifdef _WIN32
	displayFPS(1, get_current_samples());
//#endif	

	return 0;
}

int send_cam_data()
{
	tcpConnection.send_data_data((char*)&g_renderengine_data, sizeof(renderengine_data));

	return 0;
}

int recv_cam_data()
{
	//int width_old = g_renderengine_data.width;
	//int height_old = g_renderengine_data.height;

	//tcpConnection.recv_data_data((char*)&g_renderengine_data, sizeof(renderengine_data));
	tcpConnection.recv_data_data((char*)&g_renderengine_data_recv, sizeof(renderengine_data));
	CHECK_MAGIC_NUMBER(g_renderengine_data_recv);

	int width = g_renderengine_data_recv.width;
	int height = g_renderengine_data_recv.height;

	// the resolution comes from the network and sizes the pixel buffers: ignore implausible values
	// (negative or huge sizes would overflow the allocation size) and keep the previous state.
	// 0 x 0 is valid: reset() sends a default renderengine_data.
	if (width < 0 || height < 0 || width > RENDERENGINE_MAX_RESOLUTION || height > RENDERENGINE_MAX_RESOLUTION) {
		printf("recv_cam_data: ignoring invalid resolution %d x %d\n", width, height);
		return 0;
	}

	// the color management names are used as C strings by the renderer: always terminate them
	g_renderengine_data_recv.stream.display[RENDERENGINE_STREAM_NAME_LEN - 1] = '\0';
	g_renderengine_data_recv.stream.view[RENDERENGINE_STREAM_NAME_LEN - 1] = '\0';
	g_renderengine_data_recv.stream.look[RENDERENGINE_STREAM_NAME_LEN - 1] = '\0';

	//g_renderengine_data.width = width_old;
	//g_renderengine_data.height = height_old;

	resize_internal(width, height, false);

	int compare = memcmp((char*)&g_renderengine_data, (char*)&g_renderengine_data_recv, sizeof(renderengine_data));
	memcpy((char*)&g_renderengine_data, (char*)&g_renderengine_data_recv, sizeof(renderengine_data));

	return compare;
}

void reset()
{
	renderengine_data rd;
	rd.reset = 1;

	tcpConnection.send_data_data((char*)&rd, sizeof(renderengine_data));
}

void send_braas_hpc_renderengine_data_render(const char* data, int size)
{
	tcpConnection.send_data_data((char*)&size, sizeof(int));
	if(size > 0)
		tcpConnection.send_data_data((char*)data, size);
}

void recv_braas_hpc_renderengine_data(const char* data, int size)
{
	tcpConnection.recv_data_data((char*)data, size);
}

//void braas_hpc_renderengine_init(const char* server,
//	int port_cam,
//	int port_data)
//{
//	init_sockets_cam(server, port_cam, port_data);
//}

void get_braas_hpc_renderengine_range(
	void* world_bounds_spatial_lower,
	void* world_bounds_spatial_upper,
	void* scalars_range)
{
	memcpy((char*)world_bounds_spatial_lower, g_hs_data_state.world_bounds_spatial_lower, sizeof(float) * 3);
	memcpy((char*)world_bounds_spatial_upper, g_hs_data_state.world_bounds_spatial_upper, sizeof(float) * 3);
	memcpy((char*)scalars_range, g_hs_data_state.scalars_range, sizeof(float) * 2);
}

void set_braas_hpc_renderengine_range(
	void* world_bounds_spatial_lower,
	void* world_bounds_spatial_upper,
	void* scalars_range,
	int samples,
	float fps
	)
{
	memcpy(g_hs_data_state.world_bounds_spatial_lower, (char*)world_bounds_spatial_lower, sizeof(float) * 3);
	memcpy(g_hs_data_state.world_bounds_spatial_upper, (char*)world_bounds_spatial_upper, sizeof(float) * 3);
	memcpy(g_hs_data_state.scalars_range, (char*)scalars_range, sizeof(float) * 2);
	g_hs_data_state.samples = samples;
	g_hs_data_state.fps = fps;
}

void set_timestep(int timestep)
{
	tcpConnection.set_port_offset(timestep);
}

int get_pixsize()
{
	if (PIX_SIZE == TCP_PIX_SIZE_F32) {
		return 32;
	}
	else if (PIX_SIZE == TCP_PIX_SIZE_U16) {
		return 16;
	}
	else { // TCP_PIX_SIZE_U8
		return 8;
	}	
}

void set_pixsize(int ps)
{
	// 0 (Auto): the client follows the pixel format announced by the server (the buffers keep
	// their current texel size until the first frame)
	g_pixsize_auto = (ps == 0);
	if (ps == 0)
		return;

#ifndef WITH_CLIENT_HDR_BLOCK_CODEC
	if (ps == 8) {
		PIX_SIZE = TCP_PIX_SIZE_U8;
	}
	else if (ps == 32) {
		PIX_SIZE = TCP_PIX_SIZE_F32;
	}
	else if (ps == 16) {
		PIX_SIZE = TCP_PIX_SIZE_U16;
	}
	else {
		printf("set_pixsize: Unsupported pixel size %d, using 8 bits\n", ps);
		PIX_SIZE = TCP_PIX_SIZE_U8;
	}
#endif
	g_pixsize_manual = PIX_SIZE;
}

int is_gpujpeg() {
	return USE_GPUJPEG ? 1 : 0;
}

int enable_gpujpeg(int enabled)
{
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC)
	USE_GPUJPEG = (enabled != 0);
	g_gpujpeg_manual = USE_GPUJPEG;
	return 0;
#else
	printf("enable_gpujpeg: Not compiled with GPUJPEG support\n");
	return -1;
#endif
}

void client_init(const char* server,
	int port,
	//int port_data,
	int w,
	int h)
{
	//init_sockets_cam(server, port_cam, port_data);
	//setenv("SOCKET_SERVER_NAME_CAM", server, 1);
	//setenv("SOCKET_SERVER_NAME_DATA", server, 1);

	//char stemp[128];
	//sprintf(stemp, "%d", port_cam);
	//setenv("SOCKET_SERVER_PORT_CAM", stemp, 1);
	//sprintf(stemp, "%d", port_data);
	//setenv("SOCKET_SERVER_PORT_DATA", stemp, 1);

	//g_renderengine_data.step_samples = step_samples;
	//strcpy(g_renderengine_data.filename, filename);

	// new connection: the pixel format is negotiated again with the first frame
	g_pixfmt_source = PIXFMT_SOURCE_NONE;
	g_verify_legacy_guess = false;
	g_last_error.clear();
	g_frame_counter = 0;
	// (a previous connection may have switched the format: start from the settings of the client)
	if (g_renderengine_data.stream.codec == RENDERENGINE_CODEC_LEGACY) {
		if (!g_pixsize_auto)
			PIX_SIZE = g_pixsize_manual;
		USE_GPUJPEG = g_gpujpeg_manual;
	}

	//for (int i = 0; i < 3; i++)
	{
		tcpConnection.init_sockets_data(server, port, false);
		if (tcpConnection.is_error())
			set_last_error(std::string("Cannot connect to the server ") + (server ? server : "") + ":" + std::to_string(port) + ".");

		//std::this_thread::sleep_for(std::chrono::seconds(1));

		////ping server
		//char ping = 9;
		//tcpConnection.recv_data_data((char*)&ping, sizeof(ping), ping);
		////if(ping == 9 && !tcpConnection.is_error())
		////	break;

		////client_close_connection();
	}

	//gladLoadGL();
	
	//memset(&g_renderengine_data, 0, sizeof(renderengine_data));
	//memset(&g_hs_data_state, 0, sizeof(BRaaSHPCDataState));

	resize_internal(w, h, g_opengl_display);
}

void server_init(const char* server,
	int port,
	int w,
	int h)
{
	//for (int i = 0; i < 3; i++)
	{
		tcpConnection.init_sockets_data(server, port, true);

		//std::this_thread::sleep_for(std::chrono::seconds(1));

		////ping server
		//char ping = 9;
		//tcpConnection.send_data_data((char*)&ping, sizeof(ping), ping);
		////if (ping == 9 && !tcpConnection.is_error())
		////	break;

		////server_close_connection();
	}

	//memset(&g_renderengine_data, 0, sizeof(renderengine_data));
	//memset(&g_hs_data_state, 0, sizeof(BRaaSHPCDataState));

	resize_internal(w, h, false);
}

void client_close_connection()
{
	tcpConnection.client_close();
	tcpConnection.server_close();
}

void server_close_connection()
{
	tcpConnection.client_close();
	tcpConnection.server_close();
}

void set_camera(void* view_martix,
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
	int view_perspective)
{
	memcpy(
		(char*)g_renderengine_data.cam.transform_inverse_view_matrix, view_martix, sizeof(float) * 12);

	g_renderengine_data.cam.lens = lens;
	g_renderengine_data.cam.clip_start = nearclip;
	g_renderengine_data.cam.clip_end = farclip;

	g_renderengine_data.cam.sensor_width = sensor_width;
	g_renderengine_data.cam.sensor_height = sensor_height;
	g_renderengine_data.cam.sensor_fit = sensor_fit;

	g_renderengine_data.cam.view_camera_zoom = view_camera_zoom;
	g_renderengine_data.cam.view_camera_offset[0] = view_camera_offset0;
	g_renderengine_data.cam.view_camera_offset[1] = view_camera_offset1;
	g_renderengine_data.cam.use_view_camera = use_view_camera;
	g_renderengine_data.cam.shift_x = shift_x;
	g_renderengine_data.cam.shift_y = shift_y;
	g_renderengine_data.cam.view_perspective = view_perspective;
}

void get_camera(void* view_martix,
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
	int* view_perspective)
{
	memcpy(
		(char*)view_martix, g_renderengine_data.cam.transform_inverse_view_matrix, sizeof(float) * 12);

	*lens = g_renderengine_data.cam.lens;
	*nearclip = g_renderengine_data.cam.clip_start;
	*farclip = g_renderengine_data.cam.clip_end;

	*sensor_width = g_renderengine_data.cam.sensor_width;
	*sensor_height = g_renderengine_data.cam.sensor_height;
	*sensor_fit = g_renderengine_data.cam.sensor_fit;
	*view_camera_zoom = g_renderengine_data.cam.view_camera_zoom;
	*view_camera_offset0 = g_renderengine_data.cam.view_camera_offset[0];
	*view_camera_offset1 = g_renderengine_data.cam.view_camera_offset[1];
	*use_view_camera = g_renderengine_data.cam.use_view_camera;
	*shift_x = g_renderengine_data.cam.shift_x;
	*shift_y = g_renderengine_data.cam.shift_y;
	*view_perspective = g_renderengine_data.cam.view_perspective;
}

//int get_samples()
//{
//	int* samples = (int*)&g_renderengine_data.step_samples;
//	return samples[0];
//}

int get_current_samples()
{
	return g_hs_data_state.samples;
}

float get_remote_fps()
{
	return g_hs_data_state.fps;
}

float get_local_fps()
{
	return local_fps;
}

void get_pixels(void* pixels)
{
	size_t pix_type_size = PIX_SIZE * 4; // sizeof(char) * 4;
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	// with CUDA the received frame always ends up in the device buffer (decoders write there,
	// raw frames are uploaded), while the host buffer may hold compressed data
	if (g_pixels_buf_recv_d) {
		cuda_set_device();
		cuda_assert(gpuMemcpy(pixels, g_pixels_buf_recv_d,
			(size_t)g_renderengine_data.width * g_renderengine_data.height * pix_type_size,
			gpuMemcpyDeviceToHost));
		return;
	}
#endif
	memcpy(pixels, (char*)g_pixels_buf, g_renderengine_data.width * g_renderengine_data.height * pix_type_size);
}

void set_pixels(void* pixels, bool device)
{
	cuda_set_device();

	size_t pix_type_size = PIX_SIZE * 4; // sizeof(char) * 4;

	if (device) {
		//printf("Set pixels device to device Pointer: %lld -> %lld (Size: %lld)\n", (size_t)pixels, (size_t)g_pixels_buf_recv_d, (size_t)g_renderengine_data.width * g_renderengine_data.height * pix_type_size);
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
		cuda_assert(gpuMemcpy(
			g_pixels_buf_recv_d,
			pixels,
			(size_t)g_renderengine_data.width * g_renderengine_data.height * pix_type_size,
			gpuMemcpyDeviceToDevice));  // cudaMemcpyDefault gpuMemcpyHostToDevice
		g_pixels_on_device = true;
#endif
	}
	else {
		g_pixels_on_device = false;
		if (USE_GPUJPEG) {
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
			cuda_assert(gpuMemcpy(
				g_pixels_buf_recv_d,
				pixels,
				(size_t)g_renderengine_data.width * g_renderengine_data.height * pix_type_size,
				gpuMemcpyHostToDevice));  // cudaMemcpyDefault gpuMemcpyHostToDevice
			g_pixels_on_device = true;
#endif
		}
		else {
			memcpy((char*)g_pixels_buf, pixels, g_renderengine_data.width * g_renderengine_data.height * pix_type_size);
		}
	}
}

void set_opengl_display(int enabled)
{
	g_opengl_display = (enabled != 0);
}

int copy_pixels(void* pixels, unsigned long long size, int* width, int* height, int* pixel_bits)
{
	// the render thread reallocates the buffers for another pixel format or size
	std::lock_guard<std::recursive_mutex> lock(g_buffers_mutex);

	if (width)
		*width = g_renderengine_data.width;
	if (height)
		*height = g_renderengine_data.height;
	if (pixel_bits)
		*pixel_bits = get_pixsize();

	if (g_pixels_buf == NULL || g_frame_counter == 0)
		return -1;
	const size_t needed = (size_t)g_renderengine_data.width * g_renderengine_data.height * 4 * PIX_SIZE;
	if (pixels == NULL || size < needed)
		return 1;

	get_pixels(pixels);
	return 0;
}

unsigned long long get_frame_counter()
{
	return g_frame_counter;
}

unsigned long long int get_gpu_buffer() {
	return (unsigned long long int)g_pixels_buf_recv_d;
}

int get_texture_id()
{
#ifdef WITH_CLIENT_EPOXY
	return g_textureId;
#else
	return -1;
#endif
}

int com_error() {
	return tcpConnection.is_error();
}

int get_width() {
	return g_renderengine_data.width;
}

int get_height() {
	return g_renderengine_data.height;
}

//////////////////////////
// Stream codecs / color management (frame protocol)

static void copy_name(char* dst, const char* src)
{
	memset(dst, 0, RENDERENGINE_STREAM_NAME_LEN);
	if (src)
		strncpy(dst, src, RENDERENGINE_STREAM_NAME_LEN - 1);
}

int set_stream_codec(int codec, int quality)
{
	if (codec < RENDERENGINE_CODEC_LEGACY || codec > RENDERENGINE_CODEC_JPEG_DISPLAY) {
		printf("set_stream_codec: unknown codec %d\n", codec);
		return -1;
	}
#if !defined(WITH_CLIENT_LHC)
	if (codec == RENDERENGINE_CODEC_LHC) {
		printf("set_stream_codec: not compiled with WITH_CLIENT_LHC\n");
		return -1;
	}
#endif
#if !defined(WITH_CLIENT_GPUJPEG)
	if (codec == RENDERENGINE_CODEC_JPEG_DISPLAY) {
		printf("set_stream_codec: not compiled with WITH_CLIENT_GPUJPEG\n");
		return -1;
	}
#endif

	g_renderengine_data.stream.codec = codec;
	g_renderengine_data.stream.quality = quality;
	g_renderengine_data.stream.request_keyframe = 0;
	g_frame_header = renderengine_frame_header();

	// texture format of the decoded frames; takes effect with the next client_init()/resize
	if (codec == RENDERENGINE_CODEC_RAW_HALF || codec == RENDERENGINE_CODEC_LHC)
		PIX_SIZE = TCP_PIX_SIZE_U16;
	else if (codec == RENDERENGINE_CODEC_JPEG_DISPLAY)
		PIX_SIZE = TCP_PIX_SIZE_U8;
#ifdef WITH_CLIENT_HDR_BLOCK_CODEC
	// set_pixsize() is a no-op with the HDR block codec, which always decodes half4: restore it
	// when switching back to the legacy protocol (buffers must not stay sized for RGBA8)
	else if (codec == RENDERENGINE_CODEC_LEGACY)
		PIX_SIZE = TCP_PIX_SIZE_U16;
#endif

	return 0;
}

int get_stream_codec()
{
	return g_renderengine_data.stream.codec;
}

void set_color_management(const char* display, const char* view, const char* look, float exposure, float gamma)
{
	copy_name(g_renderengine_data.stream.display, display);
	copy_name(g_renderengine_data.stream.view, view);
	copy_name(g_renderengine_data.stream.look, look);
	g_renderengine_data.stream.exposure = exposure;
	g_renderengine_data.stream.gamma = gamma;
}

int is_display_referred()
{
	if (g_renderengine_data.stream.codec == RENDERENGINE_CODEC_LEGACY)
		return 0;
	return g_frame_header.display_referred;
}

unsigned long long get_last_frame_size()
{
	return g_frame_header.payload_size;
}

//////////////////////////
// Pixel format negotiation / build information

int get_pixel_format_source()
{
	return g_pixfmt_source;
}

const char* get_last_error_message()
{
	return g_last_error.c_str();
}

int get_build_features()
{
	int features = RENDERENGINE_FEATURE_PIXFMT_NEGOTIATION | RENDERENGINE_FEATURE_COPY_PIXELS;
#ifdef WITH_CLIENT_EPOXY
	features |= RENDERENGINE_FEATURE_OPENGL;
#endif
#ifdef WITH_CLIENT_GPUJPEG
	features |= RENDERENGINE_FEATURE_GPUJPEG;
#endif
#ifdef WITH_CLIENT_LHC
	features |= RENDERENGINE_FEATURE_LHC;
#endif
#ifdef WITH_CLIENT_HDR_BLOCK_CODEC
	features |= RENDERENGINE_FEATURE_HDR_BLOCK;
#endif
#if defined(WITH_CLIENT_GPUJPEG) || defined(WITH_CLIENT_HDR_BLOCK_CODEC) || defined(WITH_CLIENT_LHC)
	features |= RENDERENGINE_FEATURE_GPU;
#endif
	return features;
}
