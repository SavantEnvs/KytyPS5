// libJpegDec HLE (src/libs/libJpegDec.cpp): the guest hands JPEG bytes to sceJpegDecParseHeader /
// sceJpegDecDecode. The functions are file-static, so this harness includes the .cpp like upstream's
// tests/JpegDecTests.cpp. Bytes 0-1 pick down-scale / pixel format / decode mode / CSC attribute /
// alpha / pitch; the rest is the JPEG.
#include "libs/libJpegDec.cpp"

#include <vector>

namespace Loader {
void SymbolDatabase::Add(const SymbolResolve&, uint64_t, const std::string&) {}
namespace Timer {
double GetTimeMs() {
	return 0.0;
}
} // namespace Timer
} // namespace Loader

using namespace Libs::JpegDec;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 2) {
		return -1;
	}
	const uint16_t scales[]  = {1, 2, 4, 8};
	const uint16_t formats[] = {JPEG_DEC_PIXEL_FORMAT_R8G8B8A8, JPEG_DEC_PIXEL_FORMAT_B8G8R8A8,
	                            JPEG_DEC_PIXEL_FORMAT_Y8U8Y8V8, JPEG_DEC_PIXEL_FORMAT_Y8};
	const uint16_t down_scale   = scales[data[0] & 3];
	const uint16_t pixel_format = formats[(data[0] >> 2) & 3];
	const uint16_t decode_mode  = (data[0] >> 4) & 1;
	const uint8_t* jpeg         = data + 2;
	const auto     jpeg_size    = static_cast<uint32_t>(size - 2);

	JpegDecParseParam parse {jpeg, jpeg_size, decode_mode, down_scale};
	JpegDecImageInfo  info {};
	if (JpegDecParseHeader(&parse, &info) != 0) {
		return 0;
	}
	constexpr uint32_t max_width = 2048;
	if (info.output_image_width == 0 || info.output_image_height == 0 ||
	    static_cast<uint64_t>(info.output_image_width) * info.output_image_height > (1u << 22)) {
		return 0; // the guest sizes its output buffer from the parsed header; keep it bounded
	}
	alignas(8) JpegDecContext ctx {};
	const uint32_t           attribute = (data[0] & 0x20) ? JPEG_DEC_ATTRIBUTE_CSC_STD_SAMPLING
	                                                      : JPEG_DEC_ATTRIBUTE_CSC_FULL_SAMPLING;
	const JpegDecCreateParam create {sizeof(JpegDecCreateParam), attribute, max_width};
	void*                    handle = nullptr;
	if (JpegDecCreate(&create, &ctx, sizeof(ctx), &handle) != 0) {
		return 0;
	}
	const uint32_t       pitch = info.output_image_width * 4 + (data[1] & 7) * 4;
	std::vector<uint8_t> image(static_cast<size_t>(pitch) * info.output_image_height);
	std::vector<uint8_t> coef(info.coefficient_mem_size);
	JpegDecDecodeParam   param {.jpeg_mem_addr        = jpeg,
	                            .image_mem_addr       = image.data(),
	                            .coefficient_mem_addr = coef.empty() ? nullptr : coef.data(),
	                            .jpeg_mem_size        = jpeg_size,
	                            .image_mem_size       = static_cast<uint32_t>(image.size()),
	                            .coefficient_mem_size = static_cast<uint32_t>(coef.size()),
	                            .decode_mode          = decode_mode,
	                            .down_scale           = down_scale,
	                            .pixel_format         = pixel_format,
	                            .alpha_value          = data[1],
	                            .image_pitch          = (data[1] & 8) ? 0 : pitch};
	JpegDecImageInfo out {};
	(void)JpegDecDecode(handle, &param, &out);
	(void)JpegDecDelete(handle);
	return 0;
}
