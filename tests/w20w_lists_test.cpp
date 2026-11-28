// The online code's growable arrays (wave 20a, WOL pass): List<TUser>
// Grow (false while there is room; otherwise twice Count, at least 10,
// zeroed, the elements kept), Insert (at the index, at most Count; the
// rest moved up; grown when full; the deliberate 0 for a negative index)
// and Get (a copy, false outside 0 to Count - 1); List<Wstring> Insert,
// Get and Clear (destroyed, Count 0, the block kept); List<int> Get; and
// First_Flagged_User (each user copied into FlaggedUser and tested there:
// the first with bit 0, else null with the last user left there). Expected
// values by hand from the disassembly.
// VERIFIES 0x7AD9D0
// VERIFIES 0x7ACA00
// VERIFIES 0x7ACB90
// VERIFIES 0x7AE5D0
// VERIFIES 0x7ACE30
// VERIFIES 0x7ACD30
// VERIFIES 0x7AEE90
// VERIFIES 0x7931A0
#include "runtime/wstring.h"
#include "runtime/fixes.h"
#include "session/wol.h"
#include "wol/lists.h"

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

WOL::TUser User(char const * name, unsigned flags = 0)
{
	WOL::TUser user;
	std::strcpy(user.name, name);
	user.flags = flags;
	user.Locale = 4;
	user.team = 2;
	return user;
}

std::vector<std::string> Names(WOL::List<WOL::TUser> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].name);
	}
	return names;
}

void TestUsers()
{
	WOL::List<WOL::TUser> list;
	Check("grow: an empty list grows to 10", list.Grow() && list.Capacity == 10 && list.Count == 0 && list.Items != nullptr);
	bool zeroed = true;
	for (int i = 0; i < 10; ++i) {
		zeroed = zeroed && list.Items[i].flags == 0 && list.Items[i].name[0] == 0 && list.Items[i].team == 0;
	}
	Check("grow: zeroed", zeroed);
	Check("grow: room left, nothing", !list.Grow() && list.Capacity == 10);

	list.Insert(User("b"), 0);
	list.Insert(User("d"), 1);
	list.Insert(User("a"), 0);
	list.Insert(User("c"), 2);
	list.Insert(User("e"), 99); // at most Count
	Check("insert: in place", Names(list) == std::vector<std::string>{"a", "b", "c", "d", "e"});
	// A negative index writes before the block in the executable; only the
	// FIX WOLListInsertNegative build takes it as 0.
	list.Insert(User("z"), Fixes::Enabled ? -1 : 0);
	Check("insert: at the front", Names(list) == std::vector<std::string>{"z", "a", "b", "c", "d", "e"});
	for (char c = 'f'; c <= 'i'; ++c) {
		char const name[2] = {c, 0};
		list.Insert(User(name), list.Count);
	}
	Check("insert: full at 10", list.Count == 10 && list.Capacity == 10);
	list.Insert(User("j", 1), 10);
	Check("insert: grown to 20", list.Count == 11 && list.Capacity == 20 && Names(list).back() == "j"
		&& Names(list).front() == "z" && list.Items[10].flags == 1 && list.Items[5].Locale == 4);

	WOL::TUser out = User("none");
	Check("get: a copy", list.Get(&out, 2) && std::strcmp(out.name, "b") == 0 && out.team == 2);
	Check("get: outside", !list.Get(&out, -1) && !list.Get(&out, 11) && std::strcmp(out.name, "b") == 0);

	// Full grow: Count 11 below 20 means no growth; at 20, 40.
	while (list.Count < 20) {
		list.Insert(User("x"), list.Count);
	}
	Check("grow: full, twice Count", list.Grow() && list.Capacity == 40 && list.Count == 20
		&& Names(list)[0] == "z" && Names(list)[10] == "j");
	::operator delete(static_cast<void *>(list.Items));
}

void TestNames()
{
	WOL::List<Wstring> list;
	list.Insert(Wstring("bob"), 0);
	list.Insert(Wstring("alice"), 0);
	list.Insert(Wstring("carol"), 5);
	Wstring out("x");
	Check("names: get", list.Get(&out, 1) && std::strcmp(out.PeekBuffer(), "bob") == 0);
	Check("names: order", std::strcmp(list.Items[0].PeekBuffer(), "alice") == 0
		&& std::strcmp(list.Items[2].PeekBuffer(), "carol") == 0 && list.Count == 3 && list.Capacity == 10);
	Check("names: outside", !list.Get(&out, 3) && std::strcmp(out.PeekBuffer(), "bob") == 0);
	list.Clear();
	Check("names: cleared, the block kept", list.Count == 0 && list.Capacity == 10 && list.Items != nullptr);
	list.Insert(Wstring("dave"), 0);
	Check("names: again", list.Count == 1 && std::strcmp(list.Items[0].PeekBuffer(), "dave") == 0);
	list.Clear();
	::operator delete(static_cast<void *>(list.Items));

	WOL::List<int> numbers;
	numbers.Insert(0x29, 0);
	numbers.Insert(7, 1);
	int value = -1;
	Check("numbers: get", numbers.Get(&value, 1) && value == 7);
	value = -1;
	Check("numbers: outside", !numbers.Get(&value, 2) && !numbers.Get(&value, -1) && value == -1);
	::operator delete(static_cast<void *>(numbers.Items));
}

void TestFlagged()
{
	WOL::FlaggedUser = User("before");
	Check("flagged: none listed", WOL::First_Flagged_User() == nullptr && std::strcmp(WOL::FlaggedUser.name, "before") == 0);
	WOL::Users.Insert(User("ann", 2), 0);
	WOL::Users.Insert(User("ben", 3), 1);
	WOL::Users.Insert(User("cat", 1), 2);
	WOL::TUser * const found = WOL::First_Flagged_User();
	Check("flagged: the first with bit 0, in FlaggedUser", found == &WOL::FlaggedUser
		&& std::strcmp(found->name, "ben") == 0 && found->flags == 3);
	WOL::Users.Items[1].flags = 0;
	WOL::Users.Items[2].flags = 4;
	Check("flagged: none, the last left", WOL::First_Flagged_User() == nullptr
		&& std::strcmp(WOL::FlaggedUser.name, "cat") == 0);
	::operator delete(static_cast<void *>(WOL::Users.Items));
	WOL::Users = WOL::List<WOL::TUser>{};
}

} // namespace

int main()
{
	TestUsers();
	TestNames();
	TestFlagged();
	if (failures == 0) {
		std::printf("w20w_lists_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
