// libCes (src/libs/libCes.cpp): guest Shift-JIS/CP932 strings converted to UTF-8 into a guest-sized
// buffer (sceCesMbcsStrToUtf8Str / sceCesMbcsStrGetUtf8Len), plus the UTF-8 <-> CP1252 single-byte
// helpers. File-static functions, so the .cpp is included, as upstream's tests/CesTests.cpp does.
//
// Input: byte 0 = output capacity (0..255), byte 1 = source limit (0 = up to the NUL); the rest is
// the source string (NUL-terminated copy: the API reads up to the NUL when the limit is 0).
#include "libs/libCes.cpp"

#include <algorithm>
#include <string>
#include <vector>

namespace Loader {
void SymbolDatabase::Add(const SymbolResolve&, uint64_t, const std::string&) {}
namespace Timer {
double GetTimeMs() {
	return 0.0;
}
} // namespace Timer
} // namespace Loader

using namespace Libs::LibCes;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 2) {
		return -1;
	}
	const uint32_t capacity = data[0];
	std::vector<uint8_t> src(data + 2, data + size);
	src.push_back(0);
	// A nonzero limit may not exceed the buffer the guest owns.
	const uint32_t limit =
	    data[1] == 0 ? 0u : std::min<uint32_t>(data[1], static_cast<uint32_t>(src.size()));

	CesProfile profile {};
	CesContext context {};
	CesUcsProfileInitSJis1997Cp932(&profile);
	if (CesMbcsUcsContextInit(&context, &profile) != 0) {
		return 0;
	}
	uint32_t consumed = 0;
	uint32_t produced = 0;
	(void)CesMbcsStrGetUtf8Len(&context, src.data(), limit, &consumed, &produced);
	std::vector<uint8_t> out(capacity);
	(void)CesMbcsStrToUtf8Str(&context, src.data(), limit, &consumed,
	                          capacity == 0 ? nullptr : out.data(), capacity, &produced);

	// UTF-8 <-> CP1252: walk the same bytes as UTF-8 one character at a time.
	const uint8_t* cp1252 = CesRefersUcsProfileCp1252();
	size_t         off    = 2;
	while (off < size) {
		uint32_t used = 0;
		uint8_t  sbc  = 0;
		(void)CesUtf8ToSbc(data + off, static_cast<uint32_t>(size - off), &used, cp1252, &sbc);
		uint8_t  utf8[4];
		uint32_t len = 0;
		(void)CesSbcToUtf8(cp1252, sbc, utf8, static_cast<uint32_t>(sizeof(utf8)), &len);
		off += used == 0 ? 1 : used;
	}
	return 0;
}
