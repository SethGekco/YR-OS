// The dialog stack's look-ups and its closing (UI, wave 16b), the peer
// list's channel look-up (OwnerTalkClass) and the running checksum's step.
// Expected values by hand from the disassembly; the checksums by hand
// (rotate left by one, add).
// VERIFIES 0x775940
// VERIFIES 0x775B20
// VERIFIES 0x7757E0
// VERIFIES 0x663D60
// VERIFIES 0x64DE80
#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/framecrc.h"
#include "session/ownertalkclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

char windowA = 0;
char windowB = 0;
char windowC = 0;
char gameWindow = 0;

std::vector<std::string> calls;

std::string Name(void * window)
{
	if (window == &windowA) {
		return "A";
	}
	if (window == &windowB) {
		return "B";
	}
	if (window == &windowC) {
		return "C";
	}
	if (window == &gameWindow) {
		return "game";
	}
	return window == nullptr ? "null" : "?";
}

void Stack(std::vector<std::pair<void *, int>> const & entries)
{
	UI::DialogCount = static_cast<int>(entries.size());
	for (std::size_t i = 0; i < entries.size(); ++i) {
		UI::DialogStack[i].Window = entries[i].first;
		UI::DialogStack[i].Value = entries[i].second;
	}
}

void TestLookUps()
{
	Stack({{&windowA, 10}, {&windowB, 20}, {&windowC, 10}});
	Check("find: from the top down", UI::FindDialog(10) == &windowC);
	Check("find: the one with the value", UI::FindDialog(20) == &windowB);
	Check("find: none", UI::FindDialog(30) == nullptr);
	UI::DialogCount = 0;
	Check("find: an empty stack", UI::FindDialog(10) == nullptr);
	UI::TopDialogValue = 0x77;
	Check("the top dialog's value", UI::GetTopDialogValue() == 0x77);
	UI::TopDialogValue = 0;
}

void TestClose()
{
	Pending::Handler fade(0x608070, [](void * window) -> bool {
		calls.push_back("fade " + Name(window));
		return true;
	});
	Platform::DestroyWindowHandler = [](void * window) {
		calls.push_back("destroy " + Name(window) + " (" + std::to_string(UI::ModelessDialogs.Count) + " modeless)");
		return 1;
	};
	Platform::ForegroundWindowHandler = [](void * window) {
		calls.push_back("foreground " + Name(window));
		return 1;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		calls.push_back("invalidate " + Name(window) + (rect == nullptr ? " all" : " part") + " "
			+ std::to_string(erase));
		return 1;
	};
	Platform::UpdateWindowHandler = [](void * window) {
		calls.push_back("update " + Name(window));
		return 1;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		calls.push_back("focus " + Name(window));
		return nullptr;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		calls.push_back("send " + Name(window) + " " + std::to_string(message) + " " + std::to_string(wParam) + " "
			+ std::to_string(lParam));
		return 0;
	};
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &gameWindow;
	int const savedDialogs = Unsorted::WSDialogCount;

	// Nothing open, or a null top: false, nothing done.
	UI::DialogCount = 0;
	UI::DialogResult = 3;
	Check("close: nothing open", !UI::CloseDialog(nullptr, 5) && calls.empty() && UI::DialogResult == 3);
	Stack({{nullptr, 4}});
	Check("close: a null top", !UI::CloseDialog(nullptr, 5) && calls.empty() && UI::DialogCount == 1);

	// A window not on the stack: false, not faded.
	Stack({{&windowA, 10}, {&windowB, 20}});
	Check("close: not on the stack", !UI::CloseDialog(&windowC, 5) && calls.empty() && UI::DialogCount == 2);

	// B and the dialog above it close; A comes back on top.
	Stack({{&windowA, 10}, {&windowB, 20}, {&windowC, 30}});
	UI::ModelessDialogs.Clear();
	UI::ModelessDialogs.AddItem(&windowA);
	UI::ModelessDialogs.AddItem(&windowB);
	UI::ModelessDialogs.AddItem(&windowC);
	Unsorted::WSDialogCount = 3;
	bool const closed = UI::CloseDialog(&windowB, 7);
	Check("close: B and those above it", closed && UI::DialogCount == 1 && Unsorted::WSDialogCount == 1);
	Check("close: faded, then from the top down out of the modeless list and destroyed",
		calls == (std::vector<std::string>{"fade B", "destroy C (2 modeless)", "destroy B (1 modeless)",
			"foreground A", "invalidate A all 0", "update A", "focus A", "send A 1200 0 0"}));
	Check("close: A on top with its value, the result kept", UI::TopDialog == &windowA && UI::TopDialogValue == 10
		&& UI::DialogResult == 7);
	Check("close: the closed entries left as they were", UI::DialogStack[1].Window == &windowB
		&& UI::DialogStack[2].Value == 30);

	// The top (null) closes A: the game window takes the focus.
	calls.clear();
	Check("close: the top by default", UI::CloseDialog(nullptr, 9) && UI::DialogCount == 0
		&& Unsorted::WSDialogCount == 0);
	Check("close: none left, the game window focused", calls == (std::vector<std::string>{"fade A",
		"destroy A (0 modeless)", "focus game"}) && UI::TopDialog == nullptr && UI::TopDialogValue == 0
		&& UI::DialogResult == 9);

	calls.clear();
	UI::ModelessDialogs.Clear();
	UI::DialogResult = 0;
	Unsorted::WSDialogCount = savedDialogs;
	Game::hWnd = savedWindow;
	Platform::DestroyWindowHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	Platform::UpdateWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
}

void TestChannel()
{
	OwnerTalkClass::ConnectionListStruct first;
	first.ID = 3;
	first.Channel = 0;
	OwnerTalkClass::ConnectionListStruct negative;
	negative.ID = -2;
	negative.Channel = 5;
	OwnerTalkClass::ConnectionListStruct again;
	again.ID = 3;
	again.Channel = 9;
	OwnerTalkClass::ConnectionListStruct minus;
	minus.ID = -1;
	minus.Channel = 4;
	OwnerTalkClass & talk = OwnerTalkClass::Instance;
	talk.Connections.AddItem(&first);
	talk.Connections.AddItem(&negative);
	talk.Connections.AddItem(&again);
	talk.Connections.AddItem(&minus);
	Check("channel: the first record with the id answers, its 0 as -1", talk.GetChannel(3) == -1);
	Check("channel: the id compared sign-extended", talk.GetChannel(-2) == 5 && talk.GetChannel(254) == -1);
	Check("channel: -1 asked, -1 before any search", talk.GetChannel(-1) == -1);
	Check("channel: no such peer", talk.GetChannel(7) == -1);
	talk.Connections.Clear();
	Check("channel: an empty list", talk.GetChannel(-2) == -1);
}

void TestAddCRC()
{
	unsigned crc = 0x80000001u;
	Game::Add_CRC(&crc, 5);
	Check("crc: the top bit comes round", crc == 8u);
	crc = 0x12345678u;
	Game::Add_CRC(&crc, -1);
	Check("crc: shifted, plus a negative value", crc == 0x2468ACEFu);
}

} // namespace

int main()
{
	TestLookUps();
	TestClose();
	TestChannel();
	TestAddCRC();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
