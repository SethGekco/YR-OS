// VERIFIES 0x4DA0E0 (FootClass::QueueNavigationList), 0x4DCFE0
// (MoveToTiberium), 0x4DC030 (vt_entry_4F4), 0x4D55F0 (MoveTo), 0x4D55C0
// (StopMoving), 0x4DEE50 (FindNearestDockBuilding), 0x4D9C10
// (IsCellOccupied), 0x4DB0A0 (GetZGradient), 0x4DE770 (IsParalyzed),
// 0x4DF1A0 (ClearMegaMissionData), 0x4DF1C0 (HaveMegaMission), 0x4DF1D0
// (HaveAttackMoveTarget), 0x4DF1E0 (GetMegaMission), 0x4DF1F0
// (GetAttackMoveCoords), 0x4DF310 (MegaMissionIsAttackMove), 0x4DF320
// (ContinueMegaMission), 0x4DF4B0 (RefreshMegaMission), 0x41C050
// (BelongsToATeam), 0x41C010 (IsDisguised), 0x41C020 (IsDisguisedAs),
// 0x41C030 (ClearDisguise), 0x41C070 (IsStandingStill), 0x41C150 / 0x41C160
// (Get/SetLastFlightMapCoords), 0x4D3710 (SetSpeedPercentage). Expected
// states worked out by hand from the pseudocode and disassembly.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"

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

// A foot that counts idle-mode entries and answers a chosen ore cell.
class TestFoot : public FakeFoot
{
public:
	bool EnterIdleMode(bool, bool) override
	{
		++Idles;
		return false;
	}
	CellStruct * ScanForTiberium(CellStruct * result, int range, int) const override
	{
		LastRange = range;
		*result = Ore;
		return result;
	}
	BuildingClass * FindCloserDockBuilding(BuildingTypeClass * type, int, int, int * distance) const override
	{
		LastType = type;
		LastDistance = *distance;
		return Dock;
	}
	int Idles = 0;
	CellStruct Ore{0, 0};
	mutable int LastRange = -1;
	mutable BuildingTypeClass * LastType = nullptr;
	mutable int LastDistance = 0;
	BuildingClass * Dock = nullptr;
};

class RecordingLocomotor : public FakeLocomotion
{
public:
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override { Moved = to; ++Moves; }
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	int OPENYR_SYSTEM_CALL Can_Enter_Cell(CellStruct cell) override { Asked = cell; return 7; }
	int OPENYR_SYSTEM_CALL Z_Gradient() override { return 5; }
	CoordStruct Moved{};
	int Moves = 0;
	bool Moving = false;
	int Stops = 0;
	CellStruct Asked{};
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// QueueNavigationList
	{
		TestFoot foot;
		foot.SetLinkCount(1); // the game's constructor gives every techno one link slot
		FakeTechno a(AbstractType::Unit), b(AbstractType::Unit);
		foot.CurrentMission = Mission::Guard;
		foot.QueueNavigationList(nullptr);
		Check("null: nothing", foot.NavQueue.Count == 0 && foot.Idles == 0);
		foot.QueueNavigationList(&a);
		Check("the first destination", foot.NavQueue.Count == 1 && foot.NavQueue.Items[0] == &a && !foot.NavQueueLoops);
		Check("an idle guard enters idle mode", foot.Idles == 1);
		foot.QueueNavigationList(&b);
		Check("the second", foot.NavQueue.Count == 2 && foot.NavQueue.Items[1] == &b);
		foot.QueueNavigationList(&foot);
		Check("itself closes the loop", foot.NavQueue.Count == 2 && foot.NavQueueLoops);
		foot.NavQueue.Clear();
		foot.QueueNavigationList(&foot);
		Check("itself on an empty queue is just queued", foot.NavQueue.Count == 1 && !foot.NavQueueLoops);
		int const idles = foot.Idles;
		foot.Destination = &a;
		foot.QueueNavigationList(&b);
		Check("a foot with a destination stays busy", foot.Idles == idles);
		foot.Destination = nullptr;
		foot.CurrentMission = Mission::Move;
		foot.QueueNavigationList(&b);
		Check("not a guard: no idle", foot.Idles == idles);
		foot.CurrentMission = Mission::Guard;
		BuildingTypeClass factoryType;
		factoryType.WeaponsFactory = true;
		FakeBuilding factory;
		factory.Type = &factoryType;
		foot.RadioLinks.Items[0] = &factory;
		foot.QueueNavigationList(&b);
		Check("inside a weapons factory: no idle", foot.Idles == idles);
		factoryType.WeaponsFactory = false;
		foot.QueueNavigationList(&b);
		Check("linked to another building: idle", foot.Idles == idles + 1);
	}

	// MoveToTiberium
	{
		std::vector<CellClass *> cells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		CellClass ore;
		ore.MapCoords = CellStruct{5, 6};
		cells[6 * 0x200 + 5] = &ore;
		TestFoot foot;
		foot.Location = CoordStruct{5 * 256 + 100, 6 * 256 + 100, 0};
		Check("nothing found", !foot.MoveToTiberium(3, false) && foot.LastRange == 3 && foot.DestinationsSet == 0);
		foot.Ore = CellStruct{5, 6};
		Check("already on the ore", foot.MoveToTiberium(3, false) && foot.DestinationsSet == 0);
		foot.Ore = CellStruct{5, 7};
		Check("elsewhere: the cell becomes the destination, answer false", !foot.MoveToTiberium(3, false)
			&& foot.DestinationsSet == 1 && foot.LastDestinationSet == &MapClass::InvalidCell
			&& MapClass::InvalidCell.MapCoords == CellStruct{5, 7});
		foot.Ore = CellStruct{5, 6};
		foot.Destination = &ore;
		Check("a foot with a destination answers false", !foot.MoveToTiberium(3, false) && foot.DestinationsSet == 1);
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}

	// vt_entry_4F4, the locomotor slots, FindNearestDockBuilding
	{
		TestFoot foot;
		FakeTechno target(AbstractType::Unit);
		foot.CurrentMission = Mission::Hunt;
		foot.vt_entry_4F4();
		Check("a hunt ends: target and destination dropped", foot.TargetsSet == 1 && foot.LastTargetSet == nullptr
			&& foot.DestinationsSet == 1 && foot.LastDestinationSet == nullptr);
		foot.CurrentMission = Mission::Guard;
		foot.vt_entry_4F4();
		Check("not hunting: nothing", foot.TargetsSet == 1);

		Check("GetZGradient without a locomotor", foot.GetZGradient() == 2);
		CoordStruct const to{1, 2, 3};
		if constexpr (Fixes::Enabled) {
			// FIX FootMoveNoLocomotor: the executable raises E_POINTER.
			Check("MoveTo without a locomotor", !foot.MoveTo(&to));
		}
		RecordingLocomotor locomotor;
		foot.Locomotor = &locomotor;
		Check("GetZGradient from the locomotor", foot.GetZGradient() == 5);
		Check("MoveTo: not moving", !foot.MoveTo(&to) && locomotor.Moves == 1 && locomotor.Moved == to);
		locomotor.Moving = true;
		Check("MoveTo: moving", foot.MoveTo(&to) && locomotor.Moves == 2);
		foot.StopMoving();
		Check("StopMoving", locomotor.Stops == 1);
		CellClass cell;
		cell.MapCoords = CellStruct{9, 9};
		Check("IsCellOccupied asks the locomotor only with alt", foot.IsCellOccupied(&cell, FacingType::North, 0, nullptr, false) == 0);
		Check("IsCellOccupied with alt", foot.IsCellOccupied(&cell, FacingType::North, 0, nullptr, true) == 7
			&& locomotor.Asked == CellStruct{9, 9});

		BuildingTypeClass dockType;
		FakeBuilding dock;
		foot.Dock = &dock;
		Check("FindNearestDockBuilding asks with no distance to beat", foot.FindNearestDockBuilding(&dockType, 1, 2) == &dock
			&& foot.LastType == &dockType && foot.LastDistance == -1);
	}

	// IsParalyzed
	{
		FakeFoot foot;
		Unsorted::CurrentFrame = 100;
		Check("no timer", !foot.IsParalyzed());
		foot.ParalysisTimer.StartTime = 90;
		foot.ParalysisTimer.TimeLeft = 20;
		Check("ten frames left", foot.IsParalyzed());
		Unsorted::CurrentFrame = 110;
		Check("run out", !foot.IsParalyzed());
		foot.ParalysisTimer.StartTime = -1;
		Check("stopped with time left", foot.IsParalyzed());
	}

	// The mega mission
	{
		FakeFoot foot;
		foot.Ready = false; // so QueueMission leaves the queued mission to be seen
		FakeTechno cell(AbstractType::Unit), enemy(AbstractType::Unit);
		cell.Location = CoordStruct{11, 12, 13};
		enemy.Location = CoordStruct{21, 22, 23};
		CoordStruct coords;
		Check("no mega mission", !foot.HaveMegaMission() && !foot.MegaMissionIsAttackMove() && foot.GetMegaMission() == Mission::None);
		foot.GetAttackMoveCoords(&coords);
		Check("no attack-move coords", coords == CoordStruct{-1, -1, -1});
		Check("refresh without one", !foot.RefreshMegaMission());
		foot.MegaMission = Mission::AttackMove;
		foot.MegaDestination = &cell;
		foot.MegaTarget = &enemy;
		Check("an attack-move", foot.HaveMegaMission() && foot.MegaMissionIsAttackMove());
		foot.GetAttackMoveCoords(&coords);
		Check("the destination's coords first", coords == CoordStruct{11, 12, 13});
		foot.MegaDestination = nullptr;
		foot.GetAttackMoveCoords(&coords);
		Check("then the target's", coords == CoordStruct{21, 22, 23});
		foot.MegaDestination = &cell;
		foot.CurrentMission = Mission::Guard;
		Check("continue: move to the destination", foot.ContinueMegaMission() && foot.QueuedMission == Mission::Move
			&& foot.LastDestinationSet == &cell);
		foot.MegaDestination = nullptr;
		Check("continue: attack the target", foot.ContinueMegaMission() && foot.QueuedMission == Mission::Attack
			&& foot.LastTargetSet == &enemy);
		foot.AttackMoveTargetHeld = true;
		Check("HaveAttackMoveTarget", foot.HaveAttackMoveTarget());
		Check("refresh with a fight target: continues, drops the flag", foot.RefreshMegaMission() && !foot.AttackMoveTargetHeld
			&& foot.HaveMegaMission());
		foot.CurrentMission = Mission::Attack;
		Check("refresh while fighting with no held target: cleared", !foot.RefreshMegaMission() && !foot.HaveMegaMission()
			&& foot.MegaTarget == nullptr);
		foot.MegaMission = Mission::AttackMove;
		Check("continue with nothing left clears it", !foot.ContinueMegaMission() && !foot.HaveMegaMission());
	}

	// The small slots
	{
		FakeFoot foot;
		Check("BelongsToATeam", !foot.BelongsToATeam());
		foot.Team = reinterpret_cast<TeamClass *>(&foot);
		Check("BelongsToATeam with one", foot.BelongsToATeam());
		foot.Disguised = true;
		Check("IsDisguised", foot.IsDisguised() && foot.IsDisguisedAs(nullptr));
		foot.ClearDisguise();
		Check("ClearDisguise", !foot.IsDisguised());
		foot.FrozenStill = true;
		Check("IsStandingStill", foot.IsStandingStill());
		foot.SetLastFlightMapCoords(CellStruct{3, 4});
		CellStruct last;
		foot.GetLastFlightMapCoords(&last);
		Check("LastFlightMapCoords", last == CellStruct{3, 4});
		foot.SetSpeedPercentage(2.0);
		Check("SetSpeedPercentage caps at 1", foot.SpeedPercentage == 1.0);
		foot.SetSpeedPercentage(0.25);
		Check("SetSpeedPercentage keeps a fraction", foot.SpeedPercentage == 0.25);
		foot.SetSpeedPercentage(-1.0);
		Check("SetSpeedPercentage floors at 0", foot.SpeedPercentage == 0.0);
		Check("the empty slots", !foot.CanDeployNow() && !foot.vt_entry_4F8() && foot.vt_entry_524() == 0
			&& !foot.TryCrushCell(CellStruct{0, 0}, false));
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
