// VERIFIES 0x44E7B0 (BuildingClass::GetPowerOutput), 0x457A10 (IsAllFogged),
// 0x4593A0 (UnloadBunker), 0x455D50 (SetDestination), 0x455B90 (GetFWFlags),
// 0x4598A0 (IsAbsorbAllowed), 0x455DA0 (IsUnitFactory), 0x449410 (GetYSort),
// 0x447AC0 (GetCoords), 0x453D60 (MarkAllOccupationBits), 0x453DC0
// (UnmarkAllOccupationBits), 0x458DD0 (CanOccupyFire), 0x458E00
// (GetOccupyRangeBonus), 0x4500A0 (GetTargetCoords), 0x44F640 (GetExitCoords),
// 0x45EC20 (BuildingTypeClass::GetFoundationData), 0x464AF0 (Dimension2),
// 0x465DB0 (GetArrayIndex). Expected values worked out by hand from the
// pseudocode.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "game/globals.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"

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

class RecordingLocomotor : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Power_On() override
	{
		++PowerOns;
		return LocomotionClass::Power_On();
	}
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override
	{
		Track = track;
		Forced = coord;
	}
	int PowerOns = 0;
	int Track = -1;
	CoordStruct Forced{};
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	Unsorted::LevelHeight = 104;
	Game::IsActive = true; // the cells' GetBuilding answers only in a game
	BuildingTypeClass type;
	type.Shape = Foundation::_2x3; // width 2, height 3
	FakeBuilding building;
	building.Type = &type;
	building.Location = CoordStruct{1000, 2000, 30};

	// BuildingTypeClass
	{
		type.ArrayIndex = 17;
		Check("GetArrayIndex", type.GetArrayIndex() == 17);
		CellStruct * const none = type.GetFoundationData(false);
		Check("no foundation data: the terminator alone", none[0].X == 0x7FFF && none[0].Y == 0x7FFF);
		CellStruct data[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
		type.FoundationData = data;
		Check("the type's own data", type.GetFoundationData(true) == data);
		type.Height = 2;
		CoordStruct size;
		type.Dimension2(&size);
		Check("Dimension2", size.X == 512 && size.Y == 768 && size.Z == 208);
	}

	// GetCoords, GetYSort, GetTargetCoords, GetExitCoords
	{
		CoordStruct coords;
		building.GetCoords(&coords);
		Check("GetCoords is the footprint's centre", coords.X == 1000 + 128 && coords.Y == 2000 + 256 && coords.Z == 30);
		int const base = building.ObjectClass::GetYSort();
		Check("GetYSort plain", building.GetYSort() == base);
		type.TurretAnimIsVoxel = true;
		Check("GetYSort voxel turret", building.GetYSort() == base + 0x20);
		type.Gate = true;
		Check("GetYSort gate", building.GetYSort() == base + 0x10);
		type.TurretAnimIsVoxel = false;
		type.Gate = false;
		type.TargetCoordOffset = CoordStruct{5, 6, 7};
		building.GetTargetCoords(&coords);
		Check("GetTargetCoords", coords.X == 1133 && coords.Y == 2262 && coords.Z == 37);
		building.GetExitCoords(&coords, 0);
		Check("GetExitCoords without an exit is the centre", coords.X == 1128 && coords.Y == 2256);
		type.ExitCoord = CoordStruct{-256, 0, 1};
		building.GetExitCoords(&coords, 0);
		Check("GetExitCoords with one is relative to Location", coords.X == 744 && coords.Y == 2000 && coords.Z == 31);
	}

	// GetOccupyRangeBonus, CanOccupyFire, IsAbsorbAllowed, IsUnitFactory
	{
		Check("GetOccupyRangeBonus is half the smaller side", building.GetOccupyRangeBonus() == 1);
		type.Shape = Foundation::_4x2;
		Check("GetOccupyRangeBonus 4x2", building.GetOccupyRangeBonus() == 1);
		type.Shape = Foundation::_3x3;
		Check("GetOccupyRangeBonus 3x3", building.GetOccupyRangeBonus() == 1);
		type.Shape = Foundation::_2x3;
		Check("CanOccupyFire needs the flags", !building.CanOccupyFire());
		type.CanBeOccupied = true;
		type.CanOccupyFire = true;
		Check("CanOccupyFire needs an occupant", !building.CanOccupyFire());
		InfantryClass * nobody = nullptr;
		building.Occupants.AddItem(nobody);
		Check("CanOccupyFire", building.CanOccupyFire());
		building.Occupants.Clear();
		Check("IsAbsorbAllowed off", !building.IsAbsorbAllowed());
		type.InfantryAbsorb = true;
		Check("IsAbsorbAllowed on", building.IsAbsorbAllowed());
		type.InfantryAbsorb = false;
		Check("IsUnitFactory: a plain building is not", !building.IsUnitFactory());
		type.Factory = AbstractType::UnitType;
		Check("IsUnitFactory: a war factory", building.IsUnitFactory());
		type.Factory = AbstractType::BuildingType;
		Check("IsUnitFactory: a construction yard is not", !building.IsUnitFactory());
		type.UnitRepair = true;
		Check("IsUnitFactory: a repair depot counts", building.IsUnitFactory());
		type.UnitRepair = false;
		type.Factory = AbstractType::None;
	}

	// GetPowerOutput
	{
		type.Power = 100;
		type.ExtraPowerBonus = 50;
		Check("unpowered: nothing", building.GetPowerOutput() == 0);
		building.HasPower = true;
		building.Health = 100;
		type.Strength = 100;
		Check("full health", building.GetPowerOutput() == 100);
		building.Health = 50;
		Check("scaled by the health fraction", building.GetPowerOutput() == 50);
		// LIBRARY Delta6 PowerPlant.DamageFactor= (Phobos 0.5): the lost
		// half (50) times the factor taken off.
		{
			BuildingTypeClass & plant = *new BuildingTypeClass("B4BPLANT"); // kept
			CCINIClass rules;
			rules.WriteString("B4BPLANT", "PowerPlant.DamageFactor", "0.5");
			Library::Select(Library::Id::Delta6);
			Check("delta6: no factor, gamemd's", building.GetPowerOutput() == 50);
			Library::Delta6::Read_Keys_Techno(&plant, &rules);
			building.Type = &plant;
			plant.Power = 100;
			plant.Strength = 100;
			Check("delta6: 0.5 of the lost half", building.GetPowerOutput() == 75);
			rules.WriteString("B4BPLANT", "PowerPlant.DamageFactor", "3");
			Library::Delta6::Read_Keys_Techno(&plant, &rules);
			Check("delta6: never below 0", building.GetPowerOutput() == 0);
			rules.WriteString("B4BPLANT", "PowerPlant.DamageFactor", "0");
			Library::Delta6::Read_Keys_Techno(&plant, &rules);
			Check("delta6: 0 keeps the full output", building.GetPowerOutput() == 100);
			Library::Clear();
			Check("cleared: gamemd's", building.GetPowerOutput() == 50);
			building.Type = &type;
		}
		building.HasExtraPowerBonus = true;
		Check("the extra bonus", building.GetPowerOutput() == 75);
		building.HasExtraPowerBonus = false;
		type.UnitAbsorb = true;
		building.Passengers.NumPassengers = 3;
		Check("an absorber's passengers", building.GetPowerOutput() == 125);
		building.Passengers.NumPassengers = 0;
		type.UnitAbsorb = false;
		BuildingTypeClass upgrade;
		upgrade.Power = 20;
		building.Upgrades[1] = &upgrade;
		Check("upgrades count only when the level is set", building.GetPowerOutput() == 50);
		building.UpgradeLevel = 1;
		Check("an upgrade's power", building.GetPowerOutput() == 60);
		building.UpgradeLevel = 0;
		building.Upgrades[1] = nullptr;
		building.BeingWarpedOut = true;
		Check("warped out: nothing", building.GetPowerOutput() == 0);
		building.BeingWarpedOut = false;
		type.Power = -50;
		Check("a drain-only type reports nothing", building.GetPowerOutput() == 0);
		type.Power = 100;
	}

	// IsAllFogged, Mark/UnmarkAllOccupationBits, GetFWFlags: a map.
	{
		std::vector<CellClass *> cells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		CellClass here, east, south;
		here.MapCoords = CellStruct{3, 7};
		east.MapCoords = CellStruct{4, 7};
		south.MapCoords = CellStruct{3, 8};
		cells[7 * 0x200 + 3] = &here;
		cells[7 * 0x200 + 4] = &east;
		cells[8 * 0x200 + 3] = &south;
		building.Location = CoordStruct{3 * 256 + 128, 7 * 256 + 128, 0};
		CellStruct data[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
		type.FoundationData = data;
		Check("nothing fogged", !building.IsAllFogged());
		here.Flags |= static_cast<unsigned>(CellFlag::Fogged);
		Check("one cell fogged", !building.IsAllFogged());
		east.Flags |= static_cast<unsigned>(CellFlag::Fogged);
		Check("all fogged", building.IsAllFogged());
		type.FoundationData = nullptr;
		Check("no footprint: trivially all fogged", building.IsAllFogged());

		building.BuildingClass::MarkAllOccupationBits(CoordStruct{4 * 256 + 10, 7 * 256 + 200, 0});
		Check("the building bit is set on the cell under the position", east.OccupationFlags == 0x80);
		east.OccupationFlags |= 0x3;
		building.BuildingClass::UnmarkAllOccupationBits(CoordStruct{4 * 256 + 10, 7 * 256 + 200, 0});
		Check("only the building bit is cleared", east.OccupationFlags == 0x3);

		BuildingTypeClass wallType;
		wallType.FirestormWall = true;
		FakeBuilding eastWall, southWall;
		eastWall.Type = &wallType;
		eastWall.IsAlive = true;
		southWall.Type = &wallType;
		southWall.IsAlive = true;
		east.FirstObject = &eastWall;
		south.FirstObject = &southWall;
		// A fresh object starts in limbo (the ObjectClass constructor); a
		// placed wall is not.
		eastWall.InLimbo = false;
		southWall.InLimbo = false;
		Check("east and south walls", building.GetFWFlags() == 0x6);
		southWall.InLimbo = true;
		Check("a limboed wall does not count", building.GetFWFlags() == 0x2);
		eastWall.IsAlive = false;
		Check("a dead one neither", building.GetFWFlags() == 0);
		Retire(eastWall); // the destructor is real (tests/fakes.h)
		Retire(southWall);
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}

	// SetDestination
	{
		FakeTechno rally(AbstractType::Unit);
		building.CurrentMission = Mission::Guard;
		building.BuildingClass::SetDestination(&rally, true);
		Check("a plain building keeps no archive target", building.ArchiveTarget == nullptr);
		type.Factory = AbstractType::UnitType;
		building.BuildingClass::SetDestination(&rally, true);
		Check("a factory records the rally point", building.ArchiveTarget == &rally);
		building.ArchiveTarget = nullptr;
		type.Factory = AbstractType::None;
		type.ConstructionYard = true;
		building.BuildingClass::SetDestination(&rally, true);
		Check("so does a construction yard", building.ArchiveTarget == &rally);
		building.ArchiveTarget = nullptr;
		building.CurrentMission = Mission::Selling;
		building.BuildingClass::SetDestination(&rally, true);
		Check("not while selling", building.ArchiveTarget == nullptr);
		building.CurrentMission = Mission::Guard;
		type.ConstructionYard = false;
	}

	// UnloadBunker
	{
		// Records what SendToFirstLink is told (the converted body has no
		// link to tell).
		class RecordingBunker : public FakeBuilding
		{
		public:
			RadioCommand SendToFirstLink(RadioCommand command) override
			{
				++RadioCommandsSent;
				LastRadioCommand = command;
				return RadioCommand::AnswerInvalid;
			}
			int RadioCommandsSent = 0;
			RadioCommand LastRadioCommand = RadioCommand::AnswerInvalid;
		};
		RecordingBunker bunker;
		bunker.Type = &type;
		bunker.Location = CoordStruct{1000, 2000, 30};
		FakeUnit tank;
		RecordingLocomotor locomotor;
		tank.Locomotor = &locomotor;
		tank.SpeedPercentage = 0.0;
		tank.BunkerLinkedItem = &bunker;
		bunker.BunkerLinkedItem = &tank;
		bunker.UnloadBunker();
		Check("the locomotor is powered on", locomotor.PowerOns == 1);
		Check("and sent one cell south-west of the centre", locomotor.Track == 0x47
			&& locomotor.Forced == CoordStruct{1000 + 128 - 128, 2000 + 256 + 128, 30});
		Check("the speed restored", tank.SpeedPercentage == 1.0);
		Check("both links cut", tank.BunkerLinkedItem == nullptr && bunker.BunkerLinkedItem == nullptr);
		Check("the radio told", bunker.RadioCommandsSent == 1 && bunker.LastRadioCommand == RadioCommand::NotifyUnlink);
		bunker.UnloadBunker();
		Check("nothing linked: nothing", bunker.RadioCommandsSent == 1);
		FakeTechno soldier(AbstractType::Infantry);
		bunker.BunkerLinkedItem = &soldier;
		bunker.UnloadBunker();
		Check("a non-unit link is left alone", bunker.BunkerLinkedItem == &soldier && bunker.RadioCommandsSent == 1);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
