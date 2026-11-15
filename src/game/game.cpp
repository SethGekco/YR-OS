#include "game/game.h"

#include "winsock/winsockinterfaceclass.h"

#include "file/ramfileclass.h"
#include "game/globals.h"
#include "ipx/ipxmanagerclass.h"
#include "session/sessionclass.h"
#include "ini/iniclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "platform/stricmp.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/pkey.h"

#include <cstdlib>
#include <cstring>

namespace Game {

// gamemd 0x48ACF0 Game::GetFloaterGravity()
double GetFloaterGravity()
{
	return static_cast<double>(RulesClass::Instance->Gravity) * 0.5;
}

// gamemd 0x48ACE0 Game::GetExplosionZAdjust(CoordStruct) (?)
int GetExplosionZAdjust(CoordStruct coords)
{
	(void)coords; // mov eax, -15; ret
	return -15;
}

// gamemd 0x544FF0 Game::AlwaysFalse() (?)
bool AlwaysFalse()
{
	return false;
}

// gamemd 0x532130 Game::PauseStub() (?)
void PauseStub()
{
}

// gamemd 0x6BEC50 Game::Exit(int) (?)
void Exit(int code)
{
	std::exit(code); // 0x7CBDDC
}

// gamemd 0x6BEC60 Game::ShutDown() (?)
void ShutDown()
{
	ShutdownState = 1; // 0xA8EDD8
	Platform_PostMessage(hWnd, 2, 0, 0); // PostMessageA 0x7E14AC: WM_DESTROY
	while (hWnd != nullptr) { // 0xB73550
		Message_Pump(); // 0x5D4D50
		if (ShutdownState != 1) {
			break;
		}
	}
	if (ActiveObjectRegistration != 0xFFFFFFFFul) { // 0x840A74
		Platform_RevokeActiveObject(ActiveObjectRegistration, nullptr); // OLEAUT32 ordinal 34
		ActiveObjectRegistration = 0xFFFFFFFFul;
	}
	Platform_CoDisconnectObject(&Application, 0); // 0x89A29C
	Platform_OleUninitialize();
	if (WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->ReleaseMouse(); // slot 5
		if (WWMouseClass::Instance != nullptr) { // read again
			delete WWMouseClass::Instance; // slot 0, scalar deleting (1)
		}
	}
	WWMouseClass::Instance = nullptr;
	if (MouseShapeAllocated) { // 0xB0BCF4
		if (MouseShape != nullptr) { // 0xB0BCF0
			// The original deletes the shape as an array (delete[]) of
			// 0x24-byte objects: the dword before the block is taken for
			// their count, 0x69E500 runs on each from the last, and the
			// block four bytes early is freed. LoadWholeFileEx made it with
			// a plain operator new (no count before it), so that reads the
			// heap's own header and frees a pointer the heap never gave
			// out. Replaced by its observable intent: the block is freed.
			// The pointer is left as it is, as in the original.
			::operator delete(MouseShape);
		}
		MouseShapeAllocated = false;
	}
	Platform_PostQuitMessage(0); // 0x7E1444
	FreeNetworkInterface(); // 0x5DA720
	FreeGameData(); // 0x6BE1C0
}

// gamemd 0x5DA720 Game::FreeNetworkInterface() (?)
void FreeNetworkInterface()
{
	NetworkText[0] = 0; // 0xA8D610, a 16-bit store
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
	}
	WinsockInterfaceClass::Instance = nullptr;
}

// gamemd 0x5DA6C0 Game::Network::Init()
bool Network::Init()
{
	if (IPXManagerClass::Instance.Init() == 0) { // 0xA8E9C0, 0x540A80
		return false;
	}
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 4 && session.HasDestNet != 0) { // +0x00, +0x23C4
		unsigned char network[4] = {};
		unsigned char node[6] = {}; // an 8-byte stack slot in the executable
		session.DestNet.Get(network, node); // +0x23C8; 0x53EDA0
		// The executable pushes the address of `network`; the callee does
		// not read its argument, so the number goes as an int here.
		int number = 0;
		std::memcpy(&number, network, sizeof number);
		IPXManagerClass::Instance.Clear_Global_Translation(number); // 0x542FC0
	}
	return true;
}

// pending 0x6BE1C0 Game::FreeGameData() (?)
void FreeGameData()
{
	Pending::Call<void>(0x6BE1C0);
}

// pending 0x48D080 Game::CallBack()
void CallBack()
{
	Pending::Call<void>(0x48D080);
}

// No marker: a stretch of WinMain (see game.h).
void InitEncryptionKeys()
{
	// The key text at 0x7E1A80; the RAMFileClass is given its strlen.
	static char text[] = "[PublicKey]\n1=AihRvNoIbTn85FZRYNZRcT+i6KpU+maCsEqr3Q5q+LDB5tH7Tz2qQ38V\n\n";
	RAMFileClass file(text, static_cast<int>(std::strlen(text)));
	INIClass ini;
	ini.Load(file, false);
	MixFileClass::ArchiveKey = ini.GetPKey(true); // 0x81 dwords copied
	// The INIClass, then the RAMFileClass, die here.
}

} // namespace Game

// gamemd 0x4093B0 Game::AudioGetTime()
unsigned long long Game::AudioGetTime()
{
	// A 64-bit result (edx:eax) from the installed clock; nothing installed
	// answers 0.
	if (AudioGetTimeCallback != nullptr) {
		return AudioGetTimeCallback();
	}
	return 0;
}

#include "platform/cpu.h"

#include <cstring>

// gamemd 0x4E6150 Game::IdentifyProcessor(int *, bool *, char *, int) (?)
void Game::IdentifyProcessor(int * family, bool * hasMMX, char * vendor, int size)
{
	*hasMMX = CPU::DetectMMX();
	CPU::DetectCMOV();
	*family = static_cast<signed char>(CPU::Family); // movsx
	if (vendor != nullptr) {
		std::strncpy(vendor, CPU::Vendor, static_cast<std::size_t>(size));
	}
}

// gamemd 0x4E6190 Game::Processor_Kind() (?)
int Game::Processor_Kind()
{
	CPU::DetectMMX();  // 0x7C5F3D
	CPU::DetectCMOV(); // 0x7C5FFF
	int const family = static_cast<signed char>(CPU::Family); // 0x84E863, movsx
	char vendor[0x40];
	std::strncpy(vendor, CPU::Vendor, sizeof(vendor)); // 0x7C91D0; 0x84E865
	if (family == 0 || CPU::Model == 0) { // 0x84E864
		return -1;
	}
	if (Platform_Stricmp(vendor, "AuthenticAMD") == 0) { // 0x7C8D20; 0x822CD8
		return 7;
	}
	if (Platform_Stricmp(vendor, "CyrixInstead") == 0) { // 0x822CC8
		return 8;
	}
	switch (family) {
	case 4:
		return 0;
	case 5:
		return 1;
	case 6:
		break;
	default:
		return 6;
	}
	switch (static_cast<signed char>(CPU::Model)) { // movsx; the table at 0x4E6284
	case 3:
	case 5:
		return 3;
	case 6:
		return 5;
	case 7:
	case 8:
	case 10:
		return 4;
	default:
		return 2;
	}
}

// gamemd 0x4E62B0 Game::Processor_Name() (?)
char const * Game::Processor_Name()
{
	static char const * const names[9] = {"486", "Pentium", "Pentium Pro", "Pentium II", "Pentium III", "Celeron",
		"Pentium 4", "AMD", "Cyrix"}; // 0x822C54
	int const kind = Processor_Kind();
	if (kind > -1 && kind < 9) {
		return names[kind];
	}
	return "Unknown"; // 0x822CE8
}
