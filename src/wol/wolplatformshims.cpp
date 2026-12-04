// Platform shims of the online code (wol/wolplatformshims.h).

#include "wol/wolplatformshims.h"

#include <cctype>
#include <cstring>

#include <unistd.h>

namespace Platform {

int (*ComputerNameHandler)(char * buffer, unsigned * size) = nullptr;

int Get_Computer_Name(char * buffer, unsigned * size)
{
	if (ComputerNameHandler != nullptr) {
		return ComputerNameHandler(buffer, size);
	}
	char host[256] = {};
	if (gethostname(host, sizeof(host) - 1) != 0) {
		host[0] = 0;
	}
	std::size_t length = std::strlen(host);
	if (length > 15) {
		length = 15;
	}
	if (size == nullptr || buffer == nullptr || *size < length + 1) {
		if (size != nullptr) {
			*size = static_cast<unsigned>(length + 1);
		}
		return 0;
	}
	for (std::size_t i = 0; i < length; ++i) {
		buffer[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(host[i])));
	}
	buffer[length] = 0;
	*size = static_cast<unsigned>(length);
	return 1;
}

} // namespace Platform
