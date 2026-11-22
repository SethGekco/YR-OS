// The user list's sorted inserts by ladder rung and by clan (wave 22u,
// WOL pass): WOL::Add_User_By_Rung (the user sorts 2 and 3) and
// WOL::Add_User_By_Clan (4 and 5). Expected values by hand from the
// disassembly: an empty list takes the user at 0; the operators (flags bit
// 0) keep their group; a user goes before the first entry of his group
// with no rung (below 1) or a rung at or past his (ascending: at or above,
// descending: at or below; a user with no record passes every ranked
// entry, one with rung 0 stops at the first entry ascending), then past
// the entries of his rung whose names are before his (ascending in both
// orders); by clan the same with the clan abbreviations compared without
// case and an empty one last. The rung is ActiveLadders' record of the
// lowered name; no table means no rungs.
// VERIFIES 0x782320
// VERIFIES 0x782BB0
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "wol/channelusers.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"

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

// The names in order, joined by spaces.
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

std::string Rung_Insert(std::initializer_list<WOL::TUser> users, WOL::TUser const & user, bool ascending)
{
	Fill(users);
	WOL::Add_User_By_Rung(&user, ascending);
	return Names();
}

std::string Clan_Insert(std::initializer_list<WOL::TUser> users, WOL::TUser const & user, bool ascending)
{
	Fill(users);
	WOL::Add_User_By_Clan(&user, ascending);
	return Names();
}

void TestRung()
{
	// The keys are lower case: the lookups lower each name.
	Set_Rung("al", 3);
	Set_Rung("bo", 1);
	Set_Rung("cy", 5);
	Set_Rung("cyd", 5);
	Set_Rung("dan", 3);
	Set_Rung("dee", 0);
	Set_Rung("op2", 2);
	WOL::ActiveLadders = &Ladders;

	WOL::Users.Clear();
	WOL::TUser const first = Make("dan", "XY", 0, 0x0A000001);
	WOL::Add_User_By_Rung(&first, true);
	Check("rung: empty list takes the user", Names() == "dan" && WOL::Users.Items[0].ipaddr == 0x0A000001
		&& std::strcmp(WOL::Users.Items[0].squadabbrev, "XY") == 0);

	// Ascending: Zed (an operator, no record), bo 1, Al 3, cy 5, eve and
	// fay with none.
	auto const up = {Make("Zed", "", 1), Make("bo"), Make("Al"), Make("cy"), Make("eve"), Make("fay")};
	Check("rung up: dan 3 after Al 3 (names), before cy 5",
		Rung_Insert(up, Make("dan"), true) == "Zed bo Al dan cy eve fay");
	Check("rung up: no record passes the ranked, then by name",
		Rung_Insert(up, Make("gus"), true) == "Zed bo Al cy eve fay gus");
	Check("rung up: no record, a name before the unranked",
		Rung_Insert(up, Make("Ann"), true) == "Zed bo Al cy Ann eve fay");
	Check("rung up: rung 0 goes before the first entry", Rung_Insert(up, Make("dee"), true) == "Zed dee bo Al cy eve fay");
	Check("rung up: an operator with a rung before an unranked operator",
		Rung_Insert(up, Make("Op2", "", 1), true) == "Op2 Zed bo Al cy eve fay");
	Check("rung up: an unranked operator by name among the unranked",
		Rung_Insert({Make("Op2", "", 1), Make("Zed", "", 1), Make("bo")}, Make("Ops", "", 1), true)
			== "Op2 Ops Zed bo");

	// Descending: cy 5, Al 3, bo 1, then eve with none.
	auto const down = {Make("Zed", "", 1), Make("cy"), Make("Al"), Make("bo"), Make("eve")};
	Check("rung down: dan 3 after Al 3 (names ascending), before bo 1",
		Rung_Insert(down, Make("dan"), false) == "Zed cy Al dan bo eve");
	Check("rung down: no record passes the ranked, then by name",
		Rung_Insert(down, Make("gus"), false) == "Zed cy Al bo eve gus");
	Check("rung down: rung 0 passes the ranked, before the unranked",
		Rung_Insert(down, Make("dee"), false) == "Zed cy Al bo dee eve");
	Check("rung down: the same rung by name, Cyd 5 after cy 5",
		Rung_Insert(down, Make("Cyd"), false) == "Zed cy Cyd Al bo eve");

	// No table: no rungs, so names ascending in both orders.
	WOL::ActiveLadders = nullptr;
	Check("rung: no table, ascending by name", Rung_Insert({Make("Zed", "", 1), Make("bo"), Make("cy")}, Make("Al"), true)
		== "Zed Al bo cy");
	Check("rung: no table, descending still by name ascending",
		Rung_Insert({Make("Zed", "", 1), Make("bo"), Make("cy")}, Make("dan"), false) == "Zed bo cy dan");

	// An empty table: the same.
	Dictionary<Wstring, WOL::TLadder> empty(0x10, &NetShare::HashName);
	WOL::ActiveLadders = &empty;
	Check("rung: empty table, by name", Rung_Insert({Make("bo"), Make("cy")}, Make("Al"), true) == "Al bo cy");
	WOL::ActiveLadders = nullptr;

	WOL::TLadder ladder;
	for (char const * name : {"al", "bo", "cy", "cyd", "dan", "dee", "op2"}) {
		Ladders.Remove(Wstring(name), &ladder);
	}
}

void TestClan()
{
	WOL::Users.Clear();
	WOL::TUser const first = Make("Kim", "AAA", 0, 7);
	WOL::Add_User_By_Clan(&first, false);
	Check("clan: empty list takes the user", Names() == "Kim" && WOL::Users.Items[0].ipaddr == 7);

	auto const up = {Make("Op1", "QQ", 1), Make("Kim", "AAA"), Make("Ann", "BBB"), Make("Bob", "BBB"), Make("Cal", "ccc"),
		Make("Dan"), Make("Eve")};
	Check("clan up: same clan without case, by name", Clan_Insert(up, Make("Ben", "bbb"), true)
		== "Op1 Kim Ann Ben Bob Cal Dan Eve");
	Check("clan up: no clan passes every clan, then by name", Clan_Insert(up, Make("Zoe"), true)
		== "Op1 Kim Ann Bob Cal Dan Eve Zoe");
	Check("clan up: no clan, a name before the clanless", Clan_Insert(up, Make("Abe"), true)
		== "Op1 Kim Ann Bob Cal Abe Dan Eve");
	Check("clan up: a clan between two", Clan_Insert(up, Make("Max", "BBA"), true) == "Op1 Kim Max Ann Bob Cal Dan Eve");
	Check("clan up: the last clan before the clanless", Clan_Insert(up, Make("Ray", "zzz"), true)
		== "Op1 Kim Ann Bob Cal Ray Dan Eve");
	Check("clan up: a clanless operator after the operators with a clan", Clan_Insert(up, Make("Opa", "", 1), true)
		== "Op1 Opa Kim Ann Bob Cal Dan Eve");
	Check("clan up: an operator's clan first", Clan_Insert(up, Make("Opz", "AA", 1), true)
		== "Opz Op1 Kim Ann Bob Cal Dan Eve");

	auto const down = {Make("Op1", "QQ", 1), Make("Cal", "ccc"), Make("Ann", "BBB"), Make("Bob", "BBB"), Make("Kim", "AAA"),
		Make("Dan")};
	Check("clan down: same clan, names ascending", Clan_Insert(down, Make("Ben", "bbb"), false)
		== "Op1 Cal Ann Ben Bob Kim Dan");
	Check("clan down: the highest clan first", Clan_Insert(down, Make("Ray", "zzz"), false)
		== "Op1 Ray Cal Ann Bob Kim Dan");
	Check("clan down: no clan last, by name", Clan_Insert(down, Make("Zoe"), false) == "Op1 Cal Ann Bob Kim Dan Zoe");
	Check("clan down: a clan between two", Clan_Insert(down, Make("Max", "BBZ"), false) == "Op1 Cal Max Ann Bob Kim Dan");
}

} // namespace

int main()
{
	TestRung();
	TestClan();
	WOL::Users.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22u_a_usersort: all passed\n");
	return 0;
}
