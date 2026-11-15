// The modem game's lost connection (wave 19a, network pass).

#include "session/sessionclass.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/nullmodemclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "pending/seams_net.h"
#include "platform/wcsicmp.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "session/nodenametype.h"
#include "text/stringtable.h"

#include <cstdarg>

namespace {

// The source file name the string table lookups pass (0x831E84).
char const NullDlgSource[] = "D:\\ra2mdpost\\NullDlg.CPP";

// swprintf (0x7CA564) into `out`, whose size the executable does not pass.
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// `text` put into the message list in `house`'s colour for
// RulesClass::MessageDelay minutes (900 frames a minute), the sidebar
// redrawn.
void Put_Up(HouseClass const * house, WideChar const * text)
{
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8
	MessageListClass::Instance.AddMessage(nullptr, 0, text, house->Type->ColorSchemeIndex, 0x4046, timeout,
		false); // 0xA8BC60; 0x5D3BA0; +0x34 +0xC0
	MapClass::Instance.RedrawSidebar(0); // 0x87F7E8; 0x4F42F0
}

} // namespace

// gamemd 0x5F0180 SessionClass::Destroy_Null_Connection(int, int) (?)
void SessionClass::Destroy_Null_Connection(int id, int error)
{
	SessionClass & session = Instance; // 0xA8B238
	if (session.MPlayerCount == 1) { // +0x314, 0xA8B54C
		return;
	}
	HouseClass * const house = HouseClass::ArrayItems[id]; // 0xA8022C, unchecked
	if (house == nullptr || !house->IsHumanPlayer) { // +0x1EC
		return;
	}
	WideChar text[80]; // 0xA0 bytes at esp+4
	text[0] = 0;
	if (error == -1) {
		NullModemClass::Instance.Shutdown(); // 0xA8EA70; 0x5F1960
	} else if (error == 0) {
		Format(text, 80, StringTable::LoadString("TXT_LEFT_GAME", nullptr, NullDlgSource, 0x1910),
			house->UIName); // 0x831204; +0x1602A
	} else if (error == 1) {
		Format(text, 80, StringTable::LoadString("TXT_CONNECTION_LOST", nullptr, NullDlgSource, 0x190C),
			house->UIName); // 0x83122C
	}
	if (text[0] != 0) { // wcslen 0x7CA405
		Put_Up(house, text);
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (Platform_Wcsicmp(node->Name, house->UIName) != 0) { // _wcsicmp 0x7DD0F8
			continue;
		}
		// The node deleted (0x7C8B3D), then its pointer looked for (slot 4,
		// FindItemIndex of the entry: `i`) and that entry taken out
		// (inlined).
		int const index = NodeNameType::Array.FindItemIndex(node);
		::operator delete(node);
		NodeNameType::Array.RemoveItem(index);
		break;
	}
	Seam::HouseClass_Become_Computer(house); // 0x50A5C0
	if (--session.MPlayerCount == 1) {
		Format(text, 80, u"%s", StringTable::LoadString("TXT_JUST_YOU_AND_ME", nullptr, NullDlgSource, 0x1935)); // 0x8240B4, 0x831EA0
		Put_Up(house, text);
	}
}
