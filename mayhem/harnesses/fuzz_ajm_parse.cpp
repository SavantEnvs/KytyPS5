// AJM (src/libs/ajm.cpp): sceAjmDecMp3ParseFrame parses a guest MP3 frame header and
// sceAjmDecAt9ParseConfigData the ATRAC9 config block a guest passes to set up a decoder (through
// LibAtrac9's own config parser). The .cpp is included, as upstream's tests/AjmResampleTests.cpp
// does.
//
// Input: byte 0 bit 0 = ATRAC9 config (else MP3), bit 1 = parse_ofl. ATRAC9: the next
// ATRAC9_CONFIG_DATA_SIZE bytes are the config (the fixed-size config_data field of
// AjmDecAt9InitializeParameters, so a shorter input is rejected). MP3: the rest is the bitstream;
// each parsed frame is skipped by its frame_size and the next header is parsed, as a game walks a
// stream.
#include "libs/ajm.cpp"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace Libs::Audio;
using namespace Libs::Audio::Ajm;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 1) {
		return -1;
	}
	const uint8_t mode = data[0];
	data++;
	size--;
	if ((mode & 1u) != 0) {
		if (size < ATRAC9_CONFIG_DATA_SIZE) {
			return -1;
		}
		const std::vector<uint8_t> config(data, data + ATRAC9_CONFIG_DATA_SIZE);
		AjmDecAt9ConfigDataInfo    info {};
		(void)AjmDecAt9ParseConfigData(config.data(), &info);
		return 0;
	}
	// Exact-size copy, so a read past the guest buffer is caught.
	const std::vector<uint8_t> stream(data, data + size);
	const int                  parse_ofl = (mode >> 1) & 1;
	size_t                     offset    = 0;
	for (int frames = 0; frames < 64 && offset < stream.size(); frames++) {
		AjmDecMp3ParseFrameInfo info {};
		if (AjmDecMp3ParseFrame(stream.data() + offset, stream.size() - offset, parse_ofl, &info) != OK ||
		    info.frame_size == 0) {
			break;
		}
		offset += info.frame_size;
	}
	return 0;
}
