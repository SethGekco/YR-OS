// The sorted insert into the user list (wave 22w, WOL pass):
// WOL::Add_User_Sorted. Expected values by hand from the disassembly: an
// empty list takes the user at 0; otherwise the operators (flags bit 0)
// come first and a user goes into his own group, before the first entry
// whose name compares (_strcmpi, entry against user) at least 0 when
// ascending, at most 0 when descending, else at the group's end; the
// whole entry is copied (the ip and squad kept).
// VERIFIES 0x781FB0
#include "session/wol.h"
#include "wol/channelusers.h"
#include "wol/lists.h"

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

WOL::TUser Make(char const * name, unsigned flags = 0, unsigned ip = 0)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof(user.name) - 1);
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

} // namespace

int main()
{
	// Empty: at 0, the whole entry copied.
	WOL::Users.Clear();
	WOL::TUser const bob = Make("Bob", 0x8000, 0x0A000001);
	WOL::Add_User_Sorted(&bob, true);
	Check("empty: one entry", Names() == "Bob" && WOL::Users.Items[0].ipaddr == 0x0A000001
		&& WOL::Users.Items[0].flags == 0x8000);

	// Ascending: operators Ann and Zed, users carl and dave.
	Fill({Make("Ann", 1), Make("Zed", 1), Make("carl"), Make("dave")});
	WOL::TUser const bob2 = Make("Bob");
	WOL::Add_User_Sorted(&bob2, true);
	Check("ascending user: before carl", Names() == "Ann Zed Bob carl dave");
	WOL::TUser const eve = Make("eve");
	WOL::Add_User_Sorted(&eve, true);
	Check("ascending user: at the end", Names() == "Ann Zed Bob carl dave eve");
	WOL::TUser const mia = Make("Mia", 1);
	WOL::Add_User_Sorted(&mia, true);
	Check("ascending operator: between Ann and Zed", Names() == "Ann Mia Zed Bob carl dave eve");
	WOL::TUser const zoe = Make("Zoe", 1);
	WOL::Add_User_Sorted(&zoe, true);
	Check("ascending operator: after the operators, before the users",
		Names() == "Ann Mia Zed Zoe Bob carl dave eve");

	// The same name without case: before it, both ways.
	Fill({Make("carl")});
	WOL::TUser const loud = Make("CARL", 0, 7);
	WOL::Add_User_Sorted(&loud, true);
	Check("equal ascending: before", Names() == "CARL carl" && WOL::Users.Items[0].ipaddr == 7);
	Fill({Make("carl")});
	WOL::Add_User_Sorted(&loud, false);
	Check("equal descending: before", Names() == "CARL carl");

	// Descending: operators Zed and Ann, users dave and carl.
	Fill({Make("Zed", 1), Make("Ann", 1), Make("dave"), Make("carl")});
	WOL::TUser const dan = Make("Dan");
	WOL::Add_User_Sorted(&dan, false);
	Check("descending user: between dave and carl", Names() == "Zed Ann dave Dan carl");
	WOL::TUser const abe = Make("abe");
	WOL::Add_User_Sorted(&abe, false);
	Check("descending user: at the end", Names() == "Zed Ann dave Dan carl abe");
	WOL::TUser const zip = Make("zip");
	WOL::Add_User_Sorted(&zip, false);
	Check("descending user: first of the users", Names() == "Zed Ann zip dave Dan carl abe");
	WOL::TUser const kim = Make("Kim", 1);
	WOL::Add_User_Sorted(&kim, false);
	Check("descending operator: between Zed and Ann", Names() == "Zed Kim Ann zip dave Dan carl abe");

	// Only operators: a user at the end; no operators: an operator first.
	Fill({Make("Ann", 1), Make("Zed", 1)});
	WOL::TUser const amy = Make("amy");
	WOL::Add_User_Sorted(&amy, true);
	Check("only operators: the user last", Names() == "Ann Zed amy");
	Fill({Make("amy"), Make("bob")});
	WOL::TUser const zed = Make("Zed", 1);
	WOL::Add_User_Sorted(&zed, true);
	Check("no operators: the operator first", Names() == "Zed amy bob");

	// Past the capacity: the list grows, the order kept.
	WOL::Users.Clear();
	char name[4] = "u00";
	for (int i = 11; i >= 0; --i) {
		name[1] = static_cast<char>('0' + i / 10);
		name[2] = static_cast<char>('0' + i % 10);
		WOL::TUser const user = Make(name);
		WOL::Add_User_Sorted(&user, true);
	}
	Check("grown: twelve in order", WOL::Users.Count == 12 && WOL::Users.Capacity >= 12
		&& std::strcmp(WOL::Users.Items[0].name, "u00") == 0 && std::strcmp(WOL::Users.Items[11].name, "u11") == 0);

	WOL::Users.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22w_usersort: all passed\n");
	return 0;
}
