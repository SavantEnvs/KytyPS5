// ZArchive game-dump reader (src/common/archive.cpp + the patched ZArchive reader and zstd): opens
// the input as a .zar archive, walks its directory tree and reads every file through ArchiveFile.
#include "common/archive.h"
#include "fuzz_common.h"

#include <cstdio>
#include <string>
#include <vector>

static void Walk(const std::filesystem::path& archive, const std::filesystem::path& dir, int depth,
                 int& budget) {
	if (depth > 8) {
		return;
	}
	for (const auto& e : Common::GetArchiveDirEntries(Common::MakeArchivePath(archive, dir))) {
		if (--budget < 0) {
			return;
		}
		auto member = dir / e.name;
		auto vpath  = Common::MakeArchivePath(archive, member);
		(void)Common::GetArchiveInfo(vpath);
		if (!e.is_file) {
			Walk(archive, member, depth + 1, budget);
			continue;
		}
		auto f = Common::OpenArchiveFile(vpath);
		if (!f) {
			continue;
		}
		std::vector<uint8_t> buf(4096);
		uint32_t             got = 0;
		uint64_t             total = 0;
		do {
			f->Read(buf.data(), static_cast<uint32_t>(buf.size()), &got);
			total += got;
		} while (got > 0 && total < (1u << 20));
		if (f->Size() > 1) {
			f->Seek(f->Size() / 2);
			f->Read(buf.data(), 16, &got);
		}
	}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	auto path = kyty_fuzz::WriteTemp(data, size, ".zar");
	{
		auto reader = Common::OpenArchive(path);
		if (reader) {
			int budget = 256;
			Walk(path, "", 0, budget);
		}
	}
	std::remove(path.c_str());
	return 0;
}
