#include "platform/dircopy.h"

#include <filesystem>
#include <string>
#include <system_error>

namespace Platform {

int (*CreateDirectoryHandler)(char const * path) = nullptr;
int (*CopyFileHandler)(char const * from, char const * to, int failIfExists) = nullptr;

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

int Create_Directory(char const * path)
{
	if (CreateDirectoryHandler != nullptr) {
		return CreateDirectoryHandler(path);
	}
	std::string const host = Host_Path(path);
	if (host.empty()) {
		return 0;
	}
	std::error_code error;
	return std::filesystem::create_directory(host, error) && !error ? 1 : 0;
}

int Copy_File(char const * from, char const * to, int failIfExists)
{
	if (CopyFileHandler != nullptr) {
		return CopyFileHandler(from, to, failIfExists);
	}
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
}

} // namespace Platform
