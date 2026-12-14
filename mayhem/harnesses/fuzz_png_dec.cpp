// libPngDec HLE (src/libs/libPngDec.cpp): the guest hands PNG bytes to scePngDecParseHeader /
// scePngDecDecode. File-static functions, so the .cpp is included (as upstream's decoder tests do).
// Byte 0 picks pixel format / alpha / pitch; the rest is the PNG.
#include "libs/libPngDec.cpp"

// libPngDec.cpp only declares stb_image; upstream links the implementation from libJpegDec.cpp.
// Build it exactly as libJpegDec.cpp does (no SIMD, zeroed allocations), so this target runs the
// same stb code the emulator ships.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_SIMD
#define STBI_MALLOC(size)           calloc(1, size)
#define STBI_REALLOC(pointer, size) realloc(pointer, size)
#define STBI_FREE(pointer)          free(pointer)
#include "stb_image.h"

#include <cstdlib>
#include <vector>

namespace Loader {
void SymbolDatabase::Add(const SymbolResolve&, uint64_t, const std::string&) {}
namespace Timer {
double GetTimeMs() {
	return 0.0;
}
} // namespace Timer
} // namespace Loader

using namespace Libs::PngDec;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 1) {
		return -1;
	}
	const uint8_t  ctl  = data[0];
	const uint8_t* png  = data + 1;
	const auto     psz  = static_cast<uint32_t>(size - 1);
	PngDecParseParam parse {png, psz, 0};
	PngDecImageInfo  info {};
	if (PngDecParseHeader(&parse, &info) != 0) {
		return 0;
	}
	if (info.image_width == 0 || info.image_height == 0 ||
	    static_cast<uint64_t>(info.image_width) * info.image_height > (1u << 22)) {
		return 0; // the guest sizes its output buffer from the parsed header; keep it bounded
	}
	const PngDecCreateParam create {sizeof(PngDecCreateParam), 0, info.image_width};
	const int32_t           mem = PngDecQueryMemorySize(&create);
	if (mem <= 0) {
		return 0;
	}
	std::vector<uint8_t> ctxmem(static_cast<size_t>(mem));
	void*                handle = nullptr;
	if (PngDecCreate(&create, ctxmem.data(), static_cast<uint32_t>(ctxmem.size()), &handle) != 0) {
		return 0;
	}
	const uint32_t       pitch = info.image_width * 4 + (ctl & 7);
	std::vector<uint8_t> image(static_cast<size_t>(pitch) * info.image_height);
	PngDecDecodeParam    param {png,
	                         image.data(),
	                         psz,
	                         static_cast<uint32_t>(image.size()),
	                         static_cast<uint16_t>((ctl >> 3) & 1),
	                         static_cast<uint16_t>(ctl),
	                         (ctl & 0x10) ? 0u : pitch};
	PngDecImageInfo out {};
	(void)PngDecDecode(handle, &param, &out);
	(void)PngDecDelete(handle);
	return 0;
}
