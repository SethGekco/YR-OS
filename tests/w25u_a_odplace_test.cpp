// The control tests UpdateControlPositionProc holds in line, converted
// apart (wave 25b, in ui/odextras), and its last case 0x60B740: the
// owner-drawn type-0 buttons of groups A and B 0x6096A0 0x609AA0, the band
// 1 and band 2 buttons 0x609BC0 0x609CF0 (the in-game frame down or up),
// control 0x695 of a listed dialog 0x609B30, control 0x71D of dialog 0xE2
// 0x60A100, and the control kept where it is 0x60B740. Dialog 0x94 lists
// 0x40E in group A and 0x686 in group B (ui/ownerdrawlayout.cpp's tables
// of 0x608CD0 and 0x609730). Dialogs is a dictionary of the test's, as
// tests/w13u_tooltip_test.cpp stages it. Expected values by hand from the
// disassembly.
// VERIFIES 0x6096A0
// VERIFIES 0x609AA0
// VERIFIES 0x609B30
// VERIFIES 0x609BC0
// VERIFIES 0x609CF0
// VERIFIES 0x60A100
// VERIFIES 0x60B740
#include "platform/dialogcontrol.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "runtime/structures.h"
#include "session/sessionclass.h"
#include "ui/odextras.h"
#include "ui/ownerdraw.h"
#include "w26d01_unstage.h"

#include <cstdint>
#include <cstdio>
#include <map>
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

using Dict = Dictionary<void *, OwnerDrawDialogElement>;

unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key) >> 4);
}

alignas(16) char Windows[16 * 16];

void * Window(int index)
{
	return &Windows[index * 16];
}

Dict::Node Nodes[8];
Dict::Node * Buckets[4];
int NodesUsed = 0;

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

std::map<void *, int> Ids;
std::map<void *, std::intptr_t> Styles;
int StylesAsked = 0;

int ControlId(void * window)
{
	auto const found = Ids.find(window);
	return found != Ids.end() ? found->second : 0;
}

std::intptr_t WindowLong(void * window, int index)
{
	if (index != -16) {
		return 0;
	}
	++StylesAsked;
	auto const found = Styles.find(window);
	return found != Styles.end() ? found->second : 0;
}

void * ParentOf = nullptr;
std::map<void *, LTRBStruct> Rects;

void * Parent(void *)
{
	return ParentOf;
}

int WindowRect(void * window, LTRBStruct * rect)
{
	auto const found = Rects.find(window);
	if (found == Rects.end()) {
		return 0;
	}
	*rect = found->second;
	return 1;
}

struct Move
{
	void * Window;
	int X, Y, Width, Height, Repaint;
};

std::vector<Move> Moves;

int MoveWindow(void * window, int x, int y, int width, int height, int repaint)
{
	Moves.push_back(Move{window, x, y, width, height, repaint});
	return 1;
}

} // namespace

int main()
{
	Dict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = Buckets;
	Unstage_Dialogs_At_Exit(); // the staged nodes are not freed at exit
	dialogs.TableSize = 4;
	dialogs.TableBits = 2;
	dialogs.HashFunction = &Hash;
	Platform::DialogControlIdHandler = &ControlId;
	Platform::WindowLongHandler = &WindowLong;

	void * const dialog = Window(0);  // DialogID 0x94
	void * const dialogE2 = Window(1);
	void * const loose = Window(2);   // a dialog not in Dialogs
	void * const buttonA = Window(4); // 0x40E: group A of 0x94
	void * const buttonB = Window(5); // 0x686: group B of 0x94
	void * const plain = Window(6);   // 0x40E, not owner-drawn
	void * const typed = Window(7);   // 0x686, owner-drawn, control type 1
	void * const stray = Window(8);   // 0x40E, owner-drawn, not in Dialogs
	void * const other = Window(9);   // 0x777, owner-drawn, type 0: neither group
	Add(dialog).DialogID = 0x94;
	Add(dialogE2).DialogID = 0xE2;
	// A new element is of control type 0xB (its constructor): the buttons
	// get type 0.
	Add(buttonA).ControlType = 0;
	Add(buttonB).ControlType = 0;
	Add(plain).ControlType = 0;
	Add(typed).ControlType = 1;
	Add(other).ControlType = 0;
	Ids[buttonA] = 0x40E;
	Ids[buttonB] = 0x686;
	Ids[plain] = 0x40E;
	Ids[typed] = 0x686;
	Ids[stray] = 0x40E;
	Ids[other] = 0x777;
	Styles[buttonA] = 0x5000000B; // BS_OWNERDRAW with other style bits
	Styles[buttonB] = 0xB;
	Styles[plain] = 0x50000001;
	Styles[typed] = 0xB;
	Styles[stray] = 0xB;
	Styles[other] = 0xB;

	// Groups A and B, owner-drawn and of type 0.
	Check("band A: the group A button", OwnerDraw::IsBandButtonA(dialog, buttonA));
	Check("band A: not group B's", !OwnerDraw::IsBandButtonA(dialog, buttonB));
	Check("band B: the group B button", OwnerDraw::IsBandButtonB(dialog, buttonB)
		&& !OwnerDraw::IsBandButtonB(dialog, buttonA));
	Check("band A: not owner-drawn, false", !OwnerDraw::IsBandButtonA(dialog, plain));
	Check("band B: control type 1, false", !OwnerDraw::IsBandButtonB(dialog, typed));
	Check("band A: not in Dialogs, false", !OwnerDraw::IsBandButtonA(dialog, stray));
	Add(stray); // listed now, of the constructor's type 0xB
	Check("band A: control type 0xB, false", !OwnerDraw::IsBandButtonA(dialog, stray));
	Check("band A, B: neither group", !OwnerDraw::IsBandButtonA(dialog, other) && !OwnerDraw::IsBandButtonB(dialog, other));
	Check("band A: another dialog lists none", !OwnerDraw::IsBandButtonA(loose, buttonA)
		&& !OwnerDraw::IsBandButtonB(loose, buttonB));
	StylesAsked = 0;
	OwnerDraw::IsBandButtonA(dialog, plain);
	Check("band A: the style asked once", StylesAsked == 1);

	// Bands 1 and 2: the in-game frame down or up.
	SessionClass::Instance.InGameFrameActive = false;
	Check("band 1: A and B buttons", OwnerDraw::IsBandOneButton(dialog, buttonA) && OwnerDraw::IsBandOneButton(dialog, buttonB));
	Check("band 1: the others not", !OwnerDraw::IsBandOneButton(dialog, plain) && !OwnerDraw::IsBandOneButton(dialog, typed)
		&& !OwnerDraw::IsBandOneButton(dialog, other));
	Check("band 2: none while the frame is down", !OwnerDraw::IsBandTwoButton(dialog, buttonA)
		&& !OwnerDraw::IsBandTwoButton(dialog, buttonB));
	SessionClass::Instance.InGameFrameActive = true;
	Check("band 2: A and B buttons", OwnerDraw::IsBandTwoButton(dialog, buttonA) && OwnerDraw::IsBandTwoButton(dialog, buttonB));
	Check("band 2: the others not", !OwnerDraw::IsBandTwoButton(dialog, typed) && !OwnerDraw::IsBandTwoButton(dialog, other));
	Check("band 1: none while the frame is up", !OwnerDraw::IsBandOneButton(dialog, buttonA)
		&& !OwnerDraw::IsBandOneButton(dialog, buttonB));
	SessionClass::Instance.InGameFrameActive = false;

	// Control 0x695 of a listed dialog (0x94 and 0xE2 are listed).
	Ids[other] = 0x695;
	Check("listed 695: on 0x94", OwnerDraw::IsListedDialogControl695(dialog, other));
	Check("listed 695: on 0xE2", OwnerDraw::IsListedDialogControl695(dialogE2, other));
	Check("listed 695: a dialog not in Dialogs (id 0) is not listed", !OwnerDraw::IsListedDialogControl695(loose, other));
	Check("listed 695: another control", !OwnerDraw::IsListedDialogControl695(dialog, buttonA));

	// Control 0x71D of dialog 0xE2.
	Ids[other] = 0x71D;
	Check("E2 71D: true", OwnerDraw::IsDialogE2Control71D(dialogE2, other));
	Check("E2 71D: on 0x94, false", !OwnerDraw::IsDialogE2Control71D(dialog, other));
	Check("E2 71D: another control, false", !OwnerDraw::IsDialogE2Control71D(dialogE2, buttonA));

	// The control kept where it is, measured from its parent.
	Platform::ParentHandler = &Parent;
	Platform::WindowRectHandler = &WindowRect;
	Platform::MoveWindowHandler = &MoveWindow;
	ParentOf = dialog;
	Rects[dialog] = LTRBStruct{100, 50, 900, 650};
	Rects[buttonA] = LTRBStruct{130, 470, 250, 500};
	OwnerDraw::Keep_Control_Place(buttonA);
	Check("keep place: one move, no repaint", Moves.size() == 1 && Moves[0].Window == buttonA && Moves[0].Repaint == 0);
	Check("keep place: from the parent's corner", Moves.size() == 1 && Moves[0].X == 30 && Moves[0].Y == 420
		&& Moves[0].Width == 120 && Moves[0].Height == 30);

	Platform::ParentHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	Platform::MoveWindowHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::DialogControlIdHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_odplace: all checks passed\n");
	return 0;
}
