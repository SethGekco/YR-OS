#include "platform/dircopy.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#else
#include <filesystem>
#include <string>
#include <system_error>
#endif

namespace Platform {

int (*CreateDirectoryHandler)(char const * path) = nullptr;
int (*CopyFileHandler)(char const * from, char const * to, int failIfExists) = nullptr;

#ifndef _WIN32

namespace {

std::string Host_Path(char const * path)
{
	std::string host = path != nullptr ? path : "";
	for (char & c : host) {
		if (c == '\\') {
			c = '/';
		}
	}
	return host;
}

} // namespace

#endif

int Create_Directory(char const * path)
{
	if (CreateDirectoryHandler != nullptr) {
		return CreateDirectoryHandler(path);
	}
#ifdef _WIN32
	return ::CreateDirectoryA(path, nullptr); // 0x7E1108, no security attributes
#else
	std::string const host = Host_Path(path);
	if (host.empty()) {
		return 0;
	}
	std::error_code error;
	return std::filesystem::create_directory(host, error) && !error ? 1 : 0;
#endif
}

int Copy_File(char const * from, char const * to, int failIfExists)
{
	if (CopyFileHandler != nullptr) {
		return CopyFileHandler(from, to, failIfExists);
	}
#ifdef _WIN32
	return ::CopyFileA(from, to, failIfExists); // 0x7E1104
#else
	std::string const source = Host_Path(from);
	std::string const target = Host_Path(to);
	if (source.empty() || target.empty()) {
		return 0;
	}
	std::error_code error;
	std::filesystem::copy_options const options = failIfExists != 0
		? std::filesystem::copy_options::none
		: std::filesystem::copy_options::overwrite_existing;
	return std::filesystem::copy_file(source, target, options, error) && !error ? 1 : 0;
#endif
}

} // namespace Platform
