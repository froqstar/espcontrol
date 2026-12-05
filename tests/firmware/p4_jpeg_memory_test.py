"""Run the production hardware JPEG decode path (ESP32-P4 / ESP32-S31) with
tracked hardware allocations."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
production = (root / "components/artwork_image/jpeg_image.cpp").read_text()
workspace = production.split("struct P4JpegWorkspace {", 1)[1].split(
    "static ppa_client_handle_t p4_ppa_scaler()", 1
)[0]
decode = production.split("int JpegDecoder::decode_hardware_", 1)[1].split("\n#endif", 1)[0]

source = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include "image_pipeline_policy.h"
static std::unordered_map<void *, size_t> live;
static int allocation_count = 0, fail_allocation = 0;
static void *tracked_alloc(size_t size) {
  if (++allocation_count == fail_allocation) return nullptr;
  void *ptr = std::malloc(size);
  assert(ptr);
  live[ptr] = size;
  return ptr;
}
static void tracked_free(void *ptr) {
  if (!ptr) return;
  assert(live.erase(ptr) == 1);
  std::free(ptr);
}
#define free tracked_free
#define heap_caps_free tracked_free
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
using esp_err_t = int;
using jpeg_decoder_handle_t = void *;
using jpeg_dec_buffer_alloc_direction_t = int;
constexpr int ESP_OK = 0, ESP_ERR_NOT_SUPPORTED = 1, ESP_ERR_INVALID_ARG = 2;
constexpr int JPEG_DEC_ALLOC_INPUT_BUFFER = 0, JPEG_DEC_ALLOC_OUTPUT_BUFFER = 1;
constexpr int JPEG_DOWN_SAMPLING_GRAY = 1, JPEG_DECODE_OUT_FORMAT_RGB565 = 0;
constexpr int JPEG_DOWN_SAMPLING_YUV422 = 2, JPEG_DOWN_SAMPLING_YUV420 = 3;
constexpr int JPEG_DEC_RGB_ELEMENT_ORDER_RGB = 0, JPEG_DEC_RGB_ELEMENT_ORDER_BGR = 1;
constexpr int JPEG_YUV_RGB_CONV_STD_BT601 = 0, DECODE_ERROR_OUT_OF_MEMORY = -3;
struct jpeg_decode_memory_alloc_cfg_t { int buffer_direction; };
struct jpeg_decode_picture_info_t { uint32_t width, height; int sample_method; };
struct jpeg_decode_cfg_t { int output_format, rgb_order, conv_std; };
static uint32_t source_size = 64;
static int source_sample = 0;  // Mirrors the driver's sampling report.
static bool corrupt_output = false;
static bool driver_available = true, valid_header = true, scaling_succeeds = true;
static int driver_error = ESP_OK;
static jpeg_decoder_handle_t p4_jpeg_decoder() {
  return driver_available ? &driver_available : nullptr;
}
using namespace esphome::artwork_image;
struct multi_heap_info_t { size_t total_free_bytes, largest_free_block; };
static multi_heap_info_t available{32 << 20, 32 << 20};
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
static void heap_caps_get_info(multi_heap_info_t *info, int) { *info = available; }
static uint32_t align_up(uint32_t n, uint32_t alignment) {
  return (n + alignment - 1) / alignment * alignment;
}
static uint32_t millis() { return 1; }
static void *jpeg_alloc_decoder_mem(size_t size, jpeg_decode_memory_alloc_cfg_t *, size_t *capacity) {
  auto *p = tracked_alloc(size);
  *capacity = p ? size : 0;
  return p;
}
static int jpeg_decoder_get_info(uint8_t *, size_t, jpeg_decode_picture_info_t *info) {
  *info = {source_size, source_size, source_sample};
  return valid_header ? ESP_OK : ESP_ERR_NOT_SUPPORTED;
}
// Emulate the IDF driver: it rounds each dimension up to its MCU block
// (8x8 for 4:4:4, 16x8 for 4:2:2, 16x16 for 4:2:0) and reports exactly that
// surface, refusing buffers too small for it.
static uint64_t driver_surface_bytes() {
  uint32_t mcux = 8, mcuy = 8;
  if (source_sample == JPEG_DOWN_SAMPLING_YUV422) {
    mcux = 16;
  } else if (source_sample == JPEG_DOWN_SAMPLING_YUV420) {
    mcux = 16;
    mcuy = 16;
  }
  uint64_t w = ((uint64_t)source_size + mcux - 1) / mcux * mcux;
  uint64_t h = ((uint64_t)source_size + mcuy - 1) / mcuy * mcuy;
  return w * h * 2;
}
static int jpeg_decoder_process(jpeg_decoder_handle_t, jpeg_decode_cfg_t *, uint8_t *,
                                size_t, uint8_t *, size_t capacity, uint32_t *written) {
  if (driver_error != ESP_OK) return driver_error;
  uint64_t actual = driver_surface_bytes();
  if (corrupt_output) actual += 2;
  if (actual > capacity) return ESP_ERR_INVALID_ARG;
  *written = static_cast<uint32_t>(actual);
  return ESP_OK;
}
namespace image { enum class ImageType { IMAGE_TYPE_RGB565, OTHER }; }
enum class ImageResizeMode { FIT, COVER };
struct Image {
  bool rgb565 = true;
  ImageResizeMode mode = ImageResizeMode::FIT;
  image::ImageType image_type() const {
    return rgb565 ? image::ImageType::IMAGE_TYPE_RGB565 : image::ImageType::OTHER;
  }
  bool is_big_endian() const { return false; }
  int target_side = 32;
  int get_bpp() const { return 16; }
  int get_fixed_width() const { return target_side; }
  int get_fixed_height() const { return target_side; }
  ImageResizeMode get_resize_mode() const { return mode; }
};
struct JpegDecoder {
  Image *image_;
  size_t decoded_bytes_ = 0;
  bool size_succeeds = true, draw_fails = false, drew_frame = false;
  size_t drew_stride = 0;
  bool set_size(int, int) { return size_succeeds; }
  bool has_failed() const { return draw_fails; }
  void draw_rgb565_frame(int, int, size_t stride, const uint8_t *data) {
    assert(live.count(const_cast<uint8_t *>(data)) == 1);
    drew_frame = true;  // The scratch must still be alive during the copy.
    drew_stride = stride;
  }
  int decode_hardware_(uint8_t *, size_t);
};
static bool p4_scale_rgb565(const uint8_t *, uint32_t, uint32_t, uint32_t,
                           uint32_t w, uint32_t h, uint8_t *&scaled, size_t &capacity) {
  capacity = w * h * 2;
  scaled = static_cast<uint8_t *>(tracked_alloc(capacity));
  return scaled && scaling_succeeds;
}
'''
source += "struct P4JpegWorkspace {" + workspace
source += "int JpegDecoder::decode_hardware_" + decode
source += r'''
int main() {
  uint8_t compressed[128]{};
  Image image;
  JpegDecoder decoder{&image};
  auto run = [&](int expected) {
    assert(decoder.decode_hardware_(compressed, sizeof(compressed)) == expected);
    assert(live.empty());  // Success, fallback and error must all return scratch.
  };
  // With the same original and free heap, a tile can fit the hardware
  // workspace while a full-screen cover needs the scanline decoder.
  source_size = 1600;
  available = {6 * 1024 * 1024, 6 * 1024 * 1024};
  image.mode = ImageResizeMode::COVER;
  image.target_side = 320;
  run(sizeof(compressed));
  const int allocations_before_fallback = allocation_count;
  image.target_side = 800;
  run(0);
  available = {32 << 20, 4 << 20};  // Fragmented: no block fits the padded source.
  for (int side : {480, 600, 720, 800}) {
    image.target_side = side;
    run(0);
  }
  source_size = 65535;  // 65536-square padded RGB565 size exceeds a 32-bit size_t.
  run(0);
  assert(allocation_count == allocations_before_fallback);
  available = {32 << 20, 32 << 20};
  source_size = 1600;
  for (int side : {480, 600, 720, 800}) {
    image.target_side = side;
    run(sizeof(compressed));
  }
  image.target_side = 32;
  for (int i = 0; i < 300; ++i) {
    source_size = 64 + (i % 8) * 16;
    image.mode = i % 2 ? ImageResizeMode::COVER : ImageResizeMode::FIT;
    decoder.drew_frame = false;
    run(sizeof(compressed));
    assert(decoder.drew_frame && decoder.decoded_bytes_ == sizeof(compressed));
  }
  // Fail input, output and scaling allocation. Scaling can fall back to CPU.
  image.mode = ImageResizeMode::COVER;
  for (int nth = 1; nth <= 3; ++nth) {
    fail_allocation = allocation_count + nth;
    run(nth == 3 ? sizeof(compressed) : 0);
  }
  fail_allocation = 0;
  driver_error = ESP_ERR_NOT_SUPPORTED;
  run(0);
  driver_error = ESP_OK;
  for (auto mode : {ImageResizeMode::FIT, ImageResizeMode::COVER}) {
    image.mode = mode;
    decoder.size_succeeds = false;
    run(DECODE_ERROR_OUT_OF_MEMORY);
    decoder.size_succeeds = true;
    decoder.draw_fails = true;
    run(DECODE_ERROR_OUT_OF_MEMORY);
    decoder.draw_fails = false;
  }
  scaling_succeeds = false;
  run(sizeof(compressed));
  valid_header = false;
  run(0);
  valid_header = true;
  driver_available = false;
  run(0);
  driver_available = true;
  image.rgb565 = false;
  run(0);
  // The driver pads each dimension to its MCU block, not always to 16 pixels.
  // Non-16-aligned sources must still decode with the MCU-rounded stride, a
  // disagreeing surface must fall back, and grayscale must stay on software.
  available = {32 << 20, 32 << 20};
  image.rgb565 = true;
  image.mode = ImageResizeMode::FIT;
  image.target_side = 32;
  source_size = 60;
  source_sample = JPEG_DOWN_SAMPLING_YUV420;  // 16x16 MCU -> 64x64 surface.
  decoder.drew_frame = false;
  run(sizeof(compressed));
  assert(decoder.drew_frame && decoder.drew_stride == 64 * 2);
  source_sample = JPEG_DOWN_SAMPLING_YUV422;  // 16x8 MCU -> 64x56 surface.
  source_size = 52;
  decoder.drew_frame = false;
  run(sizeof(compressed));
  assert(decoder.drew_frame && decoder.drew_stride == 64 * 2);
  source_sample = 0;  // 4:4:4 -> 8x8 MCU -> 56x56 surface.
  decoder.drew_frame = false;
  run(sizeof(compressed));
  assert(decoder.drew_frame && decoder.drew_stride == 56 * 2);
  corrupt_output = true;
  run(0);
  corrupt_output = false;
  source_sample = JPEG_DOWN_SAMPLING_GRAY;
  run(0);
  source_sample = 0;
}
'''

with tempfile.TemporaryDirectory() as tmp:
    cpp, binary = Path(tmp) / "test.cpp", Path(tmp) / "test"
    cpp.write_text(source)
    subprocess.run([sys.argv[1] if len(sys.argv) > 1 else "c++", "-std=c++17",
                    "-Wall", "-Wextra", "-Werror", "-Wno-unused-variable",
                    "-I" + str(root / "components/artwork_image"), str(cpp), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
