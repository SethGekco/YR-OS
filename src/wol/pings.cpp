// The online code's ping requests (wol/pings.h), wave 21w.

#include "wol/pings.h"

#include "game/initialvalues.h"
#include "runtime/debuglog.h"
#include "session/wol.h"
#include "text/stricmp.h"

// gamemd 0x77CE50 WOL::PingQueue initializer (?)
// gamemd 0x77CE70 WOL::PingQueue exit routine (?)
WOL::GlobalList<Wstring> WOL::PingQueue; // 0xB76AD0

// gamemd 0x7A0430 WOL::Queue_User_Pings() (?)
void WOL::Queue_User_Pings()
{
	Debug::Log("User list is %d long, adding to ping request queue\n", Users.Count); // 0x84D13C; 0xB77900
	TUser copy; // zeroed (0x1B words)
	for (int i = 0; i < Users.Count; ++i) {
		Users.Get(&copy, i); // inline: the 0x1B words copied
		if ((copy.flags & 1) != 0) {
			Debug::Log("%s is channel operator, no ping request\n", copy.name); // 0x84D110
			continue;
		}
		if (Game_stricmp(copy.name, InitialValues::g_b73e40.PeekBuffer()) == 0) { // 0x7C8D20; 0xB73E40
			Debug::Log("%s is local user, no ping request\n", copy.name); // 0x84D0EC
			continue;
		}
		Wstring const name(copy.name); // 0x7B4630
		Debug::Log("Adding %s to ping request queue\n", name.PeekBuffer()); // 0x84D0C8
		PingQueue.Insert(name, PingQueue.Count); // inline: appended (the grow doubled, at least 10)
	}
}
