// The WOL list sorts' comparators and their out-of-line copies (wave
// 25b): the user sorts' qsort comparators (name, rung, clan), the two
// clan text compares no one calls, the channel list's ping comparators,
// the channel table sort (0x7813E0) and the re-add by sort mode
// (0x783070). Expected values by hand from the disassembly of each.
// VERIFIES 0x781CC0
// VERIFIES 0x781CF0
// VERIFIES 0x7830C0
// VERIFIES 0x7831A0
// VERIFIES 0x783230
// VERIFIES 0x7835C0
// VERIFIES 0x7836E0
// VERIFIES 0x783520
// VERIFIES 0x783570
// VERIFIES 0x781380
// VERIFIES 0x7813B0
// VERIFIES 0x7813E0
// VERIFIES 0x783070
#include "session/wol.h"
#include "wol/channelusers.h"
#include "wol/lists.h"
#include "wol/sinkjoin.h"
#include "wol/usersort.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

WOL::TUser Make(char const * name, char const * clan = "", unsigned flags = 0)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof(user.name) - 1);
	std::strncpy(user.squadabbrev, clan, sizeof(user.squadabbrev) - 1);
	user.flags = flags;
	return user;
}

void Clear_Users()
{
	WOL::Users.Count = 0;
}

std::string Names()
{
	std::string names;
	for (int i = 0; i < WOL::Users.Count; ++i) {
		if (i != 0) {
			names += ' ';
		}
		names += WOL::Users.Items[i].name;
	}
	return names;
}

void Test_Name_Comparators()
{
	char alpha[] = "Alpha";
	char beta[] = "beta";
	WOL::UserSortKey a{0, alpha, 0};
	WOL::UserSortKey b{1, beta, 0};
	WOL::UserSortKey op{2, beta, 1};
	Check("name ascending: a before b", WOL::Name_Ascending(&a, &b) < 0);
	Check("name ascending: b after a", WOL::Name_Ascending(&b, &a) > 0);
	Check("name descending: a after b", WOL::Name_Descending(&a, &b) > 0);
	Check("name: operator first (left)", WOL::Name_Ascending(&op, &a) == -1);
	Check("name: operator first (right)", WOL::Name_Ascending(&a, &op) == 1);
	Check("name descending: operator first", WOL::Name_Descending(&op, &a) == -1);
	WOL::UserSortKey same{3, alpha, 0};
	Check("name: equal keys 0", WOL::Name_Ascending(&a, &same) == 0);
}

void Test_Rung_Comparators()
{
	Clear_Users();
	WOL::Users.Insert(Make("zed"), 0);
	WOL::Users.Insert(Make("Amy"), 1);
	WOL::UserSortRung r5{0, 5, 0};
	WOL::UserSortRung r9{1, 9, 0};
	WOL::UserSortRung none{1, -1, 0};
	WOL::UserSortRung op{0, 9, 1};
	Check("rung ascending: 5 before 9", WOL::Rung_Ascending(&r5, &r9) == -1);
	Check("rung ascending: 9 after 5", WOL::Rung_Ascending(&r9, &r5) == 1);
	Check("rung ascending: -1 after 5", WOL::Rung_Ascending(&none, &r5) == 1);
	Check("rung ascending: 5 before -1", WOL::Rung_Ascending(&r5, &none) == -1);
	Check("rung descending: 9 before 5", WOL::Rung_Descending(&r9, &r5) == -1);
	Check("rung descending: 5 after 9", WOL::Rung_Descending(&r5, &r9) == 1);
	Check("rung descending: -1 last", WOL::Rung_Descending(&none, &r5) == 1);
	Check("rung: operator first", WOL::Rung_Ascending(&op, &r5) == -1 && WOL::Rung_Descending(&r5, &op) == 1);
	// Equal rungs: the names of the users at the places, ascending.
	WOL::UserSortRung zed{0, 7, 0};
	WOL::UserSortRung amy{1, 7, 0};
	Check("rung ascending tie: Amy before zed", WOL::Rung_Ascending(&amy, &zed) < 0);
	Check("rung descending tie: still Amy first", WOL::Rung_Descending(&amy, &zed) < 0);
	// A place out of range compares an empty name.
	WOL::UserSortRung outside{5, 7, 0};
	Check("rung tie: out of range is an empty name", WOL::Rung_Descending(&outside, &amy) < 0);
	Clear_Users();
}

void Test_Clan_Comparators()
{
	Clear_Users();
	WOL::Users.Insert(Make("bob"), 0);
	WOL::Users.Insert(Make("al"), 1);
	char abc[] = "ABC";
	char xyz[] = "xyz";
	char empty[] = "";
	WOL::UserSortKey a{0, abc, 0};
	WOL::UserSortKey x{1, xyz, 0};
	WOL::UserSortKey none0{0, empty, 0};
	WOL::UserSortKey none1{1, empty, 0};
	Check("clan ascending: ABC before xyz", WOL::Clan_Ascending(&a, &x) < 0);
	Check("clan descending: ABC after xyz", WOL::Clan_Descending(&a, &x) > 0);
	Check("clan: a clan before none", WOL::Clan_Ascending(&a, &none1) == -1 && WOL::Clan_Descending(&a, &none1) == -1);
	Check("clan: none after a clan", WOL::Clan_Ascending(&none1, &a) == 1 && WOL::Clan_Descending(&none1, &a) == 1);
	// Two without a clan: the names (bob at 0, al at 1).
	Check("clan: none tie by name", WOL::Clan_Ascending(&none0, &none1) > 0 && WOL::Clan_Descending(&none1, &none0) < 0);
	// Two equal clans: the names too.
	WOL::UserSortKey a1{1, abc, 0};
	Check("clan: equal clans by name", WOL::Clan_Ascending(&a, &a1) > 0);
	WOL::UserSortKey op{1, xyz, 1};
	Check("clan: operator first", WOL::Clan_Ascending(&op, &a) == -1 && WOL::Clan_Ascending(&a, &op) == 1);
	Clear_Users();
}

void Test_Clan_Texts()
{
	Check("clan text ascending: ABC xyz", WOL::Clan_Text_Ascending("ABC", "xyz") < 0);
	Check("clan text descending: ABC xyz", WOL::Clan_Text_Descending("ABC", "xyz") > 0);
	Check("clan text: no case", WOL::Clan_Text_Ascending("abc", "ABC") == 0);
	Check("clan text: a text before an empty one", WOL::Clan_Text_Ascending("a", "") == -1 && WOL::Clan_Text_Descending("a", "") == -1);
	Check("clan text: an empty one after", WOL::Clan_Text_Ascending("", "a") == 1 && WOL::Clan_Text_Descending("", "a") == 1);
	Check("clan text: two empty ones 0", WOL::Clan_Text_Ascending("", "") == 0 && WOL::Clan_Text_Descending("", "") == 0);
}

void Test_Ping_Comparators()
{
	WOL::ChannelOrder p10{0, 10};
	WOL::ChannelOrder p20{1, 20};
	WOL::ChannelOrder none{2, -1};
	Check("ping ascending: 10 before 20", WOL::Ping_Ascending(&p10, &p20) == -1);
	Check("ping ascending: 20 after 10", WOL::Ping_Ascending(&p20, &p10) == 1);
	Check("ping ascending: -1 after 10", WOL::Ping_Ascending(&none, &p10) == 1);
	Check("ping ascending: 10 before -1", WOL::Ping_Ascending(&p10, &none) == -1);
	Check("ping ascending: equal 0", WOL::Ping_Ascending(&p10, &p10) == 0);
	Check("ping descending: 20 before 10", WOL::Ping_Descending(&p20, &p10) == -1);
	Check("ping descending: 10 after 20", WOL::Ping_Descending(&p10, &p20) == 1);
	Check("ping descending: -1 last", WOL::Ping_Descending(&none, &p10) == 1);
	Check("ping descending: equal 0", WOL::Ping_Descending(&p20, &p20) == 0);
}

void Test_Sort_Channel_Order()
{
	WOL::Channels.Count = 0;
	int const pings[4] = {30, -1, 10, 20};
	for (int i = 0; i < 4; ++i) {
		WOL::TChannel channel{};
		channel.latency = pings[i];
		WOL::Channels.Insert(channel, i);
	}
	WOL::ChannelOrder order[4] = {};
	WOL::Sort_Channel_Order(order, true);
	Check("channel order ascending", order[0].Index == 2 && order[1].Index == 3 && order[2].Index == 0
		&& order[3].Index == 1 && order[0].Latency == 10 && order[3].Latency == -1);
	WOL::Sort_Channel_Order(order, false);
	Check("channel order descending", order[0].Index == 0 && order[1].Index == 3 && order[2].Index == 2
		&& order[3].Index == 1 && order[0].Latency == 30);
	WOL::Channels.Count = 0;
	WOL::ChannelOrder untouched{7, 7};
	WOL::Sort_Channel_Order(&untouched, true);
	Check("channel order: none to sort", untouched.Index == 7 && untouched.Latency == 7);
}

void Test_Add_User_By_Sort_Mode()
{
	// Mode 1: by name descending.
	Clear_Users();
	WOL::UserSortMode = 1;
	for (char const * name : {"bob", "dan", "al"}) {
		WOL::TUser user = Make(name);
		WOL::Add_User_By_Sort_Mode(&user);
	}
	Check("sort mode 1: descending", Names() == "dan bob al");
	// Mode 0 (any other): by name ascending.
	Clear_Users();
	WOL::UserSortMode = 0;
	for (char const * name : {"bob", "dan", "al"}) {
		WOL::TUser user = Make(name);
		WOL::Add_User_By_Sort_Mode(&user);
	}
	Check("sort mode 0: ascending", Names() == "al bob dan");
	// Mode 4: by clan, those with one first.
	Clear_Users();
	WOL::UserSortMode = 4;
	WOL::TUser a = Make("a", "");
	WOL::TUser b = Make("b", "ZZ");
	WOL::TUser c = Make("c", "AA");
	WOL::Add_User_By_Sort_Mode(&a);
	WOL::Add_User_By_Sort_Mode(&b);
	WOL::Add_User_By_Sort_Mode(&c);
	Check("sort mode 4: clans ascending, none last", Names() == "c b a");
	// Mode 5: clans descending.
	Clear_Users();
	WOL::UserSortMode = 5;
	WOL::Add_User_By_Sort_Mode(&a);
	WOL::Add_User_By_Sort_Mode(&c);
	WOL::Add_User_By_Sort_Mode(&b);
	Check("sort mode 5: clans descending, none last", Names() == "b c a");
	// Modes 2 and 3 go by rung: without ladders every user is unranked,
	// so the names order them.
	Clear_Users();
	WOL::UserSortMode = 2;
	WOL::Add_User_By_Sort_Mode(&c);
	WOL::Add_User_By_Sort_Mode(&a);
	Check("sort mode 2: unranked by name", Names() == "a c");
	WOL::UserSortMode = 3;
	WOL::Add_User_By_Sort_Mode(&b);
	Check("sort mode 3: unranked by name", Names() == "a b c");
	Clear_Users();
	WOL::UserSortMode = 0;
}

} // namespace

int main()
{
	Test_Name_Comparators();
	Test_Rung_Comparators();
	Test_Clan_Comparators();
	Test_Clan_Texts();
	Test_Ping_Comparators();
	Test_Sort_Channel_Order();
	Test_Add_User_By_Sort_Mode();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
