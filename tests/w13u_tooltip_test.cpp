// OwnerDraw::GetTooltipStringLabel (wave 13b, upper range). Expected
// values by hand from the disassembly of 0x6040B0 (the compare chains and
// the strings at the addresses they return, read out of the executable):
// the dialog's id from the HWND dictionary at 0xAC1B00 (0 without an
// entry), the control's from GetDlgCtrlID (0 and -1 null), then per dialog
// a label, the dialog's default or null. The dictionary here has four
// buckets (the hash the window's address over 16, masked to two bits),
// two windows sharing a bucket so that the walk follows Next.
// VERIFIES 0x6040B0
#include "platform/dialogcontrol.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <map>

namespace {

int failures = 0;

void Check(char const * what, char const * got, char const * expected)
{
	bool const ok = (got == nullptr || expected == nullptr) ? got == expected : std::strcmp(got, expected) == 0;
	if (!ok) {
		std::printf("FAIL %s: got %s, expected %s\n", what, got != nullptr ? got : "(null)",
		            expected != nullptr ? expected : "(null)");
		++failures;
	}
}

using Dict = Dictionary<void *, OwnerDrawDialogElement>;

unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key) >> 4);
}

// Windows are addresses in this array: window i is &Windows[i * 16], so
// windows 0 and 4 share bucket 0.
alignas(16) char Windows[16 * 16];

void * Window(int index)
{
	return &Windows[index * 16];
}

std::map<void *, int> ControlIds;

int ControlId(void * window)
{
	auto const found = ControlIds.find(window);
	return found != ControlIds.end() ? found->second : 0;
}

Dict::Node Nodes[8];
Dict::Node * Buckets[4];
int NodesUsed = 0;

// Adds window `window` to the dictionary (first in its bucket).
OwnerDrawDialogElement & Add(void * window)
{
	Dict::Node & node = Nodes[NodesUsed++];
	node.Key = window;
	unsigned const bucket = Hash(window) & 3u;
	node.Next = Buckets[bucket];
	Buckets[bucket] = &node;
	++OwnerDraw::Dialogs.Count;
	return node.Value;
}

char const * Label(void * dialog, int controlId, void * control)
{
	ControlIds[control] = controlId;
	return OwnerDraw::GetTooltipStringLabel(dialog, control);
}

} // namespace

int main()
{
	Dict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = Buckets;
	dialogs.TableSize = 4;
	dialogs.TableBits = 2;
	dialogs.HashFunction = &Hash;
	Platform::DialogControlIdHandler = &ControlId;

	void * const mainMenu = Window(0);   // bucket 0
	void * const exitDialog = Window(4); // bucket 0 too, found through Next
	void * const lobby = Window(1);
	void * const wolLobby = Window(2);
	void * const match = Window(3);
	void * const faction = Window(5);
	void * const unknownDialog = Window(6); // not in the dictionary
	void * const control = Window(8);
	void * const leaveButton = Window(9);
	void * const observeButton = Window(10);

	// Empty dictionary (Count 0): no dialog id, and dialog 0 has no labels.
	Check("empty dictionary", Label(mainMenu, 0x683, control), nullptr);

	Add(mainMenu).DialogID = 0xE2;
	Add(exitDialog).DialogID = 0xB6;
	Add(lobby).DialogID = 0xBB;
	Add(wolLobby).DialogID = 0x113;
	Add(match).DialogID = 0x117;
	Add(faction).DialogID = 0x125;

	// The main menu (0xE2): plain labels, an out-of-line one (0x55F jumps
	// to 0x605C3A) and null for a control it has none for.
	Check("E2/683", Label(mainMenu, 0x683, control), "STT:MainButtonSinglePlayer");
	Check("E2/684", Label(mainMenu, 0x684, control), "STT:MainButtonWWOnline");
	Check("E2/3EE", Label(mainMenu, 0x3EE, control), "STT:MainButtonExitGamemd");
	Check("E2/55F", Label(mainMenu, 0x55F, control), "STT:MainButtonYuriWebSite");
	Check("E2/other", Label(mainMenu, 0x123, control), nullptr);

	// No control id: null before any table (also for a known pair's id).
	Check("id 0", Label(mainMenu, 0, control), nullptr);
	Check("id -1", Label(mainMenu, -1, control), nullptr);

	// A dialog not in the dictionary is dialog 0: no labels.
	Check("unknown dialog", Label(unknownDialog, 0x683, control), nullptr);

	// 0x125 has a default for every other control.
	Check("125/686", Label(faction, 0x686, control), "WOL:WDTFactionBack");
	Check("125/other", Label(faction, 0x999, control), "WDT:FactionSelectToolTip");

	// The exit confirmation (0xB6, the second node of bucket 0): a plain
	// label, then the two buttons on their own TooltipVariant.
	Check("B6/686", Label(exitDialog, 0x686, control), "STT:ConfirmExitButtonResume");
	Check("B6/6C9 not in dictionary", Label(exitDialog, 0x6C9, leaveButton), "STT:Empty");
	Check("B6/712 not in dictionary", Label(exitDialog, 0x712, observeButton), "STT:Empty");
	OwnerDrawDialogElement & leave = Add(leaveButton);
	OwnerDrawDialogElement & observe = Add(observeButton);
	leave.SetTooltipVariant(3);
	Check("B6/6C9 variant 3", Label(exitDialog, 0x6C9, leaveButton), "STT:ConfirmExitButtonLeaveEx");
	leave.SetTooltipVariant(2);
	Check("B6/6C9 variant 2", Label(exitDialog, 0x6C9, leaveButton), "STT:ConfirmExitButtonLeave");
	leave.SetTooltipVariant(4);
	Check("B6/6C9 variant 4", Label(exitDialog, 0x6C9, leaveButton), "STT:Empty");
	observe.SetTooltipVariant(4);
	Check("B6/712 variant 4", Label(exitDialog, 0x712, observeButton), "STT:ConfirmExitButtonObserve");
	observe.SetTooltipVariant(5);
	Check("B6/712 variant 5", Label(exitDialog, 0x712, observeButton), "STT:ConfirmExitButtonRestart");
	observe.SetTooltipVariant(3);
	Check("B6/712 variant 3", Label(exitDialog, 0x712, observeButton), "STT:Empty");
	// The variant is the control's, not the dialog's.
	leave.SetTooltipVariant(3);
	observe.SetTooltipVariant(7);
	Check("B6/6C9 variant of another control", Label(exitDialog, 0x6C9, observeButton), "STT:Empty");
	// The variant sits at +0xC0, inside Unknown_094.
	Check("variant bytes", leave.Unknown_094[0xC0 - 0x94] == 3 ? "ok" : "bad", "ok");

	// The lobby buttons on Game::ObserverMode.
	Game::ObserverMode = 0;
	Check("BB/6CD join", Label(lobby, 0x6CD, control), "STT:LobbyButtonJoin");
	Check("113/62D join", Label(wolLobby, 0x62D, control), "STT:LobbyButtonJoin");
	Game::ObserverMode = 1;
	Check("BB/6CD observe", Label(lobby, 0x6CD, control), "STT:LobbyButtonObserve");
	Check("113/62D observe", Label(wolLobby, 0x62D, control), "STT:LobbyButtonObserve");
	Game::ObserverMode = 0;
	Check("BB/53E", Label(lobby, 0x53E, control), "STT:LobbyListUsers");

	// The match dialog's back button: an internet game (4) whose
	// unknown_0C is 3.
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.unknown_0C = 3;
	Check("117/5C0 back", Label(match, 0x5C0, control), "WOL:WDTMatchBack");
	SessionClass::Instance.unknown_0C = 2;
	Check("117/5C0 unknown_0C 2", Label(match, 0x5C0, control), "STT:WOLMatchCancel");
	SessionClass::Instance.GameMode = 3;
	SessionClass::Instance.unknown_0C = 3;
	Check("117/5C0 GameMode 3", Label(match, 0x5C0, control), "STT:WOLMatchCancel");
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.unknown_0C = 0;
	Check("117/53F", Label(match, 0x53F, control), "STT:WOLMatchOutput");
	Check("117/other", Label(match, 0x999, control), nullptr);

	// Count 0 hides every entry again.
	unsigned const count = dialogs.Count;
	dialogs.Count = 0;
	Check("Count 0", Label(mainMenu, 0x683, control), nullptr);
	dialogs.Count = count;

	// Keep the dictionary from outliving its nodes in the destructor order.
	dialogs.Table = nullptr;
	dialogs.TableSize = 0;
	dialogs.Count = 0;
	Platform::DialogControlIdHandler = nullptr;

	if (failures == 0) {
		std::printf("w13u_tooltip_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
