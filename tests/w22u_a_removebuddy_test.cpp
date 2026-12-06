// WOL::Remove_Buddy (wave 22u, WOL pass): a name not among the buddies
// (they compare with case) changes nothing and asks nothing; a buddy is
// taken off Buddies, BuddyChannels and BuddyStates (the other records
// kept) and the chat object is asked to delete a zeroed user record with
// the first nine characters of the name; no chat object asks nothing.
// Expected values by hand from the disassembly.
// VERIFIES 0x79CBA0
#include "runtime/wstring.h"
#include "runtime/fixes.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "w19n_fakechat.h"
#include "wol/dictionaries.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Chat : W19nFakeChat
{
	std::vector<WOL::TUser> Deletes;
	long OPENYR_SYSTEM_CALL RequestBuddyDelete(WOL::TUser * user) override
	{
		Deletes.push_back(*user);
		return 0;
	}
};

std::string Buddies()
{
	std::string text;
	for (int i = 0; i < WOL::Buddies.Count; ++i) {
		text += (i != 0 ? " " : "") + std::string(WOL::Buddies.Items[i].PeekBuffer());
	}
	return text;
}

bool Zeroed(WOL::TUser const & user)
{
	char const nothing[41] = {};
	return user.flags == 0 && user.group == 0 && user.reserved == 0 && user.reserved2 == 0 && user.reserved3 == 0
		&& user.squadID == 0 && user.ipaddr == 0 && user.squad_icon == 0 && user.next == nullptr
		&& std::memcmp(user.squadname, nothing, sizeof(user.squadname)) == 0
		&& std::memcmp(user.squadabbrev, nothing, sizeof(user.squadabbrev)) == 0 && user.Locale == 0 && user.team == 0
		&& user.name[9] == 0;
}

bool Has_State(char const * name)
{
	int * state = nullptr;
	return WOL::BuddyStates.FindValue(Wstring(name), &state);
}

bool Has_Channel(char const * name)
{
	WOL::TChannel * channel = nullptr;
	return WOL::BuddyChannels.FindValue(Wstring(name), &channel);
}

} // namespace

int main()
{
	Chat chat;
	WOL::Chat = &chat;
	for (char const * name : {"Ann", "Bob", "Cy", "Abcdefghijkl"}) {
		WOL::Buddies.Insert(Wstring(name), WOL::Buddies.Count);
	}
	WOL::BuddyStates.Insert(Wstring("Ann"), 2);
	WOL::BuddyStates.Insert(Wstring("Bob"), 3);
	WOL::TChannel channel;
	std::strcpy(channel.name, "Lob_41_3");
	WOL::BuddyChannels.Insert(Wstring("Bob"), channel);
	WOL::BuddyChannels.Insert(Wstring("Cy"), channel);

	WOL::Remove_Buddy(Wstring("bob"));
	Check("another case: nothing", Buddies() == "Ann Bob Cy Abcdefghijkl" && chat.Deletes.empty() && Has_State("Bob")
		&& Has_Channel("Bob"));
	WOL::Remove_Buddy(Wstring("Dee"));
	Check("not a buddy: nothing", Buddies() == "Ann Bob Cy Abcdefghijkl" && chat.Deletes.empty());

	WOL::Remove_Buddy(Wstring("Bob"));
	Check("removed from the list", Buddies() == "Ann Cy Abcdefghijkl");
	Check("its records removed, the others kept", !Has_State("Bob") && !Has_Channel("Bob") && Has_State("Ann")
		&& Has_Channel("Cy") && WOL::BuddyStates.Count == 1 && WOL::BuddyChannels.Count == 1);
	Check("the chat object asked", chat.Deletes.size() == 1 && std::strcmp(chat.Deletes[0].name, "Bob") == 0
		&& Zeroed(chat.Deletes[0]));

	WOL::Remove_Buddy(Wstring("Abcdefghijkl"));
	Check("a long name: nine characters asked", chat.Deletes.size() == 2
		&& std::strcmp(chat.Deletes[1].name, "Abcdefghi") == 0 && Buddies() == "Ann Cy");
	Check("no records: the tables kept", WOL::BuddyStates.Count == 1 && WOL::BuddyChannels.Count == 1);

	if constexpr (Fixes::Enabled) { // FIX WOLRemoveBuddyNullChat
		WOL::Chat = nullptr;
		WOL::Remove_Buddy(Wstring("Ann"));
		Check("no chat object: removed, nothing asked",
			Buddies() == "Cy" && !Has_State("Ann") && chat.Deletes.size() == 2);
	}

	WOL::Buddies.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22u_a_removebuddy: all passed\n");
	return 0;
}
