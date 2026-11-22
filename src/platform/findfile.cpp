// The find-file shim (see platform/findfile.h).

#include "platform/findfile.h"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>

namespace Platform {

void * (*FindFirstHandler)(char const * pattern, FindData * data) = nullptr;
int (*FindNextHandler)(void * handle, FindData * data) = nullptr;
int (*FindCloseHandler)(void * handle) = nullptr;

namespace {

// The one search the host default keeps open.
int HostSearch = 0;

} // namespace

void * Find_Invalid()
{
	return reinterpret_cast<void *>(~static_cast<std::uintptr_t>(0));
}

void * Find_First(char const * pattern, FindData * data)
{
	if (FindFirstHandler != nullptr) {
		return FindFirstHandler(pattern, data);
	}
	std::string path = pattern != nullptr ? pattern : "";
	for (char & c : path) {
		if (c == '\\') {
			c = '/';
		}
	}
	std::error_code error;
	std::filesystem::file_status const status = std::filesystem::status(path, error);
	if (path.empty() || error || !std::filesystem::exists(status)) {
		return Find_Invalid();
	}
	data->Attributes = std::filesystem::is_directory(status) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
	std::filesystem::file_time_type const written = std::filesystem::last_write_time(path, error);
	if (!error) {
		// 100 ns steps since 1601: the host's time since 1970 plus 134,774 days.
		long long const ticks = std::chrono::duration_cast<std::chrono::nanoseconds>(
			std::chrono::file_clock::to_sys(written).time_since_epoch()).count() / 100
			+ 134774ll * 864000000000ll;
		unsigned const low = static_cast<unsigned>(static_cast<unsigned long long>(ticks));
		unsigned const high = static_cast<unsigned>(static_cast<unsigned long long>(ticks) >> 32);
		data->CreationTime[0] = data->LastAccessTime[0] = data->LastWriteTime[0] = low;
		data->CreationTime[1] = data->LastAccessTime[1] = data->LastWriteTime[1] = high;
	}
	if (!std::filesystem::is_directory(status)) {
		std::uintmax_t const size = std::filesystem::file_size(path, error);
		if (!error) {
			data->FileSizeHigh = static_cast<unsigned>(static_cast<unsigned long long>(size) >> 32);
			data->FileSizeLow = static_cast<unsigned>(size);
		}
	}
	std::string const name = std::filesystem::path(path).filename().string();
	std::strncpy(data->FileName, name.c_str(), sizeof(data->FileName) - 1);
	data->FileName[sizeof(data->FileName) - 1] = '\0';
	return &HostSearch;
}

int Find_Next(void * handle, FindData * data)
{
	if (FindNextHandler != nullptr) {
		return FindNextHandler(handle, data);
	}
	return 0;
}

int Find_Close(void * handle)
{
	if (FindCloseHandler != nullptr) {
		return FindCloseHandler(handle);
	}
	return handle == &HostSearch ? 1 : 0;
}

} // namespace Platform
