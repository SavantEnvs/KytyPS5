// Shared helper: the trophy and archive loaders take a host path, so each input is written to a
// private scratch file under $TMPDIR (fallback /tmp) and removed after the call.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unistd.h>

namespace kyty_fuzz {
inline std::string WriteTemp(const uint8_t* data, size_t size, const char* suffix) {
	const char* dir = std::getenv("TMPDIR");
	std::string path = std::string(dir != nullptr && *dir != '\0' ? dir : "/tmp") + "/kytyfuzzXXXXXX" + suffix;
	int fd = mkstemps(path.data(), static_cast<int>(std::char_traits<char>::length(suffix)));
	if (fd < 0) {
		std::abort();
	}
	size_t off = 0;
	while (off < size) {
		ssize_t n = write(fd, data + off, size - off);
		if (n <= 0) {
			std::abort();
		}
		off += static_cast<size_t>(n);
	}
	close(fd);
	return path;
}
} // namespace kyty_fuzz
