// libPsml (src/libs/libPsml.cpp): scePsmlDispatch / sceLegacyDispatch take a guest dispatch
// parameter block with up to six guest texture descriptors (8 dwords each), validate them against
// the context and write a PSSR PM4 packet into the guest's command space. Set up as
// tests/PsmlTests.cpp does: Trinity mode on, a shared resource and a context created from guest
// memory blocks. The .cpp is included because the entry points are file-local (as
// fuzz_http_uri does for libHttp).
//
// Each input creates and releases its own shared resource and context, so no library state
// outlives the input; only Initialize() runs once (it is idempotent after the first call).
//
// Input (zero-padded when short):
//   byte 0      bit 0 = legacy dispatch, bits 1-2 = memory profile, bit 3 = shared context,
//               bits 4-7 = null mask for the first four textures (output, color, motion, prev depth)
//   byte 1      bit 0/1 = depth / exposure texture present, bit 2 = VR lookup present
//   bytes 2-5   context width / height (u16 each)
//   bytes 6-9   command space size in dwords (mod 0x4003); the buffer is exactly that size
//   then 6 x 32 bytes of texture descriptors, then the raw parameter block (pointer fields are
//   replaced by the descriptors above).
#include "libs/libPsml.cpp"

#include <cstdint>
#include <cstring>
#include <vector>

namespace Loader {
bool SystemContentIsTrinityMode() {
	return true;
}
} // namespace Loader

using namespace Libs::LibPsml;

namespace {
size_t Take(const uint8_t*& data, size_t& size, void* out, size_t n) {
	std::memset(out, 0, n);
	const size_t k = n < size ? n : size;
	std::memcpy(out, data, k);
	data += k;
	size -= k;
	return k;
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 10) {
		return -1;
	}
	static const int init = Initialize();
	(void)init;

	uint8_t  mode[2];
	uint16_t wh[2];
	uint32_t dwords = 0;
	Take(data, size, mode, sizeof(mode));
	Take(data, size, wh, sizeof(wh));
	Take(data, size, &dwords, sizeof(dwords));
	dwords %= 0x4003u;
	uint32_t textures[6][8];
	Take(data, size, textures, sizeof(textures));

	const bool     legacy     = (mode[0] & 1u) != 0;
	const uint32_t profile    = (mode[0] >> 1) & 3u;
	const bool     use_shared = (mode[0] & 8u) != 0;
	const uint32_t present    = (static_cast<uint32_t>(mode[0]) >> 4) | ((mode[1] & 3u) << 4);
	const bool     vr         = (mode[1] & 4u) != 0;

	static const std::vector<DirectMemoryBlock> blocks(200, DirectMemoryBlock {0, MEMORY_BLOCK_SIZE});
	void*                  shared = nullptr;
	if (use_shared) {
		SharedParameters sp {};
		sp.memory = {profile, 0, blocks.data(), blocks.size()};
		(void)CreateSharedResources(&shared, &sp);
	}
	ContextParameters cp {};
	cp.memory = {profile, 0, blocks.data(), 1};
	cp.width  = wh[0];
	cp.height = wh[1];
	cp.shared = shared;
	void* context = nullptr;
	const int created = use_shared ? CreateSharedContext(&context, &cp) : CreatePrivateContext(&context, &cp);
	if (created == OK) {
		std::vector<uint32_t> cmd(dwords == 0 ? 1 : dwords);
		const CommandSpace    space {cmd.data(), dwords};
		const uint32_t*       ptrs[6];
		for (int i = 0; i < 6; i++) {
			ptrs[i] = ((present >> i) & 1u) != 0 ? textures[i] : nullptr;
		}
		static const uint32_t vr_table[4] = {};
		if (legacy) {
			LegacyDispatchParameters params;
			Take(data, size, &params, sizeof(params));
			std::memcpy(params.render, ptrs, sizeof(ptrs));
			(void)LegacyDispatch(context, &space, &params);
		} else {
			DispatchParameters params;
			Take(data, size, &params, sizeof(params));
			params.output         = ptrs[0];
			params.color          = ptrs[1];
			params.motion         = ptrs[2];
			params.previous_depth = ptrs[3];
			params.depth          = ptrs[4];
			params.exposure       = ptrs[5];
			params.vr_lookup      = vr ? vr_table : nullptr;
			(void)Dispatch(context, &space, &params);
		}
		uint32_t packet = 0;
		(void)GetPacketSize(context, &packet);
		float bias = 0;
		(void)GetMipmapBias(context, &bias, wh[1], wh[0]);
		(void)ReleaseContext(context);
	}
	if (shared != nullptr) {
		(void)ReleaseSharedResources(shared);
	}
	return 0;
}
