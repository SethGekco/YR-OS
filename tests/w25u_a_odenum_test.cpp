// The EnumChildWindows runs of OwnerDraw's layout code no call reaches
// (wave 25b, in ui/odextras): the two counts 0x60A230 (group A, the count)
// and 0x60A300 (group B, whether one was counted), each with its counter
// cleared first; the three plain runs 0x60A5A0, 0x60AA50 and 0x60AF40 with
// their callbacks and the parameter 0; and the repaint callback 0x622440.
// The child runs are a handler of the test's: it records the callback and
// stands in for what the callback would count. Expected values by hand
// from the disassembly.
// VERIFIES 0x60A230
// VERIFIES 0x60A300
// VERIFIES 0x60A5A0
// VERIFIES 0x60AA50
// VERIFIES 0x60AF40
// VERIFIES 0x622440
#include "platform/windowops.h"
#include "ui/odextras.h"
#include "ui/ownerdraw.h"

#include <cstdint>
#include <cstdio>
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

alignas(16) char Windows[4 * 16];

struct Run
{
	void * Parent;
	Platform::EnumChildProc Proc;
	std::intptr_t Param;
	int CountAtEntry;
};

std::vector<Run> Runs;
int ChildrenA = 0; // what the group A callback would count
int ChildrenB = 0;

int On_Enum(void * parent, Platform::EnumChildProc proc, std::intptr_t param)
{
	int entry = -1;
	if (proc == &OwnerDraw::CountLayoutButtonA) {
		entry = OwnerDraw::LayoutButtonCountA;
		OwnerDraw::LayoutButtonCountA += ChildrenA;
	} else if (proc == &OwnerDraw::CountLayoutButtonB) {
		entry = OwnerDraw::LayoutButtonCountB;
		OwnerDraw::LayoutButtonCountB += ChildrenB;
	}
	Runs.push_back(Run{parent, proc, param, entry});
	return 1;
}

struct Paint
{
	char Kind; // 'I' invalidated, 'U' updated
	void * Window;
	void const * Rect;
	int Erase;
};

std::vector<Paint> Paints;

int On_Invalidate(void * window, void const * rect, int erase)
{
	Paints.push_back(Paint{'I', window, rect, erase});
	return 1;
}

int On_Update(void * window)
{
	Paints.push_back(Paint{'U', window, nullptr, 0});
	return 1;
}

} // namespace

int main()
{
	Platform::EnumChildWindowsHandler = &On_Enum;
	void * const dialog = &Windows[16];

	// Group A: the counter cleared before the run, the count answered.
	OwnerDraw::LayoutButtonCountA = 9;
	ChildrenA = 3;
	Check("count A: the count", OwnerDraw::Count_Layout_Buttons_A(dialog) == 3);
	Check("count A: one run, cleared first", Runs.size() == 1 && Runs[0].Parent == dialog
		&& Runs[0].Proc == &OwnerDraw::CountLayoutButtonA && Runs[0].Param == 0 && Runs[0].CountAtEntry == 0);
	ChildrenA = 0;
	Check("count A: none", OwnerDraw::Count_Layout_Buttons_A(dialog) == 0 && OwnerDraw::LayoutButtonCountA == 0);

	// Group B: at least one counted.
	Runs.clear();
	OwnerDraw::LayoutButtonCountB = 5;
	ChildrenB = 0;
	Check("has B: none counted, false", !OwnerDraw::Has_Layout_Button_B(dialog));
	Check("has B: cleared first", Runs.size() == 1 && Runs[0].Proc == &OwnerDraw::CountLayoutButtonB
		&& Runs[0].CountAtEntry == 0 && Runs[0].Param == 0);
	ChildrenB = 1;
	Check("has B: one counted, true", OwnerDraw::Has_Layout_Button_B(dialog));
	ChildrenB = 4;
	Check("has B: four counted, true", OwnerDraw::Has_Layout_Button_B(dialog) && OwnerDraw::LayoutButtonCountB == 4);

	// The three plain runs, each with its callback and 0.
	Runs.clear();
	OwnerDraw::Classify_Layout_Bands(dialog);
	OwnerDraw::Reset_Control_Draw_Modes(dialog);
	OwnerDraw::Init_Compact_Dialog_Controls(dialog);
	Check("plain runs: three", Runs.size() == 3);
	Check("plain runs: the callbacks in order", Runs.size() == 3 && Runs[0].Proc == &OwnerDraw::ClassifyLayoutBand
		&& Runs[1].Proc == &OwnerDraw::ResetControlDrawModeAndTimerProc
		&& Runs[2].Proc == &OwnerDraw::InitCompactDialogControlsProc);
	Check("plain runs: the dialog and 0", Runs.size() == 3 && Runs[0].Parent == dialog && Runs[1].Parent == dialog
		&& Runs[2].Parent == dialog && Runs[0].Param == 0 && Runs[1].Param == 0 && Runs[2].Param == 0);

	// The repaint callback: invalidated over the rectangle, no erase, then
	// painted; 1 to go on.
	Platform::InvalidateRectHandler = &On_Invalidate;
	Platform::UpdateWindowHandler = &On_Update;
	int rect[4] = {1, 2, 3, 4};
	void * const child = &Windows[32];
	Check("repaint: 1", OwnerDraw::RepaintChildProc(child, reinterpret_cast<std::intptr_t>(&rect[0])) == 1);
	Check("repaint: invalidate then update", Paints.size() == 2 && Paints[0].Kind == 'I' && Paints[0].Window == child
		&& Paints[0].Rect == &rect[0] && Paints[0].Erase == 0 && Paints[1].Kind == 'U' && Paints[1].Window == child);
	Paints.clear();
	Check("repaint: no rectangle, the whole window", OwnerDraw::RepaintChildProc(child, 0) == 1 && Paints.size() == 2
		&& Paints[0].Rect == nullptr);

	Platform::InvalidateRectHandler = nullptr;
	Platform::UpdateWindowHandler = nullptr;
	Platform::EnumChildWindowsHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_odenum: all checks passed\n");
	return 0;
}
