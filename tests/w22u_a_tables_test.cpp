// The online code's table and list copies of wave 22u (explicit
// instantiations in wol/dictionaries.cpp and wol/lists.cpp): the int
// tables' KeyHash, FindValue (both copies are the one instantiation),
// Insert and Remove, the channel table's KeyHash, FindValue and Remove,
// the ladder table's Remove, the int list's Remove and Clear, the channel
// list's Insert and Shrink and the user list's Shrink. Expected values by
// hand from the disassembly: a table grows when Count / TableSize reaches
// 0.8 after an insert and halves when the load before a removal,
// (Count - 1) / TableSize, is at most 0.2 and TableSize is above its
// minimum; a list grows to twice Count (at least 10) when full and halves
// (at least 10) when three times Count is at most Capacity.
// VERIFIES 0x7AE5B0
// VERIFIES 0x7AE180
// VERIFIES 0x7AE7C0
// VERIFIES 0x7ACBE0
// VERIFIES 0x7AE1F0
// VERIFIES 0x7AECB0
// VERIFIES 0x7AE8E0
// VERIFIES 0x7AE950
// VERIFIES 0x7ADCD0
// VERIFIES 0x7AE830
// VERIFIES 0x7AEDD0
// VERIFIES 0x7ACBD0
// VERIFIES 0x7AD790
// VERIFIES 0x7AD930
// VERIFIES 0x7ADA70
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "wol/dictionaries.h"
#include "wol/lists.h"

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

std::string Key(int i)
{
	char text[16];
	std::snprintf(text, sizeof(text), "key%d", i);
	return text;
}

void TestIntTable()
{
	Dictionary<Wstring, int> table(0x10, &NetShare::HashName);
	Check("int: 16 buckets", table.TableSize == 16 && table.TableBits == 4);
	Wstring const name("Alpha");
	Check("int: the bucket", table.KeyHash(name) == (NetShare::HashName(name) & 15));

	int * found = nullptr;
	Check("int: nothing in an empty table", !table.FindValue(name, &found) && found == nullptr);
	for (int i = 0; i < 12; ++i) {
		table.Insert(Wstring(Key(i).c_str()), i * 10);
	}
	Check("int: 12 of 16 stays", table.Count == 12 && table.TableSize == 16);
	table.Insert(Wstring(Key(12).c_str()), 120);
	Check("int: 13 of 16 reaches 0.8: 32 buckets", table.Count == 13 && table.TableSize == 32 && table.TableBits == 5);
	Check("int: the bucket after growing", table.KeyHash(name) == (NetShare::HashName(name) & 31));
	bool all = true;
	for (int i = 0; i < 13; ++i) {
		found = nullptr;
		all = all && table.FindValue(Wstring(Key(i).c_str()), &found) && found != nullptr && *found == i * 10;
	}
	Check("int: every value found after growing", all);
	found = nullptr;
	Check("int: a missing key", !table.FindValue(Wstring("key99"), &found) && found == nullptr);

	// The newer node is found first.
	table.Insert(Wstring(Key(3).c_str()), 333);
	Check("int: a duplicate key, the newer first", table.FindValue(Wstring(Key(3).c_str()), &found) && *found == 333);
	int value = -1;
	Check("int: remove the newer", table.Remove(Wstring(Key(3).c_str()), &value) && value == 333 && table.Count == 13);
	Check("int: the older again", table.FindValue(Wstring(Key(3).c_str()), &found) && *found == 30);

	// Down to 8: loads before the removal 12/32 to 8/32, no shrink.
	for (int i = 0; i < 5; ++i) {
		value = -1;
		Check("int: remove", table.Remove(Wstring(Key(i).c_str()), &value) && value == i * 10);
	}
	Check("int: 8 of 32 stays", table.Count == 8 && table.TableSize == 32);
	value = -1;
	Check("int: a missing key at load 7/32", !table.Remove(Wstring("key99"), &value) && value == -1 && table.TableSize == 32);
	Check("int: remove at load 7/32 keeps the size", table.Remove(Wstring(Key(5).c_str()), &value) && value == 50
		&& table.Count == 7 && table.TableSize == 32);
	Check("int: remove at load 6/32 halves", table.Remove(Wstring(Key(6).c_str()), &value) && value == 60
		&& table.Count == 6 && table.TableSize == 16 && table.TableBits == 4);
	all = true;
	for (int i = 7; i < 13; ++i) {
		all = all && table.FindValue(Wstring(Key(i).c_str()), &found) && *found == i * 10;
	}
	Check("int: every value found after halving", all);
	// At the minimum: no more halving.
	for (int i = 7; i < 12; ++i) {
		table.Remove(Wstring(Key(i).c_str()), &value);
	}
	Check("int: the minimum kept", table.Count == 1 && table.TableSize == 16);
	Check("int: the last", table.Remove(Wstring(Key(12).c_str()), &value) && value == 120 && table.Count == 0);
	value = -1;
	Check("int: an empty table removes nothing", !table.Remove(Wstring(Key(12).c_str()), &value) && value == -1);

	// The guarded shrink: halves above the minimum unless KeepSize.
	Dictionary<Wstring, int> small(4, &NetShare::HashName);
	small.Insert(Wstring("a"), 1);
	small.Insert(Wstring("b"), 2);
	small.Insert(Wstring("c"), 3);
	small.Insert(Wstring("d"), 4);
	Check("shrink: grown", small.TableSize == 8);
	small.KeepSize = true;
	WOL::Shrink_Table(small);
	Check("shrink: KeepSize keeps", small.TableSize == 8);
	small.KeepSize = false;
	WOL::Shrink_Table(small);
	Check("shrink: halves", small.TableSize == 4 && small.FindValue(Wstring("c"), &found) && *found == 3);
	WOL::Shrink_Table(small);
	Check("shrink: not below the minimum", small.TableSize == 4);
}

WOL::TChannel Channel(char const * name, int users)
{
	WOL::TChannel channel;
	std::strncpy(channel.name, name, sizeof(channel.name) - 1);
	channel.currentUsers = users;
	return channel;
}

void TestChannelTable()
{
	Dictionary<Wstring, WOL::TChannel> table(0x80, &NetShare::HashName);
	Wstring const name("Lob_41_3");
	Check("channel: the bucket", table.KeyHash(name) == (NetShare::HashName(name) & 0x7F));
	table.Insert(Wstring("Ann"), Channel("Lob_41_3", 5));
	table.Insert(Wstring("Bob"), Channel("game one", 2));
	WOL::TChannel * found = nullptr;
	Check("channel: found", table.FindValue(Wstring("Bob"), &found) && std::strcmp(found->name, "game one") == 0
		&& found->currentUsers == 2);
	Check("channel: missing", !table.FindValue(Wstring("Cy"), &found));
	WOL::TChannel out = Channel("before", 0);
	Check("channel: remove copies the record", table.Remove(Wstring("Ann"), &out) && std::strcmp(out.name, "Lob_41_3") == 0
		&& out.currentUsers == 5 && table.Count == 1);
	Check("channel: gone", !table.FindValue(Wstring("Ann"), &found));
	out = Channel("kept", 9);
	Check("channel: remove a missing key", !table.Remove(Wstring("Ann"), &out) && std::strcmp(out.name, "kept") == 0);
}

void TestLadderTable()
{
	Dictionary<Wstring, WOL::TLadder> table(0x80, &NetShare::HashName);
	WOL::TLadder ladder;
	ladder.rung = 7;
	ladder.wins = 3;
	table.Insert(Wstring("ann"), ladder);
	ladder.rung = 9;
	table.Insert(Wstring("bob"), ladder);
	WOL::TLadder out;
	Check("ladder: remove", table.Remove(Wstring("ann"), &out) && out.rung == 7 && out.wins == 3 && table.Count == 1);
	WOL::TLadder * found = nullptr;
	Check("ladder: the other kept", table.FindValue(Wstring("bob"), &found) && found->rung == 9);
	Check("ladder: removed once", !table.Remove(Wstring("ann"), &out));
}

std::string Ints(WOL::List<int> const & list)
{
	std::string text;
	for (int i = 0; i < list.Count; ++i) {
		text += (i != 0 ? " " : "") + std::to_string(list.Items[i]);
	}
	return text;
}

void TestIntList()
{
	WOL::List<int> list;
	Check("int list: remove from an empty list", !list.Remove(0));
	for (int i = 0; i < 30; ++i) {
		list.Insert(i, i);
	}
	Check("int list: 30 in 40", list.Count == 30 && list.Capacity == 40);
	Check("int list: a negative index removes the first", list.Remove(-5) && list.Items[0] == 1 && list.Count == 29);
	Check("int list: past the end removes the last", list.Remove(100) && list.Items[list.Count - 1] == 28
		&& list.Count == 28);
	while (list.Count > 14) {
		list.Remove(1);
	}
	Check("int list: 14 in 40 (42 above 40)", list.Count == 14 && list.Capacity == 40 && Ints(list).substr(0, 5) == "1 16 ");
	list.Remove(1);
	Check("int list: 13 in 40 halves to 20", list.Count == 13 && list.Capacity == 20
		&& Ints(list) == "1 17 18 19 20 21 22 23 24 25 26 27 28");
	while (list.Count > 7) {
		list.Remove(0);
	}
	Check("int list: 7 in 20", list.Count == 7 && list.Capacity == 20);
	list.Remove(0);
	Check("int list: 6 in 20 halves to 10", list.Count == 6 && list.Capacity == 10 && Ints(list) == "23 24 25 26 27 28");
	while (list.Count > 1) {
		list.Remove(0);
	}
	Check("int list: never below 10", list.Remove(0) && list.Count == 0 && list.Capacity == 10);

	list.Insert(5, 0);
	list.Insert(6, 1);
	list.Clear();
	Check("int list: clear keeps the block", list.Count == 0 && list.Capacity == 10 && list.Items != nullptr);
}

std::string Names(WOL::List<WOL::TChannel> const & list)
{
	std::string text;
	for (int i = 0; i < list.Count; ++i) {
		text += (i != 0 ? " " : "") + std::string(list.Items[i].name);
	}
	return text;
}

void TestChannelList()
{
	WOL::List<WOL::TChannel> list;
	list.Insert(Channel("b", 1), 0);
	list.Insert(Channel("d", 2), 5); // past the end: appended
	list.Insert(Channel("a", 3), 0);
	list.Insert(Channel("c", 4), 2);
	Check("channel list: inserts", Names(list) == "a b c d" && list.Capacity == 10 && list.Items[2].currentUsers == 4);
	for (int i = 0; i < 9; ++i) {
		list.Insert(Channel("z", i), list.Count);
	}
	Check("channel list: 13 in 20", list.Count == 13 && list.Capacity == 20 && Names(list).substr(0, 7) == "a b c d");
	Check("channel list: no shrink above a third", !list.Shrink() && list.Capacity == 20);
	list.Count = 6;
	Check("channel list: shrinks at a third", list.Shrink() && list.Capacity == 10 && Names(list) == "a b c d z z");
	Check("channel list: not below 10", !list.Shrink() && list.Capacity == 10);
}

void TestUserList()
{
	WOL::List<WOL::TUser> list;
	for (int i = 0; i < 25; ++i) {
		WOL::TUser user;
		std::snprintf(user.name, sizeof(user.name), "u%d", i);
		list.Insert(user, i);
	}
	Check("user list: 25 in 40", list.Count == 25 && list.Capacity == 40);
	list.Count = 13;
	Check("user list: 13 in 40 shrinks", list.Shrink() && list.Capacity == 20 && std::strcmp(list.Items[12].name, "u12") == 0);
	list.Count = 7;
	Check("user list: 21 above 20 keeps", !list.Shrink() && list.Capacity == 20);
	list.Count = 0;
	Check("user list: empty to 10", list.Shrink() && list.Capacity == 10);
}

} // namespace

int main()
{
	TestIntTable();
	TestChannelTable();
	TestLadderTable();
	TestIntList();
	TestChannelList();
	TestUserList();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22u_a_tables: all passed\n");
	return 0;
}
