// VERIFIES 0x7441B0
// VERIFIES 0x740DF0
// VERIFIES 0x740E20
// VERIFIES 0x740E60
// VERIFIES 0x7438F0
// VERIFIES 0x746CB0
// VERIFIES 0x746CC0
// VERIFIES 0x7473C0
// VERIFIES 0x7473D0
// VERIFIES 0x70F6E0
// UnitClass's occupation bit, flag, door and crush helpers, the waypoint
// thunks of UnitClass and UnitTypeClass, and TechnoClass::UpdateThreatInCell.
// Expected values by hand from the pseudocode and the disassembly; the
// crush distance's boundary is asked from Math::sqrt (the executable's
// table-driven root), not assumed.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A techno whose disguise and threat answers the test sets.
class Probe : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	bool IsDisguisedAs(HouseClass * house) const override
	{
		LastDisguiseAsked = house;
		return Disguised;
	}
	int GetThreatValue() const override
	{
		++ThreatAsked;
		ThreatFieldWhenAsked = ThreatPosed;
		return ThreatAnswer;
	}
	bool Disguised = false;
	mutable HouseClass * LastDisguiseAsked = nullptr;
	int ThreatAnswer = 0;
	mutable int ThreatAsked = 0;
	mutable unsigned ThreatFieldWhenAsked = 12345;
};

} // namespace

int main()
{
	int const savedMode = SessionClass::Instance.GameMode;
	int const savedFrame = Unsorted::CurrentFrame;
	RulesClass * const savedRules = RulesClass::Instance;
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;

	auto rulesPtr = std::make_unique<RulesClass>();
	RulesClass & rules = *rulesPtr;
	RulesClass::Instance = &rules;

	// A strip of flat cells at level 0, eight rows of the 512-wide layout.
	std::vector<CellClass> storage(512 * 8);
	std::vector<CellClass *> cells(storage.size());
	for (std::size_t i = 0; i < storage.size(); ++i) {
		storage[i].MapCoords = CellStruct{static_cast<short>(i % 512), static_cast<short>(i / 512)};
		cells[i] = &storage[i];
	}
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	auto at = [&](int x, int y) -> CellClass & { return storage[static_cast<std::size_t>(y * 512 + x)]; };

	static HouseClass own;
	static HouseClass enemy;
	own.ArrayIndex = 0;
	enemy.ArrayIndex = 1;

	// MarkAllOccupationBits: bit 0x20 of the cell under the coordinates;
	// the bridge's set only for a bridge head (0x100) at bridge height
	// (4 levels of 104 leptons above the ground).
	{
		FakeUnit tank;
		CellClass & cell = at(3, 2);
		Check("BridgeHeight is four levels", Unsorted::BridgeHeight == 416);
		tank.MarkAllOccupationBits(CoordStruct{3 * 256 + 128, 2 * 256 + 128, 0});
		Check("on the ground: the ground's bit", cell.OccupationFlags == 0x20u && cell.AltOccupationFlags == 0);
		cell.OccupationFlags = 0;
		tank.MarkAllOccupationBits(CoordStruct{3 * 256 + 10, 2 * 256 + 250, 416});
		Check("at bridge height without a bridge head: still the ground's", cell.OccupationFlags == 0x20u && cell.AltOccupationFlags == 0);
		cell.OccupationFlags = 0x03u;
		cell.AltOccupationFlags = 0x40u;
		cell.Flags |= 0x100u;
		tank.MarkAllOccupationBits(CoordStruct{3 * 256 + 128, 2 * 256 + 128, 416});
		Check("on a bridge head at bridge height: the bridge's bit only", cell.OccupationFlags == 0x03u && cell.AltOccupationFlags == 0x60u);
		tank.MarkAllOccupationBits(CoordStruct{3 * 256 + 128, 2 * 256 + 128, 415});
		Check("one lepton under bridge height: the ground's", cell.OccupationFlags == 0x23u && cell.AltOccupationFlags == 0x60u);
		Check("no other cell is touched", at(2, 2).OccupationFlags == 0 && at(4, 2).OccupationFlags == 0 && at(3, 1).OccupationFlags == 0
			&& at(3, 3).OccupationFlags == 0);
		cell.Flags &= ~0x100u;
		cell.OccupationFlags = 0;
		cell.AltOccupationFlags = 0;
	}

	// FlagAttach and FlagRemove.
	{
		FakeUnit tank;
		Check("a new unit carries no flag", tank.FlagHouseIndex == -1);
		Check("no flag to attach", !tank.FlagAttach(-1) && tank.FlagHouseIndex == -1 && tank.Marks == 0);
		Check("no flag to remove", !tank.FlagRemove() && tank.Marks == 0);
		Check("attached", tank.FlagAttach(3) && tank.FlagHouseIndex == 3);
		Check("and redrawn", tank.Marks == 1 && tank.LastMark == MarkType::Change);
		Check("a second flag is refused", !tank.FlagAttach(4) && tank.FlagHouseIndex == 3 && tank.Marks == 1);
		tank.LastMark = MarkType::Up;
		Check("removed", tank.FlagRemove() && tank.FlagHouseIndex == -1);
		Check("and redrawn again", tank.Marks == 2 && tank.LastMark == MarkType::Change);
		Check("house 0's flag is a flag", tank.FlagAttach(0) && tank.FlagHouseIndex == 0 && tank.Marks == 3);
	}

	// APCCloseDoor: the unload timer heads for state 10 over the type's
	// DeployTime (0.5 * 900 = 450 frames).
	{
		UnitTypeClass type;
		type.DeployTime = 0.5;
		FakeUnit tank;
		tank.Type = &type;
		Unsorted::CurrentFrame = 100;
		tank.APCCloseDoor();
		Check("a door at rest stays at rest", tank.UnloadTimer.AreStates00());
		tank.UnloadTimer.StartTimer11(0.25);
		Check("opened", tank.UnloadTimer.AreStates11());
		Unsorted::CurrentFrame = 130;
		tank.APCCloseDoor();
		Check("closing", tank.UnloadTimer.AreStates10());
		Check("over DeployTime", tank.UnloadTimer.ActionTimer.StartTime == 130 && tank.UnloadTimer.ActionTimer.TimeLeft == 450
			&& tank.UnloadTimer.Rate2 == 450);
	}

	// ShouldCrashIt.
	{
		SessionClass::Instance.GameMode = 3; // not a campaign: IsHumanPlayer alone decides
		UnitTypeClass tankType;
		FakeUnit tank;
		tank.Type = &tankType;
		tank.Owner = &own;
		tank.Location = CoordStruct{1000, 1000, 0};

		UnitTypeClass victimType;
		victimType.Crushable = true;
		Probe victim(AbstractType::Infantry);
		victim.TypePtr = &victimType;
		victim.Owner = &enemy;
		victim.Location = CoordStruct{1300, 1400, 0};

		// The reach asked from the executable's root: 300/400/0 apart.
		int const distance = FPU::Ftol(Math::sqrt(300.0 * 300.0 + 400.0 * 400.0));
		Check("the distance is about 500", distance >= 499 && distance <= 500);
		rules.Crush = distance;
		rules.AutoCrush = 2;
		rules.PlayerAutoCrush = false;
		own.IsHumanPlayer = false;
		own.AIDifficulty = 0;
		own.IQLevel2 = 2;

		Check("not a crusher", !tank.ShouldCrashIt(&victim));
		tankType.Crusher = true;
		Check("a crusher, a crushable enemy in reach, a clever computer", tank.ShouldCrashIt(&victim));
		Check("the disguise is asked about the unit's owner", victim.LastDisguiseAsked == &own);
		Check("nothing to crush", !tank.ShouldCrashIt(nullptr));

		tankType.Crusher = false;
		tank.Veterancy.SetVeteran(true);
		Check("a veteran without the ability", !tank.ShouldCrashIt(&victim));
		tankType.VeteranAbilities.Flags[0x11] = true;
		Check("a veteran with ability 17", tank.ShouldCrashIt(&victim));
		tankType.VeteranAbilities.Flags[0x11] = false;
		tank.Veterancy.SetVeteran(false);
		tankType.Crusher = true;

		victimType.Crushable = false;
		Check("not crushable", !tank.ShouldCrashIt(&victim));
		victimType.Crushable = true;

		rules.Crush = distance - 1;
		Check("one lepton out of reach", !tank.ShouldCrashIt(&victim));
		rules.Crush = distance;
		victim.Location.Z = 200;
		Check("the height counts", !tank.ShouldCrashIt(&victim));
		victim.Location.Z = 0;

		own.IQLevel2 = 1;
		Check("a computer under the AutoCrush level", !tank.ShouldCrashIt(&victim));
		own.IsHumanPlayer = true;
		Check("a human's unit does not do it unasked", !tank.ShouldCrashIt(&victim));
		rules.PlayerAutoCrush = true;
		Check("PlayerAutoCrush: it does, whatever the IQ", tank.ShouldCrashIt(&victim));
		rules.PlayerAutoCrush = false;
		tankType.AutoCrush = true;
		Check("the type's AutoCrush: it does", tank.ShouldCrashIt(&victim));
		own.AIDifficulty = 2;
		Check("never for a house at difficulty 2", !tank.ShouldCrashIt(&victim));
		own.AIDifficulty = 1;
		Check("difficulty 1 is fine", tank.ShouldCrashIt(&victim));
		own.AIDifficulty = 0;

		victim.Disguised = true;
		Check("not what looks like one of its own", !tank.ShouldCrashIt(&victim));
		victim.Disguised = false;
		own.IsHumanPlayer = false;
		own.IQLevel2 = 0;
	}

	// The waypoint thunks: UnitClass's slots 303 and 304 answer through the
	// type, UnitTypeClass's slots 40 and 41 are TechnoTypeClass's bodies.
	{
		UnitTypeClass type;
		WeaponTypeClass weapon;
		FakeUnit tank;
		tank.Type = &type;
		TechnoClass & asTechno = tank;
		TechnoTypeClass & asType = type;
		Check("a unit type can use waypoints", asType.CanUseWaypoint());
		Check("so can the unit", asTechno.CanUseWaypoint());
		Check("unarmed: no attack move (type)", !asType.CanAttackMove());
		Check("unarmed: no attack move (unit)", !asTechno.CanAttackOnTheMove());
		type.Weapon[0].WeaponType = &weapon;
		Check("armed (type)", asType.CanAttackMove());
		Check("armed (unit)", asTechno.CanAttackOnTheMove());
		type.PreventAttackMove = true;
		Check("PreventAttackMove (type)", !asType.CanAttackMove());
		Check("PreventAttackMove (unit)", !asTechno.CanAttackOnTheMove());
	}

	// UpdateThreatInCell: the recorded amount out, the field zeroed, slot
	// 176 asked, the answer recorded and put in. Cell (8, 12) is block
	// [4][3] of the 130-wide threat map (0x83 + 8/4 + (12/4) * 0x82).
	{
		HouseClass * houses[2] = {&own, &enemy};
		HouseClass ** const savedHouses = HouseClass::ArrayItems;
		int const savedHouseCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 2;

		CellClass cell;
		cell.MapCoords = CellStruct{8, 12};
		Probe probe(AbstractType::Unit);
		probe.Owner = &own;
		probe.ThreatPosed = 100;
		cell.UpdateThreat(0, 100);
		Check("the enemy knows 100 there", enemy.ThreatPosedEstimates[4][3] == 100);

		probe.ThreatAnswer = 40;
		probe.UpdateThreatInCell(nullptr);
		Check("no cell: nothing", probe.ThreatAsked == 0 && probe.ThreatPosed == 100 && enemy.ThreatPosedEstimates[4][3] == 100);
		probe.UpdateThreatInCell(&cell);
		Check("slot 176 asked once, the field zeroed first", probe.ThreatAsked == 1 && probe.ThreatFieldWhenAsked == 0);
		Check("the new amount recorded", probe.ThreatPosed == 40);
		Check("the old amount out and the new in", enemy.ThreatPosedEstimates[4][3] == 40 && enemy.ThreatPosedEstimates[4][2] == 20
			&& enemy.ThreatPosedEstimates[3][2] == 10);
		Check("the owner's own map is not told", own.ThreatPosedEstimates[4][3] == 0);
		probe.ThreatAnswer = 0;
		probe.UpdateThreatInCell(&cell);
		Check("no threat any more", probe.ThreatPosed == 0 && enemy.ThreatPosedEstimates[4][3] == 0 && enemy.ThreatPosedEstimates[4][2] == 0
			&& enemy.ThreatPosedEstimates[3][2] == 0);

		HouseClass::ArrayItems = savedHouses;
		HouseClass::ArrayCount = savedHouseCount;
	}

	MapClass::Instance.Cells.Items = savedCells;
	MapClass::Instance.Cells.Capacity = savedCapacity;
	RulesClass::Instance = savedRules;
	Unsorted::CurrentFrame = savedFrame;
	SessionClass::Instance.GameMode = savedMode;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
