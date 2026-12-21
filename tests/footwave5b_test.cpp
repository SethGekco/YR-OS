// VERIFIES 0x4D3780 (FootClass::Mark), VERIFIES 0x4DFA50 (CanBeSelected), VERIFIES 0x4D94A0
// (vt_entry_47C), VERIFIES 0x4D9FF0 (vt_entry_4F0), VERIFIES 0x4DA230 (CanBeRecruited),
// VERIFIES 0x41B870 (AircraftClass::NextMission), VERIFIES 0x41B5E0 (ReadyToNextMission),
// VERIFIES 0x41A590 (Scatter), VERIFIES 0x41C1E0 (TurretFacing), VERIFIES 0x41A570 (GetRealFacing),
// VERIFIES 0x41B900 (DecreaseAmmo), VERIFIES 0x41B9E0 (IsNotWarpingIn). Expected values
// worked out by hand from the pseudocode and the disassembly.
#include "fakes.h"
#include "w24l_standinlocomotor.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "team/teamclass.h"
#include "unittype/unittypeclass.h"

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

// A foot object whose slot 41 answers a position of the test's choosing.
class Aimed : public FakeFoot
{
public:
	Aimed() : FakeFoot(AbstractType::Unit) {}
	CoordStruct * GetTargetCoords(CoordStruct * result) const override
	{
		*result = Aim;
		return result;
	}
	CoordStruct Aim{};
};

// A locomotor that answers the air layer (ILocomotion slot 29).
class Airborne : public FakeLocomotion
{
public:
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Air; }
};

// An aircraft that records how it was sent idle (slot 289).
class Idler : public FakeAircraft
{
public:
	bool EnterIdleMode(bool initial, bool unused) override
	{
		++Idles;
		Initial = initial;
		Unused = unused;
		return true;
	}
	int Idles = 0;
	bool Initial = true;
	bool Unused = false;
};

} // namespace

int main()
{
	int const savedLevelHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104; // an object at height 0 is on the floor
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	rules.JumpjetCruiseHeight = 500;

	// FootClass::Mark
	{
		std::vector<CellClass *> cells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		static CellClass cell;
		cell.MapCoords = CellStruct{3, 7};
		cells[7 * 0x200 + 3] = &cell;
		// The path finder's two arrays the executable makes with the map,
		// which CellClass::RecalcAttributes (reached from AddContentAt)
		// writes unchecked: one entry for this empty MapRect (the index
		// is clamped to ValidMapCellCount - 1).
		MapClass & map = MapClass::Instance;
		static CellLevelPassabilityStruct levels{};
		static LevelAndPassabilityStruct2 levels2{};
		CellLevelPassabilityStruct * const oldLevels = map.LevelAndPassability;
		LevelAndPassabilityStruct2 * const oldLevels2 = map.LevelAndPassabilityStruct2pointer_70;
		int const oldValid = map.ValidMapCellCount;
		map.LevelAndPassability = &levels;
		map.LevelAndPassabilityStruct2pointer_70 = &levels2;
		map.ValidMapCellCount = 1;

		UnitTypeClass type;
		type.AllowCellContent = true;
		FakeFoot foot(AbstractType::Unit);
		foot.TypePtr = &type;
		foot.Location = CoordStruct{3 * 256 + 128, 7 * 256 + 128, 0};
		foot.InLimbo = false; // a new object starts in limbo
		LentLocomotor lent(foot); // the layer is the locomotor's answer

		Check("Change answers true at once", foot.FootClass::Mark(MarkType::Change) && !foot.IsOnMap && cell.FirstObject == nullptr);
		Check("Up of an object that is not down fails", !foot.FootClass::Mark(MarkType::Up) && cell.FirstObject == nullptr);
		Check("Down succeeds", foot.FootClass::Mark(MarkType::Down) && foot.IsOnMap);
		Check("Down enters the object in its cell", cell.FirstObject == &foot);
		Check("a second Down fails and changes nothing", !foot.FootClass::Mark(MarkType::Down) && cell.FirstObject == &foot && foot.NextObject == nullptr);
		Check("Up succeeds", foot.FootClass::Mark(MarkType::Up) && !foot.IsOnMap);
		Check("Up takes the object out of its cell", cell.FirstObject == nullptr);
		Check("ChangeRedraw puts it down as well", foot.FootClass::Mark(MarkType::ChangeRedraw) && cell.FirstObject == &foot);
		Check("Up again", foot.FootClass::Mark(MarkType::Up) && cell.FirstObject == nullptr);

		foot.InLimbo = true;
		Check("an object in limbo is not marked", !foot.FootClass::Mark(MarkType::Down) && cell.FirstObject == nullptr && !foot.IsOnMap);
		foot.InLimbo = false;

		// In the air the cell is left alone. The layer is the locomotor's
		// answer (FootClass::InWhichLayer, 0x4DB7E0); the height alone
		// does not decide it.
		foot.Height = 300;
		Check("high up with a ground locomotor: still in its cell",
			foot.FootClass::Mark(MarkType::Down) && foot.IsOnMap && cell.FirstObject == &foot);
		Check("and out of it again", foot.FootClass::Mark(MarkType::Up) && cell.FirstObject == nullptr);
		Airborne airborne;
		foot.Locomotor = &airborne;
		Check("an airborne object goes down", foot.FootClass::Mark(MarkType::Down) && foot.IsOnMap);
		Check("an airborne object is in no cell", cell.FirstObject == nullptr);
		Check("an airborne object comes up", foot.FootClass::Mark(MarkType::Up) && !foot.IsOnMap);
		foot.Locomotor = &lent.Legs;
		foot.Height = 0;

		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		map.LevelAndPassability = oldLevels;
		map.LevelAndPassabilityStruct2pointer_70 = oldLevels2;
		map.ValidMapCellCount = oldValid;
	}

	// FootClass::CanBeSelected
	{
		UnitTypeClass type;
		FakeFoot foot(AbstractType::Unit);
		foot.TypePtr = &type;
		type.Selectable = true;
		Check("selectable by its type", foot.FootClass::CanBeSelected());
		foot.IsAttackedByLocomotor = true;
		Check("not while a locomotor holds it", !foot.FootClass::CanBeSelected());
		foot.IsAttackedByLocomotor = false;
		type.Selectable = false;
		Check("not when the type is not", !foot.FootClass::CanBeSelected());
	}

	// vt_entry_47C and vt_entry_4F0
	{
		Aimed foot;
		FakeFoot other(AbstractType::Unit);
		foot.vt_entry_47C(&other);
		Check("vt_entry_47C stores the word at +0x5A0", foot.unknown_5A0 == &other);
		foot.vt_entry_47C(nullptr);
		Check("vt_entry_47C stores null too", foot.unknown_5A0 == nullptr);

		foot.Aim = CoordStruct{1234, -5678, 91};
		CoordStruct result{};
		CoordStruct * const returned = foot.vt_entry_4F0(&result);
		Check("vt_entry_4F0 answers its buffer", returned == &result);
		Check("vt_entry_4F0 copies the target coordinates", result.X == 1234 && result.Y == -5678 && result.Z == 91);
	}

	// FootClass::CanBeRecruited
	{
		bool const savedGuard = MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable;
		bool const savedAttack = MissionControlClass::Array[static_cast<int>(Mission::Attack)].Recruitable;
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = true;
		MissionControlClass::Array[static_cast<int>(Mission::Attack)].Recruitable = false;

		static HouseClass house;
		static HouseClass stranger;
		FakeFoot foot(AbstractType::Unit);
		foot.Owner = &house;
		foot.CurrentMission = Mission::Guard;
		foot.RecruitableA = true;
		foot.InLimbo = false; // a new object starts in limbo
		Check("recruited by its own house", foot.CanBeRecruited(&house));
		Check("not by another house", !foot.CanBeRecruited(&stranger));
		Check("not by no house", !foot.CanBeRecruited(nullptr));
		// LIBRARY Delta6 (Phobos 0.6): not while crashing or sinking.
		foot.IsCrashing = true;
		Check("crashing, before Delta 6: recruited", foot.CanBeRecruited(&house));
		Library::Select(Library::Id::Delta6);
		Check("delta6: crashing, not recruited", !foot.CanBeRecruited(&house));
		foot.IsCrashing = false;
		foot.IsSinking = true;
		Check("delta6: sinking, not recruited", !foot.CanBeRecruited(&house));
		foot.IsSinking = false;
		Library::Clear();
		foot.InLimbo = true;
		Check("not in limbo", !foot.CanBeRecruited(&house));
		foot.InLimbo = false;
		TeamClass * const team = reinterpret_cast<TeamClass *>(&house); // any non-null pointer; never read
		foot.Team = team;
		Check("not while in a team", !foot.CanBeRecruited(&house));
		foot.Team = nullptr;
		foot.CurrentMission = Mission::Attack;
		Check("not on a mission that keeps its objects", !foot.CanBeRecruited(&house));
		foot.CurrentMission = Mission::Guard;
		foot.RecruitableA = false;
		Check("not when the object is not recruitable", !foot.CanBeRecruited(&house));

		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = savedGuard;
		MissionControlClass::Array[static_cast<int>(Mission::Attack)].Recruitable = savedAttack;
	}

	// AircraftClass::NextMission
	{
		FakeAircraft aircraft;
		aircraft.CurrentMission = Mission::Guard;
		aircraft.QueuedMission = Mission::Move;
		aircraft.IsLocked = true;
		Check("NextMission starts the queued mission", aircraft.AircraftClass::NextMission() && aircraft.CurrentMission == Mission::Move);
		Check("NextMission drops the lock", !aircraft.IsLocked);
		aircraft.IsLocked = true;
		Check("NextMission with nothing queued", !aircraft.AircraftClass::NextMission() && !aircraft.IsLocked);
		aircraft.CurrentMission = Mission::SpyplaneApproach;
		aircraft.QueuedMission = Mission::SpyplaneOverfly;
		aircraft.IsLocked = true;
		Check("a spy plane's approach keeps the lock", aircraft.AircraftClass::NextMission() && aircraft.IsLocked);
		Check("and goes on to the queued mission", aircraft.CurrentMission == Mission::SpyplaneOverfly);
	}

	// AircraftClass::ReadyToNextMission
	{
		FakeAircraft aircraft;
		aircraft.CurrentMission = Mission::Guard;
		Check("not ready while the flag at +0x6D4 is clear", !aircraft.AircraftClass::ReadyToNextMission());
		aircraft.IsCarryallNotLanding = true;
		Check("ready with the flag set", aircraft.AircraftClass::ReadyToNextMission());
		aircraft.CurrentMission = Mission::Sticky;
		Check("never during Sticky", !aircraft.AircraftClass::ReadyToNextMission());
		aircraft.CurrentMission = Mission::Rescue;
		Check("never during Rescue", !aircraft.AircraftClass::ReadyToNextMission());
		aircraft.CurrentMission = Mission::Guard;
		aircraft.IsLocked = true;
		Check("not while locked", !aircraft.AircraftClass::ReadyToNextMission());
		aircraft.CurrentMission = Mission::SpyplaneApproach;
		Check("locked on a spy plane's approach: the flag answers", aircraft.AircraftClass::ReadyToNextMission());
		aircraft.IsCarryallNotLanding = false;
		Check("locked on a spy plane's approach, flag clear", !aircraft.AircraftClass::ReadyToNextMission());
	}

	// AircraftClass::Scatter
	{
		bool const savedGuard = MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter;
		bool const savedAttack = MissionControlClass::Array[static_cast<int>(Mission::Attack)].Scatter;
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = true;
		MissionControlClass::Array[static_cast<int>(Mission::Attack)].Scatter = false;

		Idler aircraft;
		CoordStruct const from{1, 2, 3};
		aircraft.CurrentMission = Mission::Attack;
		aircraft.AircraftClass::Scatter(from, true, true);
		Check("no scatter on a mission that forbids it", aircraft.Idles == 0);
		aircraft.CurrentMission = Mission::Guard;
		aircraft.AircraftClass::Scatter(from, false, false);
		Check("scatter sends the aircraft idle once", aircraft.Idles == 1);
		Check("with the arguments (false, true)", !aircraft.Initial && aircraft.Unused);

		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = savedGuard;
		MissionControlClass::Array[static_cast<int>(Mission::Attack)].Scatter = savedAttack;
	}

	// AircraftClass::TurretFacing, GetRealFacing, DecreaseAmmo, IsNotWarpingIn
	{
		FakeAircraft aircraft;
		aircraft.PrimaryFacing.DesiredFacing.Raw = 0x1000;
		aircraft.SecondaryFacing.DesiredFacing.Raw = 0x4000;
		DirStruct turret{};
		DirStruct real{};
		Check("TurretFacing answers its buffer", aircraft.AircraftClass::TurretFacing(&turret) == &turret);
		Check("TurretFacing is the secondary facing", turret.Raw == 0x4000);
		Check("GetRealFacing answers its buffer", aircraft.AircraftClass::GetRealFacing(&real) == &real);
		Check("GetRealFacing is the secondary facing", real.Raw == 0x4000);

		aircraft.Ammo = 5;
		aircraft.AircraftClass::DecreaseAmmo();
		Check("DecreaseAmmo takes nothing from an aircraft", aircraft.Ammo == 5);

		Check("IsNotWarpingIn: the flag at +0x6D5, clear", !aircraft.AircraftClass::IsNotWarpingIn());
		aircraft.IsReturningFromAttackRun = true;
		Check("IsNotWarpingIn: the flag at +0x6D5, set", aircraft.AircraftClass::IsNotWarpingIn());
	}

	Unsorted::LevelHeight = savedLevelHeight;
	RulesClass::Instance = savedRules;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
