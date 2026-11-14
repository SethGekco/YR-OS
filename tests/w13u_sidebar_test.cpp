// TabClass::Activate and the command bar it puts up (wave 13b, upper
// range): the four ways (shown or hidden, thumb open or closed), the
// gadget list, the tips registered with a real tool tip manager and the
// redraw. SidebarClass's Activate (0x6A7D70) is a pending seam and a
// handler here. Expected values by hand from the disassembly.
// VERIFIES 0x6D04F0
// VERIFIES 0x6D1200
#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/pending.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int calls = 0;
int lastControl = 0;
bool answer = false;

bool Listed(GadgetClass * gadget)
{
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		if (at == gadget) {
			return true;
		}
	}
	return false;
}

int ListLength()
{
	int count = 0;
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		++count;
	}
	return count;
}

bool HasTip(ToolTipManager & tips, unsigned id, char const * text)
{
	ToolTip tip;
	return tips.Find(id, &tip) && tip.Text != nullptr && std::strcmp(tip.Text, text) == 0;
}

void Place(GadgetClass & gadget, unsigned id, int x)
{
	static_cast<ControlClass &>(gadget).ID = id;
	gadget.X = x;
	gadget.Y = x + 1;
	gadget.Width = 20;
	gadget.Height = 10;
}

void Test()
{
	Pending::Install(0x6A7D70, [](SidebarClass * self, int control) {
		Check("the sidebar part is the map object's", self == &TabClass::Instance);
		++calls;
		lastControl = control;
		return answer;
	});
	ToolTipManager tips{};
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	TabClass & tab = TabClass::Instance;
	MapClass & map = MapClass::Instance;

	Place(InitialValues::g_b0cc40, 0xF1, 600);
	Place(InitialValues::g_b0ccb0, 0xF0, 620);
	for (int i = 0; i < 25; ++i) {
		Place(ShapeButtonClass::Buttons[i], 100 + i, 10 * i);
	}
	// The command buttons' slots: Cheer names slot 30 (no button) and
	// PlanningMode slot -1; the rest name slots 0 to 8.
	int const slotOf[11] = {3, -1, 4, 5, 2, 0, 1, 6, 7, 8, 30};
	for (int i = 0; i < 11; ++i) {
		ShapeButtonClass::ButtonSlots[i] = slotOf[i];
	}
	for (int i = 11; i < 25; ++i) {
		ShapeButtonClass::ButtonSlots[i] = -1;
	}
	ShapeButtonClass::ButtonSlots[20] = 24; // a slot past the names: its tip goes too
	TabClass::GuardIndex = 0;
	TabClass::PlanningModeIndex = 1;
	TabClass::StopIndex = 2;
	TabClass::Team01Index = 3;
	TabClass::DeployIndex = 4;
	TabClass::AttackMoveIndex = 5;
	TabClass::BeaconIndex = 6;
	TabClass::Team02Index = 7;
	TabClass::Team03Index = 8;
	TabClass::TypeSelectIndex = 9;
	TabClass::CheerIndex = 10;

	// Nothing changed: nothing else.
	answer = false;
	map.RedrawBitfield = 0;
	unsigned char const redraws = map.Redraws;
	Check("unchanged: the answer", !tab.Activate(-1) && calls == 1 && lastControl == -1);
	Check("unchanged: nothing done", DisplayClass::Buttons == nullptr && tips.GetToolTipCount() == 0
		&& map.RedrawBitfield == 0 && map.Redraws == redraws);

	// Shown, thumb closed: the closed thumb and its tip.
	answer = true;
	tab.IsSidebarActive = true;
	tab.ThumbActive = false;
	Check("shown, closed: the answer", tab.Activate(1) && calls == 2 && lastControl == 1);
	Check("shown, closed: the thumb listed", Listed(&InitialValues::g_b0cc40) && ListLength() == 1);
	ToolTip tip;
	Check("shown, closed: its tip", HasTip(tips, 0xF1, "Tip:ThumbClosed") && tips.Find(0xF1, &tip)
		&& tip.Bounds.X == 600 && tip.Bounds.Y == 601 && tip.Bounds.Width == 20 && tip.Bounds.Height == 10
		&& !tip.Unknown_18 && tips.GetToolTipCount() == 1);
	Check("shown, closed: redrawn", map.RedrawBitfield == 2 && map.Redraws == static_cast<unsigned char>(redraws + 1));

	// Hidden, thumb closed: the thumb and the tip of id 0xF1 go.
	tab.IsSidebarActive = false;
	Check("hidden, closed: the answer", tab.Activate(0) && calls == 3);
	Check("hidden, closed: the thumb gone", DisplayClass::Buttons == nullptr && tips.GetToolTipCount() == 0);
	Check("hidden, closed: redrawn", map.Redraws == static_cast<unsigned char>(redraws + 2));

	// Shown, thumb open: the command bar. One button is in another list
	// first: Zap takes it out.
	ShapeButtonClass stray;
	ShapeButtonClass::Buttons[0].AddTail(stray);
	tab.IsSidebarActive = true;
	tab.ThumbActive = true;
	Check("shown, open: the answer", tab.Activate(1) && calls == 4);
	bool all = true;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) {
		all = all && Listed(&button);
	}
	Check("shown, open: 25 buttons and the open thumb", all && Listed(&InitialValues::g_b0ccb0) && !Listed(&InitialValues::g_b0cc40)
		&& !Listed(&stray) && ListLength() == 26 && DisplayClass::Buttons == &ShapeButtonClass::Buttons[0]);
	Check("shown, open: the buttons' tips", HasTip(tips, 100 + 0, "Tip:AttackMove") && HasTip(tips, 101, "Tip:Beacon")
		&& HasTip(tips, 102, "Tip:Deploy") && HasTip(tips, 103, "Tip:Guard") && HasTip(tips, 104, "Tip:Stop")
		&& HasTip(tips, 105, "Tip:Team01") && HasTip(tips, 106, "Tip:Team02") && HasTip(tips, 107, "Tip:Team03")
		&& HasTip(tips, 108, "Tip:TypeSelect") && HasTip(tips, 0xF0, "Tip:ThumbOpen"));
	Check("shown, open: no Cheer or PlanningMode button, no tip", tips.GetToolTipCount() == 10);
	Check("shown, open: a tip's rectangle", tips.Find(104, &tip) && tip.Bounds.X == 40 && tip.Bounds.Y == 41
		&& tip.Bounds.Width == 20);

	// Hidden, thumb open: everything off the list, the tips of the slots'
	// buttons and of id 0xF0 gone. Button 24's slot (index 20) removes a
	// tip it never had; a tip of another id stays.
	ToolTip other;
	other.GadgetID = 0x500;
	tips.Add(other);
	tab.IsSidebarActive = false;
	Check("hidden, open: the answer", tab.Activate(0) && calls == 5);
	Check("hidden, open: the list empty", DisplayClass::Buttons == nullptr);
	Check("hidden, open: the tips gone", tips.GetToolTipCount() == 1 && tips.Find(0x500, nullptr));
	tips.Remove(0x500);

	// AddCommandButtons by itself: the same list and tips.
	tab.AddCommandButtons();
	Check("add: 26 listed, 10 tips", ListLength() == 26 && tips.GetToolTipCount() == 10);
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) {
		DisplayClass::Instance.RemoveButton(&button);
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0ccb0);
	for (unsigned id : {100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 0xF0u}) {
		tips.Remove(id);
	}

	tab.IsSidebarActive = false;
	tab.ThumbActive = false;
	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;
	Pending::Remove(0x6A7D70);
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
