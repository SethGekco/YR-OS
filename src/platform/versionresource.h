#pragma once

#include <string>
#include <utility>
#include <vector>

namespace Platform {

// Platform shim, not a conversion: the version resource of the game's
// module as the executable reads it: GetModuleFileNameA of the module
// (the handle at 0xB732F0), GetFileVersionInfoSizeA and GetFileVersionInfoA
// on that file (imports 0x7E151C, 0x7E1520), then VerQueryValueA
// (0x7E1518) on the data. A test's handler answers first. Without one, on
// Windows the real calls: the translation as VerQueryValueA answers it,
// and every string the resource's StringFileInfo holds, each value as
// VerQueryValueA answers its sub-block (Find then matches the sub-block's
// text exactly, where VerQueryValueA ignores case). Without a handler the
// host has none (the size query answers 0).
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
