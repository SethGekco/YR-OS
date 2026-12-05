// The ladder queries about the player's buddies (wol/ladders.h), wave 21w.

#include "wol/ladders.h"

#include "runtime/fixes.h"
#include "session/wol.h"

char WOL::LadderHost[0x80] = {}; // 0xB761A8
int WOL::LadderPort = 0;         // 0xB77A90
unsigned WOL::ProductSKU = 0x2900; // 0x84A234
// gamemd 0x77C9A0 WOL::LadderQueries initializer (?)
// gamemd 0x77C9C0 WOL::LadderQueries exit routine (?)
WOL::GlobalList<Wstring> WOL::LadderQueries; // 0xB779B0

// gamemd 0x79D110 WOL::Send_Ladder_Queries() (?)
void WOL::Send_Ladder_Queries()
{
	int count = LadderQueries.Count; // 0xB779B0
	if (count > 10) {
		count = 10;
	} else if (count == 0) {
		return;
	}
	Wstring names; // 0x7B4620
	for (int i = 0; i < count; ++i) {
		Wstring name;
		if (LadderQueries.Count > 0) {
			name = LadderQueries.Items[0]; // 0xB779B8; 0x7B4940
			LadderQueries.Remove(0);       // inline: as 0x7ACD60 (the shrink below a third)
		}
		if (names.Length() > 0) { // 0x7B54B0
			names += ":";         // 0x7B4C20; 0x8318B8
		}
		names += name; // 0x7B4CD0
	}
	if constexpr (Fixes::Enabled) {
		// FIX WOLLadderQueriesNullNetUtil: the executable asks for the
		// ladders through NetUtil (0xAC1170) unchecked (a fault with none);
		// this asks nothing.
		if (NetUtil == nullptr) {
			return;
		}
	}
	unsigned long const sku = ProductSKU & 0xFFFF00; // 0x84A234
	NetUtil->RequestLadderList(LadderHost, LadderPort, names.PeekBuffer(), sku, -1, 0, 0); // slot +0x14; 0xB761A8, 0xB77A90
	NetUtil->RequestHighscore(LadderHost, LadderPort, names.PeekBuffer(), sku); // slot +0x38
}

// gamemd 0x79D2F0 WOL::Queue_Buddy_Ladders() (?)
void WOL::Queue_Buddy_Ladders()
{
	LadderQueries.Clear(); // inline: each name destroyed, the count 0
	for (int i = 0; i < Buddies.Count; ++i) { // 0xB73AA8
		Wstring name; // 0x7B4620
		if (i >= 0 && i < Buddies.Count) {
			name = Buddies.Items[i]; // 0xB73AB0; 0x7B4940
		}
		LadderQueries.Insert(name, LadderQueries.Count); // inline: appended (the grow as 0x7AF000)
	}
	Send_Ladder_Queries(); // 0x79D110
}
