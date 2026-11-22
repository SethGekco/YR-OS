#include "game/dllversion.h"

#include "platform/crashprobe.h"
#include "platform/module.h"

static_assert(sizeof(DllVersionInfo32) == 0x14);

// gamemd 0x4AECD0 Get_Dll_Version(char const *) (?)
unsigned Get_Dll_Version(char const * name)
{
	unsigned version = 0;
	void * const module = Platform::Load_Library(name); // 0x7E1220
	if (module == nullptr) {
		return version;
	}
	auto const get = reinterpret_cast<DllGetVersionProc>(Platform::Get_Proc_Address(module, "DllGetVersion")); // 0x7E1250
	if (get != nullptr) {
		DllVersionInfo32 info;
		info.Size = 0x14;
		if (get(&info) >= 0) {
			version = (info.Major & 0xFFFFu) << 16 | (info.Minor & 0xFFFFu);
		}
	}
	Platform::Free_Library(module); // 0x7E1224
	return version;
}
