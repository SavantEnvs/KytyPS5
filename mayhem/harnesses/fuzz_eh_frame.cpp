// Guest ELF .eh_frame_hdr decoder (src/loader/guestInstructionPatcher.cpp):
// DecodeEhFrameFunctionStarts reads the header and binary-search table of a loaded guest module
// (the runtime linker passes the PT_GNU_EH_FRAME segment, src/loader/runtimeLinker.cpp) to find
// the function starts the instruction patcher works from.
//
// Input: the .eh_frame_hdr bytes, copied into an exact-size heap buffer so a read past the
// segment is caught.
#include "loader/guestInstructionPatcher.h"

#include <cstdint>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size == 0) {
		return -1;
	}
	const std::vector<uint8_t> segment(data, data + size);
	std::vector<uintptr_t>     starts;
	(void)Loader::DecodeEhFrameFunctionStarts(reinterpret_cast<uint64_t>(segment.data()), segment.size(),
	                                          &starts);
	return 0;
}
