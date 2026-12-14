#include "library/gamma6.h"

#include "ini/iniclass.h"
#include "runtime/debuglog.h"

#include <cstring>

// Not game functions: library Gamma 6, Ares 0.8's mod information
// (ui-features/modinfo: uimd.ini's [VersionInfo] Name=, Version=, "purely
// diagnostic", printed in the debug log); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

char const * const Default_Name = "Yuri's Revenge";
char const * const Default_Version = "1.001";
char Name[64] = "Yuri's Revenge"; // at most 63 characters
char Version[64] = "1.001";

} // namespace

void Read_Version(INIClass * ui)
{
	if (!In_Series() || ui == nullptr) {
		return;
	}
	ui->ReadString("VersionInfo", "Name", Default_Name, Name, sizeof(Name));
	ui->ReadString("VersionInfo", "Version", Default_Version, Version, sizeof(Version));
	Debug::Log("Mod: %s, version %s\n", Name, Version);
}

char const * Mod_Name()
{
	return Name;
}

char const * Mod_Version()
{
	return Version;
}

void Reset_Version()
{
	std::strcpy(Name, Default_Name);
	std::strcpy(Version, Default_Version);
}

} // namespace Gamma6
} // namespace Library
