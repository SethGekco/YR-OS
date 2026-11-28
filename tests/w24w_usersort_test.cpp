// The chat lobby's whole-list user sorts (wave 24w, fork G):
// WOL::Sort_Users_By_Name, Sort_Users_By_Rung and Sort_Users_By_Clan.
// Expected values by hand from the disassembly (0x781D20, 0x783270,
// 0x783800 and their comparators 0x781CC0, 0x781CF0, 0x7830C0, 0x7831A0,
// 0x7835C0, 0x7836E0):
//  - the operators (flags bit 0) first, in both orders;
//  - by name without case, ascending or descending;
//  - by rung (ActiveLadders' record of the lowered name, -1 without one),
//    the unranked last in both orders, ties by name ascending; rung 0
//    first ascending and after the ranked descending;
//  - by clan without case, those without one last in both orders, ties by
//    name ascending;
//  - every user's record kept whole and Users' block reused;
//  - an empty list stays empty.
// VERIFIES 0x781D20
// VERIFIES 0x783270
// VERIFIES 0x783800
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/usersort.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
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

WOL::TUser Make(char const * name, char const * clan = "", unsigned flags = 0, unsigned ip = 0)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof(user.name) - 1);
	std::strncpy(user.squadabbrev, clan, sizeof(user.squadabbrev) - 1);
	user.flags = flags;
	user.ipaddr = ip;
	return user;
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

void Fill(std::initializer_list<WOL::TUser> users)
{
	WOL::Users.Clear();
	int i = 0;
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, i++);
	}
}

Dictionary<Wstring, WOL::TLadder> Ladders(0x80, &NetShare::HashName);

void Set_Rung(char const * name, unsigned rung)
{
	WOL::TLadder ladder;
	ladder.rung = rung;
	Ladders.Insert(Wstring(name), ladder);
}

void TestName()
{
	auto const users = {Make("bo", "", 0, 2), Make("Zed", "", 1, 26), Make("al", "", 0, 1), Make("Cy", "", 0, 3),
		Make("ann", "", 1, 1)};
	Fill(users);
	WOL::TUser const * const block = WOL::Users.Items;
	int const capacity = WOL::Users.Capacity;
	WOL::Sort_Users_By_Name(true);
	Check("name up: operators first, then by name without case", Names() == "ann Zed al bo Cy");
	Check("name up: the block reused", WOL::Users.Items == block && WOL::Users.Capacity == capacity);
	bool whole = true;
	for (int i = 0; i < WOL::Users.Count; ++i) {
		WOL::TUser const & user = WOL::Users.Items[i];
		unsigned const expected = static_cast<unsigned>(user.name[0] | 0x20) - 'a' + 1;
		whole = whole && user.ipaddr == expected;
	}
	Check("name up: each record kept whole", whole);

	Fill(users);
	WOL::Sort_Users_By_Name(false);
	Check("name down: operators first, each group descending", Names() == "Zed ann Cy bo al");

	WOL::Users.Clear();
	WOL::Sort_Users_By_Name(true);
	Check("name: an empty list stays empty", WOL::Users.Count == 0);
}

void TestRung()
{
	Set_Rung("al", 3);
	Set_Rung("bo", 1);
	Set_Rung("cy", 5);
	Set_Rung("dan", 3);
	Set_Rung("dee", 0);
	Set_Rung("op2", 2);
	WOL::ActiveLadders = &Ladders;

	auto const users = {Make("eve"), Make("dan"), Make("Al"), Make("Zed", "", 1), Make("bo"), Make("cy"), Make("dee"),
		Make("Op2", "", 1)};
	Fill(users);
	WOL::Sort_Users_By_Rung(true);
	Check("rung up: operators by rung, unranked last; rung 0 first, ties by name",
		Names() == "Op2 Zed dee bo Al dan cy eve");
	Fill(users);
	WOL::Sort_Users_By_Rung(false);
	Check("rung down: highest first, ties by name ascending, unranked last",
		Names() == "Op2 Zed cy Al dan bo dee eve");

	WOL::ActiveLadders = nullptr;
	Fill({Make("cy"), Make("Al"), Make("bo", "", 1), Make("dan")});
	WOL::Sort_Users_By_Rung(false);
	Check("rung: no table, all unranked, by name ascending in both orders", Names() == "bo Al cy dan");

	WOL::Users.Clear();
	WOL::Sort_Users_By_Rung(true);
	Check("rung: an empty list stays empty", WOL::Users.Count == 0);

	WOL::TLadder ladder;
	for (char const * name : {"al", "bo", "cy", "dan", "dee", "op2"}) {
		Ladders.Remove(Wstring(name), &ladder);
	}
}

void TestClan()
{
	auto const users = {Make("a1", "XY"), Make("b1", ""), Make("c1", "ab"), Make("d1", "xy"), Make("e1", ""),
		Make("op", "zz", 1), Make("Aop", "", 1)};
	Fill(users);
	WOL::Sort_Users_By_Clan(true);
	Check("clan up: operators first (a clan before none), clans without case, none last",
		Names() == "op Aop c1 a1 d1 b1 e1");
	Fill(users);
	WOL::Sort_Users_By_Clan(false);
	Check("clan down: clans descending, none still last, ties by name ascending",
		Names() == "op Aop a1 d1 c1 b1 e1");
	Check("clan: the clans kept", std::strcmp(WOL::Users.Items[2].squadabbrev, "XY") == 0
		&& std::strcmp(WOL::Users.Items[3].squadabbrev, "xy") == 0);
}

} // namespace

int main()
{
	TestName();
	TestRung();
	TestClan();
	WOL::Users.Clear();
	if (failures == 0) {
		std::printf("w24w_usersort: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
