#pragma once

#include <string>
#include <utility>
#include <vector>

namespace Platform {

// Platform shim, not a conversion: the version resource of the game's
// module as the executable reads it: GetModuleFileNameA of the module
// (the handle at 0xB732F0), GetFileVersionInfoSizeA and GetFileVersionInfoA
// on that file (imports), then VerQueryValueA on the data. Without a
// handler the host has none (the size query answers 0); a test installs a
// handler to give one.
struct VersionResource
{
	// The module's file name was found and has version data.
	bool Found = false;
	// "\VarFileInfo\Translation": its first language and code page; false
	// when the value is missing or empty.
	bool HasTranslation = false;
	unsigned short Language = 0;
	unsigned short CodePage = 0;
	// The string values by their sub-block, e.g.
	// "\StringFileInfo\040904b0\ProductVersion".
	std::vector<std::pair<std::string, std::string>> Strings;

	// VerQueryValueA of a string: the value, or null when the sub-block is
	// missing or the value empty (a length of 0).
	char const * Find(char const * subBlock) const;
};
void Get_Version_Resource(VersionResource * resource);
extern void (*GetVersionResourceHandler)(VersionResource * resource);

} // namespace Platform
