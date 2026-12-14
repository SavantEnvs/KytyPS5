// Game-dump system content (src/loader/systemContent.cpp): SystemContentLoadParamSfo reads a
// dump's sce_sys/param.json, sce_sys/playgo-chunk.dat, playgo-chunks.xml / playgo-chunkdefs.xml
// and Data/chunkmanifest, then the loader and libPlayGo query them through the
// SystemContentParamSfoGet* / SystemContentGetChunksNum accessors.
//
// libFuzzer target. Psf::OpenJson (systemContent.cpp:111-138) accepts a param.json only if
// nlohmann::ordered_json::parse(begin, end, nullptr, false) gives a non-empty object; otherwise
// Psf::IsValid() is false and SystemContentLoadParamSfo refuses the dump with EXIT()
// (systemContent.cpp:607-609). That is the loader's own validity check, so an input whose
// param.json section fails exactly that check is rejected with -1 before the loader runs; every
// other input reaches it. (A file-input build of this program died with SIGILL at launch under
// Mayhem's non-libFuzzer runner, runs #1 and #2, while the same code fuzzes under libFuzzer.)
//
// Input: the files' contents separated by the marker "--KYTY--", in the order
//   param.json, playgo-chunk.dat, playgo-chunks.xml, playgo-chunkdefs.xml, Data/chunkmanifest.
// A missing section means the file is absent. The files are written into a fresh directory
// under $TMPDIR (fallback /tmp), laid out as playgo_tests (tests/PlayGoTests.cpp) lays out a dump.
#include "common/emulatorConfig.h"
#include "common/logging/log.h"
#include "common/subsystems.h"
#include "common/threads.h"
#include <nlohmann/json.hpp>
#include "loader/systemContent.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
void Init() {
	static bool done = false;
	if (done) {
		return;
	}
	done = true;
	static Common::Subsystems subsystems;
	Common::InitializeThreads();
	subsystems.Initialize<Config::Lifecycle>();
	Config::ConfigOptions options;
	options.printf_direction = Config::LogDirection::Silent;
	Config::Load(options);
	subsystems.Initialize<Log::Lifecycle>();
}

void Put(const std::filesystem::path& path, std::string_view bytes) {
	std::filesystem::create_directories(path.parent_path());
	std::ofstream(path, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	Init();
	const std::string_view input(reinterpret_cast<const char*>(data), size);
	constexpr std::string_view marker = "--KYTY--";
	std::vector<std::string_view> parts;
	size_t pos = 0;
	while (parts.size() < 4) {
		const auto next = input.find(marker, pos);
		if (next == std::string_view::npos) {
			break;
		}
		parts.push_back(input.substr(pos, next - pos));
		pos = next + marker.size();
	}
	parts.push_back(input.substr(pos));

	// The loader's precondition on param.json: see the header comment.
	const auto param_json = nlohmann::ordered_json::parse(parts[0].data(), parts[0].data() + parts[0].size(),
	                                                      nullptr, false);
	if (parts[0].empty() || param_json.is_discarded() || !param_json.is_object()) {
		return -1;
	}

	const char* tmp = std::getenv("TMPDIR");
	std::string root_tmpl = std::string(tmp != nullptr && *tmp != '\0' ? tmp : "/tmp") + "/kytysfoXXXXXX";
	if (mkdtemp(root_tmpl.data()) == nullptr) {
		std::abort();
	}
	const std::filesystem::path root(root_tmpl);
	const auto param = root / "sce_sys" / "param.json";
	const std::filesystem::path files[] = {param, root / "sce_sys" / "playgo-chunk.dat",
	                                       root / "playgo-chunks.xml", root / "playgo-chunkdefs.xml",
	                                       root / "Data" / "chunkmanifest"};
	for (size_t i = 0; i < parts.size(); i++) {
		Put(files[i], parts[i]);
	}

	Loader::SystemContentLoadParamSfo(param);

	static const char* const ints[]    = {"ATTRIBUTE", "ATTRIBUTE3", "USER_DEFINED_PARAM_1",
	                                      "USER_DEFINED_PARAM_4"};
	static const char* const strings[] = {"TITLE_ID", "CONTENT_ID", "APP_VER", "TITLE"};
	for (const char* name : ints) {
		int32_t v = 0;
		(void)Loader::SystemContentParamSfoGetInt(name, &v);
	}
	for (const char* name : strings) {
		std::string s;
		(void)Loader::SystemContentParamSfoGetString(name, &s);
		char small[10];
		char big[256];
		(void)Loader::SystemContentParamSfoGetString(name, small, sizeof(small));
		(void)Loader::SystemContentParamSfoGetString(name, big, sizeof(big));
	}
	(void)Loader::SystemContentGetMemoryParams();
	(void)Loader::SystemContentIsTrinityMode();
	std::filesystem::path icon;
	(void)Loader::SystemContentGetIconPath(&icon);
	uint32_t chunks = 0;
	(void)Loader::SystemContentGetChunksNum(&chunks);

	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	return 0;
}
