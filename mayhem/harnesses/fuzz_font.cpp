// libFont (src/libs/libFont.cpp): sceFontOpenFontMemory takes a font image from guest memory and
// hands it to stb_truetype; the glyph metrics, bitmap and outline code then read its tables.
// The library .cpp is included so the guest entry points are called with their own types (the
// same calls tests/FontTests.cpp makes through the symbol table).
//
// Input: byte 0 / 1 = pixel scale w / h (1..256), byte 2 bit 0 = generate the glyph as an
// outline (FONT_GLYPH_FORM_OUTLINE) rather than a private glyph, bytes 3..6 = one more character
// code (little endian); the rest is the font file.
#include "libs/libFont.cpp"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace Libs::Font;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 7) {
		return -1;
	}
	const float w     = static_cast<float>(data[0]) + 1.0f;
	const float h     = static_cast<float>(data[1]) + 1.0f;
	const bool  form  = (data[2] & 1u) != 0;
	uint32_t    extra = 0;
	std::memcpy(&extra, data + 3, 4);
	// The font stays in this exact-size buffer for as long as the handle is open, like guest memory.
	const std::vector<uint8_t> font_bytes(data + 7, data + size);

	FontHandle font = nullptr;
	if (FontOpenFontMemory(nullptr, font_bytes.data(), static_cast<uint32_t>(font_bytes.size()), nullptr,
	                       &font) != OK ||
	    font == nullptr) {
		return 0;
	}
	(void)FontSetScalePixel(font, w, h);
	FontGenerateGlyphDetail detail {};
	detail.detail_id    = 0x0fd3;
	detail.glyph_form   = static_cast<uint8_t>(form ? FONT_GLYPH_FORM_OUTLINE : 0);
	detail.metrics_form = 1;
	const uint32_t codes[] = {'A', 'g', 'O', 0x3042u, extra};
	for (uint32_t code : codes) {
		FontGlyphMetrics metrics {};
		(void)FontGetCharGlyphMetrics(font, code, &metrics);
		void* glyph = nullptr;
		if (FontGenerateCharGlyph(font, code, &detail, &glyph) == OK) {
			(void)FontGlyphRefersOutline(glyph);
			(void)FontDeleteGlyph(nullptr, &glyph);
		}
	}
	(void)FontCloseFont(font);
	return 0;
}
