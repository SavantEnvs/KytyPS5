// Trophy package / UDS loader (src/common/trophies.cpp): parses the binary trophy container a game
// dump ships (big-endian tables, embedded JSON), UDS rule packages and saved unlock data.
// Byte 0 selects the loader; the rest is the file content.
#include "common/trophies.h"
#include "fuzz_common.h"

#include <cstdio>
#include <filesystem>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	if (size < 1) {
		return -1;
	}
	namespace T     = Common::Trophies;
	const uint8_t m = data[0];
	auto path       = kyty_fuzz::WriteTemp(data + 1, size - 1, ".dat");
	switch (m % 4) {
		case 0: {
			auto pkg = T::LoadPackage(path, static_cast<int>(m >> 2) % 32);
			T::UnlockData unlocks;
			(void)T::GetProgress(pkg, unlocks);
			uint64_t v = 1;
			for (const auto& [name, rules] : pkg.event_rules) {
				std::map<std::string, T::UdsInteger> props;
				for (const auto& rule : rules) {
					props[rule.input] = T::UdsInteger(v);
					v                 = v * 3 + 1;
				}
				(void)T::ApplyUdsEvent(pkg, unlocks, name, props);
			}
			for (const auto& [id, trophy] : pkg.trophies) {
				(void)T::TrophyProgress(trophy, unlocks);
			}
			break;
		}
		case 1: {
			auto rules = T::LoadUdsRules(path);
			(void)rules;
			break;
		}
		case 2: {
			auto ids = T::LoadActivityIds(path);
			(void)ids;
			break;
		}
		default: {
			auto unlocks = T::LoadUnlockData(path);
			T::Package pkg;
			(void)T::GetProgress(pkg, unlocks);
			break;
		}
	}
	std::remove(path.c_str());
	return 0;
}
