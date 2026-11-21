// The chat's speaker filter (wol/chatfilter.h), wave 20b (upper range).

#include "wol/chatfilter.h"

#include "game/initialvalues.h"
#include "text/stricmp.h"
#include "ui/ui.h"
#include "wol/lists.h"

#include <cstring>

bool WOL::DisplayBuddies = false; // 0xB76AF0
bool WOL::DisplayClan = false;    // 0xB73AD0
int WOL::DisplayLatin = 0;        // 0xB779C0 (1 once the options are read)
int WOL::DisplayAsian = 0;        // 0xB779DC (1 once the options are read)

namespace {

// The buddy list's names compared with `name` case kept (the strcmp in
// line, on a Wstring copy of each entry: 0x7B4940, 0x7B5400).
bool Is_Buddy(char const * name)
{
	int const count = WOL::Buddies.Count; // 0xB73AA8, read once
	for (int i = 0; i < count; ++i) {
		if (i < WOL::Buddies.Count && std::strcmp(WOL::Buddies.Items[i].PeekBuffer(), name) == 0) { // 0xB73AB0
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x77D4C0 WOL::Shows_Talk_From(TUser const *) (?)
bool WOL::Shows_Talk_From(TUser const * user)
{
	if (!DisplayBuddies && !DisplayClan) {
		return true;
	}
	if (UI::FindDialog(0x113) == nullptr) { // 0x775940
		return true;
	}
	TUser const * own = nullptr;
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900, read each turn
		if (Game_stricmp(InitialValues::g_b73e40.PeekBuffer(), Users.Items[i].name) == 0) { // 0x7B5440; 0x7C8D20; +0x24
			own = &Users.Items[i]; // 0xB77908, 0x6C bytes each
			break;
		}
	}
	if (own == nullptr) {
		return true;
	}
	if (!DisplayBuddies) {
		return user != nullptr && Game_stricmp(own->squadname, user->squadname) == 0; // +0x2E
	}
	if (DisplayClan) {
		if (user == nullptr) {
			return false;
		}
		if (Game_stricmp(own->squadname, user->squadname) == 0) {
			return true;
		}
	}
	return user != nullptr && Is_Buddy(user->name);
}
