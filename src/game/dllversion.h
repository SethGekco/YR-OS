#pragma once

// (?) A system module's version as its DllGetVersion export reports it
// (wave 22b, lower range). WinMain (0x6BB9A0) asks it of "comctl32.dll"
// and complains below 4.70 (0x40046). Name by behavior.

#include "platform/systemcall.h"

// DLLVERSIONINFO as the executable hands it over (0x14 bytes, cbSize
// first; every other field zero before the call).
struct DllVersionInfo32
{
	unsigned Size = 0;     // +0x00  cbSize, 0x14
	unsigned Major = 0;    // +0x04
	unsigned Minor = 0;    // +0x08
	unsigned Build = 0;    // +0x0C
	unsigned Platform = 0; // +0x10
};

// The export's type: an HRESULT, negative on failure (__stdcall on 32-bit
// Windows: platform/systemcall.h).
using DllGetVersionProc = long (OPENYR_SYSTEM_CALL *)(DllVersionInfo32 * info);

// (?) The version of the module `name` (a __fastcall, the name in ECX):
// (major << 16) | minor, both cut to 16 bits; 0 when the module does not
// load (LoadLibraryA), has no "DllGetVersion" (0x8201D4) or the call
// fails. A loaded module is freed again (FreeLibrary). Through the
// platform shims (platform/crashprobe.h, platform/module.h).
unsigned Get_Dll_Version(char const * name);
