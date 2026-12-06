// The find-file shim (see platform/findfile.h).

#include "platform/findfile.h"

#include <cstdint>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#else
#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>
#endif

namespace Platform {

void * (*FindFirstHandler)(char const * pattern, FindData * data) = nullptr;
int (*FindNextHandler)(void * handle, FindData * data) = nullptr;
int (*FindCloseHandler)(void * handle) = nullptr;

namespace {

#ifdef _WIN32

// WIN32_FIND_DATAA into the declared fields (the two reserved words are
// not kept).
void Copy_Find_Data(WIN32_FIND_DATAA const & found, FindData * data)
{
	data->Attributes = found.dwFileAttributes;
	data->CreationTime[0] = found.ftCreationTime.dwLowDateTime;
	data->CreationTime[1] = found.ftCreationTime.dwHighDateTime;
	data->LastAccessTime[0] = found.ftLastAccessTime.dwLowDateTime;
	data->LastAccessTime[1] = found.ftLastAccessTime.dwHighDateTime;
	data->LastWriteTime[0] = found.ftLastWriteTime.dwLowDateTime;
	data->LastWriteTime[1] = found.ftLastWriteTime.dwHighDateTime;
	data->FileSizeHigh = found.nFileSizeHigh;
	data->FileSizeLow = found.nFileSizeLow;
	static_assert(sizeof(data->FileName) == sizeof(found.cFileName));
	static_assert(sizeof(data->AlternateFileName) == sizeof(found.cAlternateFileName));
	std::memcpy(data->FileName, found.cFileName, sizeof(data->FileName));
	std::memcpy(data->AlternateFileName, found.cAlternateFileName, sizeof(data->AlternateFileName));
}

#else

// The one search the host default keeps open.
int HostSearch = 0;

#endif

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
#ifdef _WIN32
	WIN32_FIND_DATAA found;
	HANDLE const handle = ::FindFirstFileA(pattern, &found); // 0x7E1208
	if (handle != INVALID_HANDLE_VALUE) {
		Copy_Find_Data(found, data);
	}
	return handle;
#else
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
#endif
}

int Find_Next(void * handle, FindData * data)
{
	if (FindNextHandler != nullptr) {
		return FindNextHandler(handle, data);
	}
#ifdef _WIN32
	WIN32_FIND_DATAA found;
	BOOL const ok = ::FindNextFileA(handle, &found); // 0x7E120C
	if (ok) {
		Copy_Find_Data(found, data);
	}
	return ok;
#else
	return 0;
#endif
}

int Find_Close(void * handle)
{
	if (FindCloseHandler != nullptr) {
		return FindCloseHandler(handle);
	}
#ifdef _WIN32
	return ::FindClose(handle); // 0x7E1300
#else
	return handle == &HostSearch ? 1 : 0;
#endif
}

} // namespace Platform
