#include "platform/osversion.h"

#include "runtime/fixes.h"

#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

void (*GetOSVersionHandler)(OSVersionInfo * info) = nullptr;

void Get_OS_Version(OSVersionInfo * info)
{
	if (GetOSVersionHandler != nullptr) {
		GetOSVersionHandler(info);
		return;
	}
#ifdef _WIN32
	// OSVERSIONINFOA, dwOSVersionInfoSize 0x94 as the executable sets it;
	// a failed call leaves the zeroed structure.
	OSVERSIONINFOA version;
	std::memset(&version, 0, sizeof version);
	version.dwOSVersionInfoSize = sizeof version;
	::GetVersionExA(&version); // 0x7E1184
	info->Major = version.dwMajorVersion;
	info->Minor = version.dwMinorVersion;
	info->Build = version.dwBuildNumber;
	info->PlatformId = version.dwPlatformId;
	std::memcpy(info->ServicePack, version.szCSDVersion, sizeof info->ServicePack);
#else
	*info = OSVersionInfo();
#endif
}

} // namespace Platform

// gamemd 0x40FF10 OSVersionClass::Instance initializer (?)
// gamemd 0x40FF30 OSVersionClass::Instance exit routine (?)
OSVersionClass OSVersionClass::Instance; // 0x887598

// gamemd 0x776EB0 OSVersionClass::OSVersionClass() (?)
OSVersionClass::OSVersionClass()
{
	// The fields start zero and false (their initializers).
	Platform::OSVersionInfo info;
	Platform::Get_OS_Version(&info); // GetVersionExA, dwOSVersionInfoSize 0x94
	Major = info.Major;
	Build = info.Build;
	Minor = info.Minor;
	if (info.PlatformId == 1) {
		IsWin9x = true;
	} else if (info.PlatformId == 2) {
		IsWinNT = true;
	}
	std::strncpy(ServicePack, info.ServicePack, 0x7F); // _strncpy 0x7C91D0
	ServicePack[0x7F] = '\0'; // +0x8B
}

char OSVersionClass::NameBuffer[0x100] = {}; // 0xB72F60

// gamemd 0x776F40 OSVersionClass::Name() const (?)
// gamemd 0x776F70 OSVersionClass::Name() const (no function starts there: part of 0x776F40)
char const * OSVersionClass::Name() const
{
	int const major = static_cast<int>(Major); // signed compares (jg, jl)
	int const minor = static_cast<int>(Minor);
	if (IsWin9x) { // +0x8C
		if (major == 4 && minor == 0) {
			std::strcpy(NameBuffer, "Windows 95 "); // 0x849DE8
		}
		if (IsWin9x && (major > 4 || (major == 4 && minor >= 10))) {
			std::strcpy(NameBuffer, "Windows 98 "); // 0x849DF4
		}
	}
	if (IsWinNT) { // +0x8D
		if (major >= 5) {
			std::strcpy(NameBuffer, "Windows NT 5 "); // 0x849E10
		}
		if (IsWinNT) {
			// Quirk kept: whatever the version, NT 4 last.
			std::strcpy(NameBuffer, "Windows NT 4 "); // 0x849E00
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX OSVersionNameBound: the executable appends without a bound
		// and overruns the 256 bytes when called again for a version none
		// of the names fits; this stops at the end of the buffer.
		std::size_t const used = std::strlen(NameBuffer);
		std::strncat(NameBuffer, ServicePack, sizeof(NameBuffer) - 1 - used);
	} else {
		std::strcat(NameBuffer, ServicePack); // +0x0C, inline
	}
	return NameBuffer;
}
