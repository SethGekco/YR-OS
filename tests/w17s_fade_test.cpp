// The fade-out of an owner-drawn dialog (wave 17a, shell pass): the
// EnumChildWindows callback that has a dialog's animating controls skip
// their drawing (0x606800, not in the ledger's function list; converted
// without a marker) and the fade that waits on the dialog's animation.
// VERIFIES 0x608070
//
// Expected values of the callback from a Python model running the
// disassembly of gamemd-spawn.exe (an x86 interpreter over objdump's
// listing with the window world of tests/w17s_dialogworld.h; the converted
// callees 0x601360, 0x602AE0, 0x608CD0 and 0x609730 run as the
// executable's code) over every pair of the wave's grid of ids and the
// ids IsLayoutButtonA and IsLayoutButtonB compare with; the tools are kept
// in re/briefs/w17s-tools/ (w17s_gen_skip.py, w17s_write_fade_test.py).
// The fade by hand from the disassembly.
#include "w24u_b_standins.h"
#include "w17s_dialogworld.h"
#include "w17s_gridids.h"
#include "w19l_callbackprobe.h"

#include "game/globals.h"
#include "game/mainloop.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"

#include <cstdio>
#include <set>
#include <string>
#include <utility>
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

// ---- The callback over the grid: the parent's DialogID against the
// control's id. A control is told (SkipDraw set to the parameter) as an
// owner-drawn button (style 0xB) of control type 0 for the pairs of
// SkipPlain and SkipButtonOnly; as a plain control (style 0), or a button
// of control type 1, for those of SkipPlain only. Parameter 0 clears the
// same controls' flag. 1 always.

// The ids IsLayoutButtonA (0x608CD0) and IsLayoutButtonB (0x609730)
// compare with that GridIDs lacks.
int const ExtraIDs[] = {
	0xD4, 0xFB, 0xFC, 0x3EE, 0x40E, 0x40F, 0x423, 0x468, 0x51E, 0x51F, 0x520, 0x521,
	0x522, 0x524, 0x52C, 0x52D, 0x539, 0x53B, 0x53D, 0x55C, 0x55F, 0x576, 0x578, 0x579,
	0x583, 0x588, 0x59F, 0x5AA, 0x5C0, 0x5C2, 0x5CD, 0x5CE, 0x617, 0x61F, 0x625, 0x62B,
	0x62D, 0x63A, 0x675, 0x683, 0x684, 0x686, 0x687, 0x688, 0x689, 0x68D, 0x68E, 0x68F,
	0x6C2, 0x6C3, 0x6C4, 0x6C5, 0x6C7, 0x6C8, 0x6C9, 0x6CB, 0x6CC, 0x6CD, 0x6CE, 0x6D1,
	0x6E2, 0x6E4, 0x702, 0x703, 0x712, 0x745, 0x771, 0x7A3, 0x7A6,
};

struct Pair
{
	int DialogID;
	int ControlID;
};

int const PlainCount = 346;
Pair const SkipPlain[] = {
	{0x6B, 0x468}, {0x6B, 0x694}, {0x6B, 0x695}, {0x73, 0x694}, {0x73, 0x695}, {0x94, 0x694},
	{0x94, 0x695}, {0x94, 0x71C}, {0xA3, 0x694}, {0xA3, 0x695}, {0xB5, 0x694}, {0xB5, 0x695},
	{0xB6, 0x695}, {0xB7, 0x694}, {0xB7, 0x695}, {0xB8, 0x694}, {0xB8, 0x695}, {0xBB, 0x694},
	{0xBB, 0x695}, {0xBB, 0x71C}, {0xBC, 0x468}, {0xBC, 0x5A8}, {0xBC, 0x694}, {0xBC, 0x695},
	{0xBC, 0x6EC}, {0xBD, 0x468}, {0xBD, 0x5A8}, {0xBD, 0x694}, {0xBD, 0x695}, {0xBD, 0x6EC},
	{0xC2, 0x468}, {0xC2, 0x5A8}, {0xC2, 0x694}, {0xC2, 0x695}, {0xC2, 0x6EC}, {0xC3, 0x695},
	{0xC9, 0x468}, {0xC9, 0x5A8}, {0xC9, 0x694}, {0xC9, 0x695}, {0xC9, 0x6EC}, {0xD5, 0x694},
	{0xD5, 0x695}, {0xD5, 0x71C}, {0xD6, 0x694}, {0xD6, 0x695}, {0xD6, 0x71C}, {0xD7, 0x694},
	{0xD7, 0x695}, {0xD7, 0x71C}, {0xD8, 0x694}, {0xD8, 0x695}, {0xD8, 0x71C}, {0xE2, 0x694},
	{0xE2, 0x695}, {0xE2, 0x71C}, {0xE6, 0x694}, {0xE6, 0x695}, {0xE6, 0x71C}, {0xE7, 0x694},
	{0xE7, 0x695}, {0xE7, 0x71C}, {0xEA, 0x695}, {0xF3, 0x694}, {0xF3, 0x695}, {0xF3, 0x71C},
	{0xF4, 0x694}, {0xF4, 0x695}, {0xF4, 0x71C}, {0xF5, 0x694}, {0xF5, 0x695}, {0xF5, 0x71C},
	{0xFE, 0x695}, {0xFE, 0x71C}, {0xFF, 0x694}, {0xFF, 0x695}, {0x100, 0x694}, {0x100, 0x695},
	{0x100, 0x71C}, {0x101, 0x694}, {0x101, 0x695}, {0x101, 0x71C}, {0x102, 0x468}, {0x102, 0x5A8},
	{0x102, 0x694}, {0x102, 0x695}, {0x102, 0x6EC}, {0x103, 0x3EA}, {0x103, 0x411}, {0x103, 0x412},
	{0x103, 0x419}, {0x103, 0x41A}, {0x103, 0x694}, {0x103, 0x695}, {0x103, 0x69F}, {0x103, 0x6A3},
	{0x103, 0x6A4}, {0x103, 0x6A5}, {0x103, 0x6A6}, {0x103, 0x6A7}, {0x103, 0x6A8}, {0x103, 0x6EF},
	{0x103, 0x6F0}, {0x103, 0x6F1}, {0x103, 0x6F2}, {0x103, 0x6F3}, {0x103, 0x6F4}, {0x103, 0x6F6},
	{0x103, 0x72B}, {0x103, 0x732}, {0x103, 0x733}, {0x103, 0x735}, {0x103, 0x736}, {0x103, 0x737},
	{0x103, 0x738}, {0x103, 0x739}, {0x103, 0x73A}, {0x103, 0x73B}, {0x103, 0x73C}, {0x103, 0x73D},
	{0x103, 0x73E}, {0x103, 0x73F}, {0x103, 0x740}, {0x105, 0x468}, {0x105, 0x694}, {0x105, 0x695},
	{0x108, 0x3EA}, {0x108, 0x411}, {0x108, 0x412}, {0x108, 0x413}, {0x108, 0x414}, {0x108, 0x415},
	{0x108, 0x416}, {0x108, 0x417}, {0x108, 0x418}, {0x108, 0x419}, {0x108, 0x41A}, {0x108, 0x41B},
	{0x108, 0x41C}, {0x108, 0x41D}, {0x108, 0x41E}, {0x108, 0x41F}, {0x108, 0x420}, {0x108, 0x5C8},
	{0x108, 0x694}, {0x108, 0x695}, {0x108, 0x69D}, {0x108, 0x69E}, {0x108, 0x69F}, {0x108, 0x6A0},
	{0x108, 0x6A3}, {0x108, 0x6A4}, {0x108, 0x6A5}, {0x108, 0x6A6}, {0x108, 0x6A7}, {0x108, 0x6A8},
	{0x108, 0x6A9}, {0x108, 0x6AA}, {0x108, 0x6AB}, {0x108, 0x6AC}, {0x108, 0x6AD}, {0x108, 0x6AE},
	{0x108, 0x6AF}, {0x108, 0x6B0}, {0x108, 0x6B1}, {0x108, 0x6B2}, {0x108, 0x6B3}, {0x108, 0x6B4},
	{0x108, 0x6B5}, {0x108, 0x6B6}, {0x108, 0x6B7}, {0x108, 0x6B8}, {0x108, 0x6B9}, {0x108, 0x6BA},
	{0x108, 0x6D2}, {0x108, 0x70A}, {0x108, 0x70B}, {0x108, 0x70C}, {0x108, 0x70D}, {0x108, 0x70E},
	{0x108, 0x70F}, {0x108, 0x710}, {0x108, 0x711}, {0x108, 0x71B}, {0x108, 0x71C}, {0x108, 0x732},
	{0x108, 0x733}, {0x108, 0x735}, {0x108, 0x78B}, {0x109, 0x694}, {0x109, 0x695}, {0x10C, 0x694},
	{0x10C, 0x695}, {0x10E, 0x694}, {0x10E, 0x695}, {0x10E, 0x71C}, {0x10F, 0x694}, {0x10F, 0x695},
	{0x10F, 0x71C}, {0x112, 0x694}, {0x112, 0x695}, {0x112, 0x71C}, {0x113, 0x468}, {0x113, 0x694},
	{0x113, 0x695}, {0x114, 0x694}, {0x114, 0x695}, {0x114, 0x71C}, {0x115, 0x695}, {0x116, 0x694},
	{0x116, 0x695}, {0x116, 0x71C}, {0x117, 0x694}, {0x117, 0x695}, {0x117, 0x71C}, {0x11B, 0x695},
	{0x11C, 0x694}, {0x11C, 0x695}, {0x11C, 0x71C}, {0x11D, 0x694}, {0x11D, 0x695}, {0x11D, 0x71C},
	{0x11F, 0x695}, {0x122, 0x695}, {0x122, 0x71C}, {0x124, 0x695}, {0x125, 0x694}, {0x125, 0x695},
	{0x125, 0x71C}, {0x129, 0x694}, {0x129, 0x695}, {0x129, 0x71C}, {0x2B4, 0x694}, {0x2B4, 0x695},
	{0x2B5, 0x694}, {0x2B5, 0x695}, {0x2BC, 0x694}, {0x2BC, 0x695}, {0x2BC, 0x71C}, {0xBBA, 0x694},
	{0xBBA, 0x695}, {0xBBB, 0x694}, {0xBBB, 0x695}, {0xBC6, 0x3EA}, {0xBC6, 0x411}, {0xBC6, 0x412},
	{0xBC6, 0x413}, {0xBC6, 0x414}, {0xBC6, 0x415}, {0xBC6, 0x416}, {0xBC6, 0x417}, {0xBC6, 0x418},
	{0xBC6, 0x419}, {0xBC6, 0x41A}, {0xBC6, 0x41B}, {0xBC6, 0x41C}, {0xBC6, 0x41D}, {0xBC6, 0x41E},
	{0xBC6, 0x41F}, {0xBC6, 0x420}, {0xBC6, 0x468}, {0xBC6, 0x5A8}, {0xBC6, 0x5C8}, {0xBC6, 0x694},
	{0xBC6, 0x695}, {0xBC6, 0x69D}, {0xBC6, 0x69E}, {0xBC6, 0x69F}, {0xBC6, 0x6A0}, {0xBC6, 0x6A3},
	{0xBC6, 0x6A4}, {0xBC6, 0x6A5}, {0xBC6, 0x6A6}, {0xBC6, 0x6A7}, {0xBC6, 0x6A8}, {0xBC6, 0x6A9},
	{0xBC6, 0x6AA}, {0xBC6, 0x6AB}, {0xBC6, 0x6AC}, {0xBC6, 0x6AD}, {0xBC6, 0x6AE}, {0xBC6, 0x6AF},
	{0xBC6, 0x6B0}, {0xBC6, 0x6B1}, {0xBC6, 0x6B2}, {0xBC6, 0x6B3}, {0xBC6, 0x6B4}, {0xBC6, 0x6B5},
	{0xBC6, 0x6B6}, {0xBC6, 0x6B7}, {0xBC6, 0x6B8}, {0xBC6, 0x6B9}, {0xBC6, 0x6BA}, {0xBC6, 0x6D2},
	{0xBC6, 0x6EC}, {0xBC6, 0x70A}, {0xBC6, 0x70B}, {0xBC6, 0x70C}, {0xBC6, 0x70D}, {0xBC6, 0x70E},
	{0xBC6, 0x70F}, {0xBC6, 0x710}, {0xBC6, 0x711}, {0xBC6, 0x71B}, {0xBC6, 0x71C}, {0xBC6, 0x732},
	{0xBC6, 0x733}, {0xBC6, 0x735}, {0xBC6, 0x78B}, {0xBC7, 0x3EA}, {0xBC7, 0x411}, {0xBC7, 0x412},
	{0xBC7, 0x419}, {0xBC7, 0x41A}, {0xBC7, 0x694}, {0xBC7, 0x695}, {0xBC7, 0x69F}, {0xBC7, 0x6A3},
	{0xBC7, 0x6A4}, {0xBC7, 0x6A5}, {0xBC7, 0x6A6}, {0xBC7, 0x6A7}, {0xBC7, 0x6A8}, {0xBC7, 0x6EF},
	{0xBC7, 0x6F0}, {0xBC7, 0x6F1}, {0xBC7, 0x6F2}, {0xBC7, 0x6F3}, {0xBC7, 0x6F4}, {0xBC7, 0x6F6},
	{0xBC7, 0x71C}, {0xBC7, 0x72B}, {0xBC7, 0x732}, {0xBC7, 0x733}, {0xBC7, 0x735}, {0xBC7, 0x736},
	{0xBC7, 0x737}, {0xBC7, 0x738}, {0xBC7, 0x739}, {0xBC7, 0x73A}, {0xBC7, 0x73B}, {0xBC7, 0x73C},
	{0xBC7, 0x73D}, {0xBC7, 0x73E}, {0xBC7, 0x73F}, {0xBC7, 0x740},
};

int const ButtonOnlyCount = 136;
Pair const SkipButtonOnly[] = {
	{0x6B, 0x583}, {0x6B, 0x5C0}, {0x6B, 0x6C5}, {0x73, 0x423}, {0x94, 0x40E}, {0x94, 0x686},
	{0xA3, 0x686}, {0xB5, 0x51E}, {0xB5, 0x51F}, {0xB5, 0x520}, {0xB5, 0x521}, {0xB5, 0x522},
	{0xB5, 0x686}, {0xB6, 0x524}, {0xB6, 0x686}, {0xB6, 0x6C9}, {0xB6, 0x712}, {0xB7, 0x40F},
	{0xB7, 0x686}, {0xB8, 0x686}, {0xBB, 0x5C0}, {0xBB, 0x6CC}, {0xBB, 0x6CD}, {0xBB, 0x6CE},
	{0xBC, 0x588}, {0xBC, 0x5AA}, {0xBC, 0x5C2}, {0xBD, 0x59F}, {0xBD, 0x5C2}, {0xC2, 0x588},
	{0xC2, 0x5AA}, {0xC2, 0x5C2}, {0xC9, 0x59F}, {0xC9, 0x5C2}, {0xD5, 0x5CD}, {0xD5, 0x5CE},
	{0xD5, 0x686}, {0xD6, 0x686}, {0xD8, 0x686}, {0xD8, 0x6CB}, {0xE2, 0x3EE}, {0xE2, 0x55C},
	{0xE2, 0x55F}, {0xE2, 0x578}, {0xE2, 0x683}, {0xE2, 0x684}, {0xE2, 0x686}, {0xE7, 0x576},
	{0xF5, 0x686}, {0xFF, 0x521}, {0xFF, 0x522}, {0xFF, 0x675}, {0x100, 0x579}, {0x100, 0x686},
	{0x100, 0x688}, {0x100, 0x689}, {0x101, 0x686}, {0x101, 0x68D}, {0x101, 0x68E}, {0x101, 0x68F},
	{0x102, 0x5AA}, {0x102, 0x5C0}, {0x102, 0x617}, {0x103, 0x423}, {0x105, 0x5C0}, {0x105, 0x6C2},
	{0x105, 0x6C3}, {0x105, 0x6C4}, {0x105, 0x6C5}, {0x108, 0x6D1}, {0x109, 0x53B}, {0x109, 0x625},
	{0x109, 0x686}, {0x10C, 0x423}, {0x10E, 0x55F}, {0x10E, 0x686}, {0x10E, 0x6E0}, {0x10E, 0x6E1},
	{0x10E, 0x6E2}, {0x10E, 0x6E4}, {0x10E, 0x771}, {0x10F, 0x539}, {0x10F, 0x686}, {0x10F, 0x6EB},
	{0x10F, 0x6EC}, {0x113, 0x53D}, {0x113, 0x5C2}, {0x113, 0x61F}, {0x113, 0x62B}, {0x113, 0x62D},
	{0x113, 0x686}, {0x113, 0x688}, {0x113, 0x689}, {0x113, 0x7A3}, {0x113, 0x7A6}, {0x114, 0x686},
	{0x114, 0x687}, {0x114, 0x688}, {0x114, 0x6EB}, {0x114, 0x6EC}, {0x114, 0x7A3}, {0x116, 0x5C2},
	{0x116, 0x62B}, {0x116, 0x62D}, {0x116, 0x686}, {0x116, 0x702}, {0x116, 0x703}, {0x117, 0x5C0},
	{0x11C, 0x55F}, {0x11C, 0x686}, {0x11C, 0x6E0}, {0x11C, 0x6E1}, {0x11C, 0x6E2}, {0x11C, 0x6E4},
	{0x11C, 0x771}, {0x11D, 0x539}, {0x11D, 0x686}, {0x11D, 0x6EB}, {0x11D, 0x6EC}, {0x125, 0x686},
	{0x129, 0x686}, {0x129, 0x745}, {0x2B4, 0x686}, {0x2B4, 0x6C7}, {0x2B5, 0x686}, {0x2B5, 0x6C8},
	{0x2BC, 0x63A}, {0xBBA, 0x521}, {0xBBA, 0x522}, {0xBBA, 0x686}, {0xBBB, 0x52C}, {0xBBB, 0x52D},
	{0xBBB, 0x686}, {0xBC6, 0x5C0}, {0xBC6, 0x6D1}, {0xBC7, 0x6D1},
};

std::vector<int> Ids()
{
	std::vector<int> ids(std::begin(W17s::GridIDs), std::end(W17s::GridIDs));
	ids.insert(ids.end(), std::begin(ExtraIDs), std::end(ExtraIDs));
	return ids;
}

template<int N>
std::set<std::pair<int, int>> PairSet(Pair const (&pairs)[N])
{
	std::set<std::pair<int, int>> out;
	for (Pair const & pair : pairs) {
		out.insert({pair.DialogID, pair.ControlID});
	}
	return out;
}

// Every pair of the grid with the control as `style` and `type`, its flag
// at `start` and the parameter `param`; false at the first pair whose
// flag is not `start` flipped exactly where `told` lists it.
bool Grid(std::intptr_t style, int type, std::intptr_t param, bool start, std::set<std::pair<int, int>> const & told)
{
	W17s::Reset();
	W17s::Windows[1].Parent = W17s::Handle(0);
	W17s::Windows[1].Style = style;
	OwnerDrawDialogElement & dialog = W17s::Enter(0);
	OwnerDrawDialogElement & control = W17s::Enter(1);
	control.ControlType = type;
	bool ok = true;
	for (int dialogID : Ids()) {
		dialog.DialogID = dialogID;
		for (int id : Ids()) {
			W17s::Windows[1].ID = id;
			control.SetSkipDraw(start);
			int const answer = OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), param);
			bool const expected = told.count({dialogID, id}) != 0 ? param != 0 : start;
			if (answer != 1 || control.SkipDraw() != expected) {
				std::printf("pair 0x%X 0x%X: %d %d\n", dialogID, id, answer, control.SkipDraw() ? 1 : 0);
				ok = false;
			}
		}
	}
	return ok;
}

void TestSkipGrid()
{
	std::set<std::pair<int, int>> const plain = PairSet(SkipPlain);
	std::set<std::pair<int, int>> buttons = plain;
	for (Pair const & pair : SkipButtonOnly) {
		buttons.insert({pair.DialogID, pair.ControlID});
	}
	Check("skip grid: the lists as written", static_cast<int>(plain.size()) == PlainCount
		&& static_cast<int>(buttons.size()) == PlainCount + ButtonOnlyCount);
	Check("skip grid: an owner-drawn button of type 0", Grid(0xB, 0, 1, false, buttons));
	Check("skip grid: an owner-drawn button of type 1", Grid(0xB, 1, 1, false, plain));
	Check("skip grid: a plain control", Grid(0, 0, 1, false, plain));
	Check("skip grid: parameter 0 clears", Grid(0xB, 0, 0, true, buttons));
	Check("skip grid: any nonzero parameter sets", Grid(0, 0, 0x100, false, plain));
	W17s::Uninstall();
}

void TestSkipEdges()
{
	// A control not in Dialogs: nothing, 1; its parent asked once.
	W17s::Reset();
	W17s::Windows[1] = W17s::Window{W17s::Handle(0), {}, {}, 0x694, 0xB};
	W17s::Enter(0).DialogID = 0x94;
	Check("skip: a control not in Dialogs", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1
		&& W17s::ParentAsked.size() == 1 && W17s::ParentAsked[0] == W17s::Handle(1));
	// A parent not in Dialogs is DialogID 0, which no list holds: its
	// owner-drawn 0x694 is not told; with the parent as 0x94 it is.
	W17s::Reset();
	W17s::Windows[1] = W17s::Window{W17s::Handle(0), {}, {}, 0x694, 0xB};
	OwnerDrawDialogElement & orphan = W17s::Enter(1);
	Check("skip: a parent not in Dialogs is DialogID 0",
		OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1 && !orphan.SkipDraw());
	W17s::Enter(0).DialogID = 0x94;
	Check("skip: the parent in Dialogs", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1
		&& orphan.SkipDraw());
	// The in-game frame is not asked about (0x695 of 0x94 in game).
	W17s::Reset();
	W17s::Windows[1] = W17s::Window{W17s::Handle(0), {}, {}, 0x695, 0};
	W17s::Enter(0).DialogID = 0x94;
	OwnerDrawDialogElement & inGame = W17s::Enter(1);
	SessionClass::Instance.InGameFrameActive = true;
	Check("skip: in game too", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1 && inGame.SkipDraw());
	SessionClass::Instance.InGameFrameActive = false;
	W17s::Uninstall();
}

// ---- The fade.

std::vector<std::string> calls;
bool visibleAnswer = true;
int enabledAnswer = 1;
unsigned tickStart = 1000;
int tickStep = 10;
std::vector<unsigned> tickList;
int tickCalls = 0;
int callbacks = 0;
int clearAt = 0;       // the callback that clears HasFadeAnimation (0 never)
int removeAt = 0;      // the callback that takes the dialog out of Dialogs (0 never)
bool removeOnTell = false; // the enumeration with 1 takes the dialog out of Dialogs
bool skipSeen = false; // the controls' SkipDraw at the first callback: 1 told, 2 not
bool otherSeen = true;

std::string Name(void * window)
{
	for (int i = 0; i < W17s::WindowCount; ++i) {
		if (window == W17s::Handle(i)) {
			return std::to_string(i);
		}
	}
	return "?";
}

OwnerDrawDialogElement * Element(int index)
{
	return OwnerDraw::Dialogs.Find(W17s::Handle(index));
}

// The dialog out of Dialogs (the first node of the bucket's chain).
void RemoveDialog()
{
	W17s::Bucket[0] = W17s::Nodes[0].Next;
	--OwnerDraw::Dialogs.Count;
}

// Dialog 0 (DialogID 0x94) with `band` and HasOpenAnimation `open`; its
// children: 1, the typewriter 0x694 (told), and 2, a plain 0x123 (not).
void Setup(int band = 1, bool open = true)
{
	W17s::Reset();
	OwnerDrawDialogElement & dialog = W17s::Enter(0);
	dialog.DialogID = 0x94;
	dialog.SetLayoutBand(band);
	dialog.SetHasOpenAnimation(open);
	W17s::Windows[1] = W17s::Window{W17s::Handle(0), {}, {}, 0x694, 0};
	W17s::Windows[2] = W17s::Window{W17s::Handle(0), {}, {}, 0x123, 0};
	W17s::Enter(1);
	W17s::Enter(2);
	calls.clear();
	visibleAnswer = true;
	enabledAnswer = 1;
	tickStart = 1000;
	tickStep = 10;
	tickList.clear();
	tickCalls = 0;
	callbacks = 0;
	clearAt = 0;
	removeAt = 0;
	removeOnTell = false;
	skipSeen = false;
	otherSeen = true;
	MessagePumpCount = 0;
	Platform::WindowVisibleHandler = [](void * window) {
		calls.push_back("visible " + Name(window));
		return visibleAnswer ? 1 : 0;
	};
	Platform::WindowEnabledHandler = [](void * window) {
		calls.push_back("enabled? " + Name(window));
		return enabledAnswer;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		calls.push_back("enable " + Name(window) + " " + std::to_string(enable));
		return 0;
	};
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		calls.push_back("children " + Name(parent) + " " + std::to_string(param));
		for (int child : {1, 2}) {
			if (proc(W17s::Handle(child), param) != 1) {
				calls.push_back("stopped");
			}
		}
		if (removeOnTell && param == 1) {
			RemoveDialog();
		}
		return 1;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		calls.push_back("invalidate " + Name(window) + (rect == nullptr ? " all " : " part ") + std::to_string(erase));
		return 1;
	};
	Platform::TickCountHandler = []() -> unsigned {
		calls.push_back("tick");
		int const call = tickCalls++;
		if (!tickList.empty()) {
			return tickList[static_cast<std::size_t>(call) < tickList.size() ? call : tickList.size() - 1];
		}
		return tickStart + static_cast<unsigned>(tickStep) * static_cast<unsigned>(call);
	};
}

void Teardown()
{
	Platform::WindowVisibleHandler = nullptr;
	Platform::WindowEnabledHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::EnumChildWindowsHandler = nullptr;
	Platform::TickCountHandler = nullptr;
	W17s::Uninstall();
}

void CallBack()
{
	calls.push_back("callback");
	++callbacks;
	if (callbacks == 1) {
		skipSeen = Element(1)->SkipDraw();
		otherSeen = Element(2)->SkipDraw();
	}
	if (callbacks == clearAt && Element(0) != nullptr) {
		Element(0)->SetHasFadeAnimation(false);
	}
	if (callbacks == removeAt) {
		RemoveDialog();
	}
}

// The log of a fade that ran: the start, `rounds` of `round`, the end.
std::vector<std::string> Ran(int rounds, std::vector<std::string> const & round, int enable = 1)
{
	std::vector<std::string> out{"visible 0", "enabled? 0", "enable 0 0", "children 0 1", "invalidate 0 all 0",
		"tick"};
	for (int i = 0; i < rounds; ++i) {
		out.insert(out.end(), round.begin(), round.end());
	}
	out.push_back("children 0 0");
	out.push_back("enable 0 " + std::to_string(enable));
	return out;
}

void TestFadeNot()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	CallBackProbe::Probe callback{[]() { CallBack(); }};

	Setup();
	session.InGameFrameActive = true;
	Check("fade: in game, nothing", !OwnerDraw::FadeDialog(W17s::Handle(0)) && calls.empty());
	session.InGameFrameActive = false;

	Setup();
	Check("fade: a window not in Dialogs, nothing", !OwnerDraw::FadeDialog(W17s::Handle(3)) && calls.empty());

	Setup(2, true);
	Check("fade: band 2, only asked whether visible", !OwnerDraw::FadeDialog(W17s::Handle(0))
		&& calls == std::vector<std::string>{"visible 0"});
	Setup(1, false);
	Check("fade: not opened animated, only asked whether visible", !OwnerDraw::FadeDialog(W17s::Handle(0))
		&& calls == std::vector<std::string>{"visible 0"});
	Setup(0, true);
	Check("fade: band 0, only asked whether visible", !OwnerDraw::FadeDialog(W17s::Handle(0))
		&& calls == std::vector<std::string>{"visible 0"});
	Setup();
	visibleAnswer = false;
	Check("fade: hidden, only asked whether visible", !OwnerDraw::FadeDialog(W17s::Handle(0))
		&& calls == std::vector<std::string>{"visible 0"} && !Element(0)->HasFadeAnimation());

	// Gone from Dialogs once the controls were told: false at once, the
	// dialog left disabled and its typewriter control skipping its drawing.
	Setup();
	removeOnTell = true;
	Check("fade: gone after the telling, false",
		!OwnerDraw::FadeDialog(W17s::Handle(0)) && callbacks == 0
		&& calls == (std::vector<std::string>{"visible 0", "enabled? 0", "enable 0 0", "children 0 1"})
		&& Element(1)->SkipDraw() && !Element(2)->SkipDraw());
	Teardown();
}

void TestFadeRuns()
{
	SessionClass & session = SessionClass::Instance;
	void * const savedWindow = Game::hWnd;
	static char gameWindow;
	Game::hWnd = &gameWindow; // so each pump counts (MessagePumpCount)
	bool const savedActive = Game::IsActive;
	CallBackProbe::Probe callback{[]() { CallBack(); }};
	std::vector<std::string> const called{"callback", "tick"};

	// A campaign: the callback runs until the painting code clears the flag
	// (here the third), the tick read after each.
	session.GameMode = 0;
	Setup();
	clearAt = 3;
	bool ran = OwnerDraw::FadeDialog(W17s::Handle(0));
	Check("fade: the campaign's run", ran && calls == Ran(3, called) && MessagePumpCount == 3);
	Check("fade: the typewriter control skipped its drawing meanwhile, the other not", skipSeen && !otherSeen);
	Check("fade: the controls draw again", !Element(1)->SkipDraw() && !Element(2)->SkipDraw());
	Check("fade: the flag as the painting code left it", !Element(0)->HasFadeAnimation());

	// Disabled before: disabled after.
	Setup();
	clearAt = 1;
	enabledAnswer = 0;
	Check("fade: disabled before, disabled after", OwnerDraw::FadeDialog(W17s::Handle(0))
		&& calls == Ran(1, called, 0));
	// Any nonzero answer is enabled.
	Setup();
	clearAt = 1;
	enabledAnswer = 7;
	Check("fade: enabled as 1", OwnerDraw::FadeDialog(W17s::Handle(0)) && calls == Ran(1, called, 1));

	// Nothing clears the flag: more than 5000 ms end the wait (1000 a tick:
	// the sixth), the flag left set.
	session.GameMode = 5;
	Setup();
	tickStep = 1000;
	ran = OwnerDraw::FadeDialog(W17s::Handle(0));
	Check("fade: a skirmish waits out the time", ran && calls == Ran(6, called) && callbacks == 6);
	Check("fade: the flag still set", Element(0)->HasFadeAnimation());
	// 5000 exactly is not more: 2500 a tick ends with the third.
	Setup();
	tickStep = 2500;
	Check("fade: 5000 ms is not more", OwnerDraw::FadeDialog(W17s::Handle(0)) && callbacks == 3);
	// The clock wraps: the difference counts.
	Setup();
	tickStart = 0xFFFFFC18; // -1000
	tickStep = 1000;
	Check("fade: across the clock's wrap", OwnerDraw::FadeDialog(W17s::Handle(0)) && callbacks == 6);
	// Signed: a clock that went back is not late.
	Setup();
	tickList = {50000, 40000, 60000};
	Check("fade: a clock that went back waits on", OwnerDraw::FadeDialog(W17s::Handle(0)) && callbacks == 2);

	// Gone from Dialogs during the wait: the wait runs to the time limit.
	session.GameMode = 0;
	Setup();
	tickStep = 1000;
	removeAt = 1;
	Check("fade: gone during the wait, waited out", OwnerDraw::FadeDialog(W17s::Handle(0)) && callbacks == 6
		&& calls == Ran(6, called));

	// Another game mode in the lobby, or a skirmish-like 5: the callback.
	session.GameMode = 1;
	session.InLobby = true;
	Setup();
	clearAt = 2;
	Check("fade: in the lobby, the callback", OwnerDraw::FadeDialog(W17s::Handle(0)) && calls == Ran(2, called));
	session.InLobby = false;
	// The session suspended (+0x287C, declared in wave 17a): the callback.
	session.Suspended = 1;
	Setup();
	clearAt = 2;
	Check("fade: suspended, the callback", OwnerDraw::FadeDialog(W17s::Handle(0)) && calls == Ran(2, called));
	session.Suspended = 0;

	// Another game mode with the main loop running already: neither; the
	// time ends the wait. (Game::IsActive off would end it at once had the
	// main loop been called.)
	Game::IsActive = false;
	Game::InMainLoop = true;
	Setup();
	tickStep = 1000;
	Check("fade: the main loop running, only pumps", OwnerDraw::FadeDialog(W17s::Handle(0)) && callbacks == 0
		&& calls == Ran(6, {"tick"}) && MessagePumpCount == 6);
	// Not running: the main loop is called; its true (the game not active)
	// ends the wait before the clock is read.
	Game::InMainLoop = false;
	Setup();
	Check("fade: the main loop's true ends the wait", OwnerDraw::FadeDialog(W17s::Handle(0)) && callbacks == 0
		&& calls == Ran(0, {}) && MessagePumpCount == 1 && !Game::InMainLoop);

	// UI::EndDialog fades the dialog before it destroys it.
	session.GameMode = 0;
	Setup();
	clearAt = 1;
	Platform::DestroyWindowHandler = [](void * window) {
		calls.push_back("destroy " + Name(window));
		return 1;
	};
	UI::DialogCount = 0;
	UI::EndDialog(W17s::Handle(0));
	std::vector<std::string> ended = Ran(1, called);
	ended.push_back("destroy 0");
	Check("fade: UI::EndDialog fades, then destroys", calls == ended);
	Platform::DestroyWindowHandler = nullptr;

	Game::IsActive = savedActive;
	Game::hWnd = savedWindow;
	MessagePumpCount = 0;
	Teardown();
}

} // namespace

int main()
{
	static RulesClass rules; // GUIMoveOutSound read; no voices: nothing heard
	RulesClass::Instance = &rules;
	// A modem game's idle work reads the scenario's byte +0x3598 (declared
	// in wave 20a; 0 here: no progress messages read).
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	int const savedMode = SessionClass::Instance.GameMode;
	TestSkipGrid();
	TestSkipEdges();
	TestFadeNot();
	TestFadeRuns();
	SessionClass::Instance.GameMode = savedMode;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
