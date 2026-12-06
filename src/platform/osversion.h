#pragma once

namespace Platform {

// Platform shim, not a conversion: GetVersionExA (the import at 0x7E1184) as the
// game reads it. Without a handler: on Windows the real call (what the
// system tells a program without a compatibility manifest; a failed call
// answers zeros); the host answers Windows NT 5.1, build 2600, no service
// pack, a stand-in. A test installs a handler to answer another.
struct OSVersionInfo
{
	unsigned Major = 5;
	unsigned Minor = 1;
	unsigned Build = 2600;
	unsigned PlatformId = 2; // 1 VER_PLATFORM_WIN32_WINDOWS (95/98/Me), 2 VER_PLATFORM_WIN32_NT
	char ServicePack[128] = {};
};
void Get_OS_Version(OSVersionInfo * info);
extern void (*GetOSVersionHandler)(OSVersionInfo * info);

} // namespace Platform

// (?) The Windows version the game runs on, read once at startup (the
// object at 0x887598, 0x90 bytes, built by the initializer 0x40FF10).
// YRpp does not declare it: every name here is by behavior. The network
// code reads it (IPXInterfaceClass skips a socket option Windows 95 lacks).
class OSVersionClass
{
public:
	// Everything zero and false, then GetVersionExA's answer: the major,
	// minor and build numbers, Windows 95/98/Me (platform 1) or NT
	// (platform 2), and the service pack text (at most 127 characters).
	OSVersionClass();

	// The game's object.
	static OSVersionClass Instance; // 0x887598

	// (?) The version's name with the service pack (0x776F40; no caller
	// reaches it), in NameBuffer: for Windows 95/98/Me "Windows 95 " when
	// the version is 4.0, then "Windows 98 " when it is above 4 or 4.10 and
	// on; for NT "Windows NT 5 " from version 5, then always "Windows NT 4 "
	// over it (quirk kept: NT is always named 4); the service pack text
	// appended (strcat). The buffer is not cleared first: a version none of
	// these name keeps the last name and appends the service pack again
	// (quirk kept; past the 256 bytes the executable overruns, FIX
	// OSVersionNameBound stops there). Versions compared signed. Answers
	// NameBuffer. Wave 26 (w26b12); named by behavior.
	char const * Name() const;
	static char NameBuffer[0x100]; // 0xB72F60

	unsigned Major = 0;         // +0x00
	unsigned Minor = 0;         // +0x04
	unsigned Build = 0;         // +0x08
	char ServicePack[128] = {}; // +0x0C  the last byte (+0x8B) always 0
	bool IsWin9x = false;       // +0x8C
	bool IsWinNT = false;       // +0x8D
};
