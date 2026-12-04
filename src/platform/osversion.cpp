#include "platform/osversion.h"

#include <cstring>

namespace Platform {

void (*GetOSVersionHandler)(OSVersionInfo * info) = nullptr;

void Get_OS_Version(OSVersionInfo * info)
{
	if (GetOSVersionHandler != nullptr) {
		GetOSVersionHandler(info);
		return;
	}
	*info = OSVersionInfo();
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
