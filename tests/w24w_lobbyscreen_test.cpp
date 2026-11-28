// VERIFIES 0x77C5E0
// VERIFIES 0x77C640
// VERIFIES 0x77C6A0
// VERIFIES 0x77C700
// VERIFIES 0x77C760
// VERIFIES 0x77C7C0
// VERIFIES 0x77C820
// VERIFIES 0x77C880
// VERIFIES 0x797C20
// VERIFIES 0x7982A0
//
// The chat lobby screen's tables (wave 24w, fork L1), expected values by
// hand from the disassembly: the eight battle lists' start-up initializers
// (empty at the start of main); Fill_Battle_Lists (each list emptied of
// what it held, the names inserted at the front so the last comes first;
// once only while BattlesFilled is set, again after it is cleared);
// Free_Name_List (the names destroyed, the block freed; none for a count
// of 0).
#include "runtime/wstring.h"
#include "wol/lists.h"
#include "wol/lobbyscreen.h"

#include <cstdio>
#include <new>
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

std::vector<std::string> Names(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].PeekBuffer() != nullptr ? list.Items[i].PeekBuffer() : "(null)");
	}
	return names;
}

using V = std::vector<std::string>;

bool Filled()
{
	return Names(WOL::BattlesB73BD8) == V{"01-W028.V01", "01-W026.V01", "01-W024.V01"}
		&& Names(WOL::BattlesB76B00) == V{"01-W022.V01", "01-W020.V01", "01-W018.V01"}
		&& Names(WOL::BattlesB736F8) == V{"00-W026.V00", "00-W024.V00", "00-W022.V00"}
		&& Names(WOL::BattlesB76510) == V{"00-W020.V00", "00-W018.V00", "00-W017.V00"}
		&& Names(WOL::BattlesB73AE8) == V{"01-W032.V01"} && Names(WOL::BattlesB73708) == V{"01-W030.V01"}
		&& Names(WOL::BattlesB77820) == V{"00-W031.V00"} && Names(WOL::BattlesB76188) == V{"00-W029.V00"};
}

} // namespace

int main()
{
	WOL::List<Wstring> * const lists[] = {&WOL::BattlesB73BD8, &WOL::BattlesB736F8, &WOL::BattlesB76B00,
		&WOL::BattlesB76510, &WOL::BattlesB73AE8, &WOL::BattlesB77820, &WOL::BattlesB73708, &WOL::BattlesB76188};
	bool empty = true;
	for (auto const * list : lists) {
		empty = empty && list->Count == 0 && list->Capacity == 0 && list->Items == nullptr;
	}
	Check("initializers: empty at the start", empty && !WOL::BattlesFilled);

	WOL::BattlesB76188.Insert(Wstring("old"), 0);
	WOL::Fill_Battle_Lists();
	Check("fill: the names, last first", Filled() && WOL::BattlesFilled);

	WOL::BattlesB73AE8.Insert(Wstring("extra"), 0);
	WOL::Fill_Battle_Lists();
	Check("fill: once only", WOL::BattlesB73AE8.Count == 2);
	WOL::BattlesFilled = false;
	WOL::Fill_Battle_Lists();
	Check("fill: again, emptied first", Filled());

	auto * const block = static_cast<Wstring *>(::operator new(3 * sizeof(Wstring)));
	new (&block[0]) Wstring("a");
	new (&block[1]) Wstring("b");
	new (&block[2]) Wstring("c");
	WOL::Free_Name_List(3, 4, block); // the names freed with the block (no leak under the sanitizer)
	WOL::Free_Name_List(0, 0, nullptr);
	Check("free: done", true);

	if (failures == 0) {
		std::printf("w24w_lobbyscreen_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
