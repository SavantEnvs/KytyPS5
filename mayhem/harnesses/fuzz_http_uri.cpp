// libHttp URI helpers (src/libs/libHttp.cpp): sceHttpUriParse splits a guest URL into a guest-sized
// pool, sceHttpUriEscape percent-encodes a guest string into a guest-sized buffer and
// sceHttpUriBuild re-assembles a parsed element. The functions are file-static, so the .cpp is
// included (as upstream's decoder tests do for their libraries).
//
// Input: byte 0 = pool slack (signed: a pool smaller than required exercises the OUT_OF_MEMORY
// path), byte 1 = sceHttpUriBuild option bits; the rest is the URL (NUL-terminated copy).
#include "libs/libs.h"

// Only the URI helpers are fuzzed: drop InitNet_1_Http's registrations so the rest of the HTTP
// client (Network::Http, the socket layer) is not linked in. Preprocessor only; no upstream edit.
#undef LIB_FUNC
#define LIB_FUNC(n, f) (void)s

#include "libs/libHttp.cpp"

#include <cstring>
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

using namespace Libs::LibHttp;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 2) {
		return -1;
	}
	const auto     slack  = static_cast<int8_t>(data[0]);
	const uint32_t option = data[1];
	const std::string url(reinterpret_cast<const char*>(data + 2), size - 2);
	const char*       src = url.c_str(); // stops at the first NUL, like a guest C string

	size_t required = 0;
	if (HttpUriParse(nullptr, src, nullptr, &required, 0) != 0) {
		(void)HttpUriEscape(nullptr, &required, 0, src);
		return 0;
	}

	// The pool is exactly `prepare` bytes (never 0, which the API treats as "unchecked").
	const int64_t        want    = static_cast<int64_t>(required) + slack;
	const size_t         prepare = want < 1 ? 1 : static_cast<size_t>(want);
	std::vector<char>    pool(prepare);
	SceHttpUriElement    element {};
	size_t               require2 = 0;
	if (HttpUriParse(&element, src, pool.data(), &require2, prepare) == 0) {
		size_t built = 0;
		if (HttpUriBuild(nullptr, &built, 0, &element, option) == 0 && built > 0) {
			std::vector<char> out(built);
			(void)HttpUriBuild(out.data(), &built, out.size(), &element, option);
		}
	}

	size_t escaped = 0;
	if (HttpUriEscape(nullptr, &escaped, 0, src) == 0 && escaped > 0) {
		std::vector<char> out(escaped);
		(void)HttpUriEscape(out.data(), &escaped, out.size(), src);
	}
	return 0;
}
