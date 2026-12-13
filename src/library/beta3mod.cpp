#include "library/beta3.h"

#include "ini/cciniclass.h"
#include "library/library.h"

#include <cctype>
#include <cstdio>
#include <cstring>

// Not game functions: library Beta 3's -MOD<path> and its primary-rules
// keys (NPatch_Docs_ExtendedCommandLineSwitches.htm, NPatch_Docs_Misc.htm);
// beta3.h.

namespace Library {
namespace Beta3 {

namespace {

// The mod's folder with its trailing separator, empty for none.
char ModFolder[260] = "";

bool Starts_With_Mod(char const * argument)
{
	char const * const prefix = "-MOD";
	for (int index = 0; index < 4; ++index) {
		if (std::toupper(static_cast<unsigned char>(argument[index])) != prefix[index]) {
			return false;
		}
	}
	return true;
}

} // namespace

void Start_Up(int argc, char const * const * argv)
{
	for (int index = 1; index < argc; ++index) {
		char const * const argument = argv[index];
		if (argument == nullptr || !Starts_With_Mod(argument) || argument[4] == '\0') {
			continue;
		}
		Set_Mod_Folder(argument + 4);
	}
}

void Set_Mod_Folder(char const * folder)
{
	ModFolder[0] = '\0';
	if (folder == nullptr || folder[0] == '\0') {
		return;
	}
	std::size_t const length = std::strlen(folder);
	if (length + 2 > sizeof(ModFolder)) {
		return;
	}
	std::memcpy(ModFolder, folder, length + 1);
	char const last = folder[length - 1];
	if (last != '\\' && last != '/' && last != ':') {
		// The folder's own separator ('/' when it has one, else '\\').
		ModFolder[length] = std::strchr(folder, '/') != nullptr ? '/' : '\\';
		ModFolder[length + 1] = '\0';
	}
}

char const * Mod_Folder()
{
	return In_Series() ? ModFolder : "";
}

char const * Mod_File(char const * fileName)
{
	if (!In_Series() || ModFolder[0] == '\0' || fileName == nullptr || fileName[0] == '\0') {
		return nullptr;
	}
	// A name with its own drive or root stays as it is.
	if (fileName[0] == '\\' || fileName[0] == '/' || std::strchr(fileName, ':') != nullptr) {
		return nullptr;
	}
	static char path[260];
	if (std::strlen(ModFolder) + std::strlen(fileName) + 1 > sizeof(path)) {
		return nullptr;
	}
	std::snprintf(path, sizeof(path), "%s%s", ModFolder, fileName);
	return path;
}

bool Primary_Rules(CCINIClass const * ini)
{
	return !In_Series() || ini == CCINIClass::INI_Rules;
}

void Reset_Mod()
{
	ModFolder[0] = '\0';
}

} // namespace Beta3
} // namespace Library
