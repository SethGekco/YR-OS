// VERIFIES 0x471C90 (CaptureManagerClass::CanCapture) and VERIFIES 0x472640
// (NeedsToDrawLinks). Expected values worked out by hand from the
// pseudocode.
#include "fakes.h"
#include "capture/capturemanagerclass.h"

#include "game/globals.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	HouseClass houseA;
	HouseClass houseB;
	UnitTypeClass type;
	FakeTechno controller(AbstractType::Infantry);
	controller.Owner = &houseA;
	FakeTechno target(AbstractType::Unit);
	target.Owner = &houseB;
	target.TypePtr = &type;
	CaptureManagerClass manager;
	manager.Owner = &controller;
	manager.MaxControlNodes = 2;

	// CanCapture.
	Check("null: no", !manager.CanCapture(nullptr));
	Check("a plain enemy vehicle: yes", manager.CanCapture(&target));
	target.Owner = &houseA;
	Check("one's own: no", !manager.CanCapture(&target));
	target.Owner = &houseB;
	type.ImmuneToPsionics = true;
	Check("immune: no", !manager.CanCapture(&target));
	type.ImmuneToPsionics = false;
	FakeTechno bunker(AbstractType::Building);
	target.BunkerLinkedItem = &bunker;
	Check("a vehicle in a bunker: no", !manager.CanCapture(&target));
	target.Kind = AbstractType::Infantry;
	Check("a bunker link on something else does not matter", manager.CanCapture(&target));
	target.Kind = AbstractType::Unit;
	target.BunkerLinkedItem = nullptr;
	target.MindControlledByAUnit = true;
	Check("already controlled: no", !manager.CanCapture(&target));
	target.MindControlledByAUnit = false;
	target.MindControlledByHouse = &houseA;
	Check("controlled by a house: no", !manager.CanCapture(&target));
	target.MindControlledByHouse = nullptr;
	target.IronCurtainTimer.StartTime = -1;
	target.IronCurtainTimer.TimeLeft = 5;
	Check("iron-curtained: no", !manager.CanCapture(&target));
	target.IronCurtainTimer.TimeLeft = 0;
	ControlNode nodes[2];
	ControlNode * nodePointers[2] = {&nodes[0], &nodes[1]};
	manager.ControlNodes.SetCapacity(2, nodePointers);
	manager.ControlNodes.Count = 2;
	Check("full: no", !manager.CanCapture(&target));
	manager.InfiniteMindControl = true;
	Check("full but infinite: yes", manager.CanCapture(&target));
	manager.InfiniteMindControl = false;
	manager.MaxControlNodes = 1;
	Check("quirk: a maximum of one may always capture", manager.CanCapture(&target));
	manager.MaxControlNodes = 2;
	manager.ControlNodes.Count = 1;
	Check("room again: yes", manager.CanCapture(&target));
	target.CurrentMission = Mission::Selling;
	Check("being sold: no", !manager.CanCapture(&target));
	target.CurrentMission = Mission::Construction;
	Check("being built: no", !manager.CanCapture(&target));
	target.CurrentMission = Mission::Guard;
	Check("guarding: yes", manager.CanCapture(&target));

	// NeedsToDrawLinks.
	manager.ControlNodes.Count = 0;
	Check("nothing selected, no nodes: no", !manager.NeedsToDrawLinks());
	controller.IsSelected = true;
	Check("the controller selected: yes", manager.NeedsToDrawLinks());
	controller.IsSelected = false;
	FakeTechno transport(AbstractType::Unit);
	controller.Transporter = &transport;
	Check("an unselected transport: no", !manager.NeedsToDrawLinks());
	transport.IsSelected = true;
	Check("a selected transport: yes", manager.NeedsToDrawLinks());
	transport.IsSelected = false;
	nodes[0].Unit = &target;
	nodes[0].LinkDrawTimer.StartTime = -1;
	nodes[0].LinkDrawTimer.TimeLeft = 0;
	manager.ControlNodes.Count = 1;
	Check("a node with a spent timer: no", !manager.NeedsToDrawLinks());
	target.IsSelected = true;
	Check("a selected controlled unit: yes", manager.NeedsToDrawLinks());
	target.IsSelected = false;
	nodes[0].LinkDrawTimer.TimeLeft = 5;
	Check("a stopped timer with time left: yes", manager.NeedsToDrawLinks());
	nodes[0].LinkDrawTimer.StartTime = 100;
	nodes[0].LinkDrawTimer.TimeLeft = 10;
	Unsorted::CurrentFrame = 105;
	Check("a running timer: yes", manager.NeedsToDrawLinks());
	Unsorted::CurrentFrame = 110;
	Check("a running timer that ran out: no", !manager.NeedsToDrawLinks());
	Unsorted::CurrentFrame = 200;
	Check("long over: no", !manager.NeedsToDrawLinks());
	manager.ControlNodes.SetCapacity(0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
