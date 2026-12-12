// VERIFIES 0x6F6CA0 (TechnoClass::Unlimbo)
// VERIFIES 0x70AF50 (TechnoClass::UpdateSight)
// VERIFIES 0x70B1D0 (TechnoClass::vt_entry_48C)
// VERIFIES 0x70DCF0 (TechnoClass::GetCurrentTurretNumber)
// VERIFIES 0x70DCE0 (TechnoClass::HasCurrentTurretNumber)
// VERIFIES 0x70DDC0 (TechnoClass::GetCurrentGattlingStage)
// VERIFIES 0x70DDF0 (TechnoClass::GetGattlingValue)
// VERIFIES 0x70DD20 (TechnoClass::GetMultiTurretWeaponNumber)
// VERIFIES 0x70FEB0 (TechnoClass::IsDraining)
// VERIFIES 0x70DC50 (TechnoClass::HasTurretTooltips)
// VERIFIES 0x70DE40 (TechnoClass::DecreaseGattlingValue)
// VERIFIES 0x70E240 (TechnoClass::IsWeaponSlotFilled)
// VERIFIES 0x70F670 (TechnoClass::AddThreatToCell)
// VERIFIES 0x70F6A0 (TechnoClass::RemoveThreatFromCell)
// VERIFIES 0x710600 (TechnoClass::IsInorganicVehicle)
// VERIFIES 0x710630 (TechnoClass::IsOrganic)
// VERIFIES 0x70D7A0 (TechnoClass::StopDamageSmokeWhenHealthy)
// VERIFIES 0x710550 (TechnoClass::SetTargetForPassengers)
// VERIFIES 0x710470 (TechnoClass::EnteredOpenTopped)
// VERIFIES 0x7104C0 (TechnoClass::MarkPassengersAsExited)
// VERIFIES 0x7104F0 (TechnoClass::UpdatePassengerCoords)
// VERIFIES 0x74FF50 (VeterancyStruct::Add)
// VERIFIES 0x750030 (VeterancyStruct::GetRemainingLevel)
// VERIFIES 0x74FFF0 (VeterancyStruct::IsNegative)
// VERIFIES 0x74FFC0 (VeterancyStruct::IsRookie)
// VERIFIES 0x750080 (VeterancyStruct::Reset)
// VERIFIES 0x750060 (VeterancyStruct::SetRookie)
// VERIFIES 0x7500D0 (VeterancyStruct::GetPercent)
// VERIFIES 0x7500E0 (VeterancyStruct::SetPercent)
// TechnoClass: slot 54 with the two sight slots, the small accessors and
// the passenger helpers; VeterancyStruct. Expected values are worked out
// by hand from the pseudocode and the disassembly.
#include "fakes.h"
#include "w13a_lastingrules.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "techno/veterancystruct.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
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

void CheckIs(char const * what, int got, int expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %d, expected %d\n", what, got, expected);
		++failures;
	}
}

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(16)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

// A particle system that only counts being told to go.
class Smoke : public ParticleSystemClass
{
public:
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	// ObjectClass slot 91 is pure (no body is converted yet).
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
	void UnInit() override { ++Gone; }
	int Gone = 0;
};

void TestVeterancy()
{
	RulesClass * const savedRules = RulesClass::Instance;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.VeteranRatio = 3.0;
	rules.VeteranCap = 2.0;

	VeterancyStruct v{0.25f};
	// 600 / (100 * 3.0) = 2.0, plus 0.25 = 2.25, held to the cap 2.0.
	v.Add(100, 600);
	Check("add: held to the cap", v.Veterancy == 2.0f);
	// 150 / (100 * 3.0) = 0.5, plus 0.25.
	v.Veterancy = 0.25f;
	v.Add(100, 150);
	Check("add: half a rank", v.Veterancy == 0.75f);
	// Exactly the cap: the cap is not above the sum, so the cap is stored.
	v.Veterancy = 1.5f;
	v.Add(100, 150);
	Check("add: exactly the cap", v.Veterancy == 2.0f);
	// A cost of 0 divides by zero: infinity, held to the cap.
	v.Veterancy = 0.0f;
	v.Add(0, 10);
	Check("add: an owner cost of 0", v.Veterancy == 2.0f);
	// Nothing killed: nothing added.
	v.Veterancy = 0.5f;
	v.Add(100, 0);
	Check("add: a victim cost of 0", v.Veterancy == 0.5f);

	v.Veterancy = 2.0f;
	CheckIs("remaining: elite", v.GetRemainingLevel(), 0);
	v.Veterancy = 1.0f;
	CheckIs("remaining: veteran", v.GetRemainingLevel(), 1);
	v.Veterancy = 1.99f;
	CheckIs("remaining: almost elite", v.GetRemainingLevel(), 1);
	v.Veterancy = 0.99f;
	CheckIs("remaining: rookie", v.GetRemainingLevel(), 2);
	v.Veterancy = -0.25f;
	CheckIs("remaining: negative", v.GetRemainingLevel(), 2);

	Check("negative: -0.25", v.IsNegative() && !v.IsRookie());
	v.Veterancy = 0.0f;
	Check("negative: 0 is a rookie", !v.IsNegative() && v.IsRookie());
	v.Veterancy = 0.99f;
	Check("rookie: below 1", v.IsRookie());
	v.Veterancy = 1.0f;
	Check("rookie: 1 is none", !v.IsRookie() && !v.IsNegative());

	v.Veterancy = 1.5f;
	v.Reset();
	Check("reset", v.Veterancy == 0.0f);
	v.SetRookie(true);
	Check("set rookie: -0.25", v.Veterancy == -0.25f);
	v.SetRookie(false);
	Check("set rookie: not really", v.Veterancy == 0.0f);

	// Hundredths: 1.5 is 150; 0.999 (the float just below) is 99.
	v.Veterancy = 1.5f;
	CheckIs("percent: 1.5", v.GetPercent(), 150);
	v.Veterancy = 0.999f;
	CheckIs("percent: truncated", v.GetPercent(), 99);
	v.Veterancy = -0.25f;
	CheckIs("percent: negative", v.GetPercent(), -25);
	v.SetPercent(150);
	Check("set percent: 150", v.Veterancy == 1.5f);
	v.SetPercent(0);
	Check("set percent: 0", v.Veterancy == 0.0f);
	// 25 * 0.01 chopped is just below 0.25 as a double and rounds down to
	// the float below 0.25 (0.01 is not exact).
	v.SetPercent(200);
	Check("set percent: 200", v.Veterancy == 2.0f);

	RulesClass::Instance = savedRules;
}

void TestAccessors()
{
	static PlainTechnoType type;
	FakeTechno techno;
	techno.TypePtr = &type;

	techno.CurrentTurretNumber = 3;
	CheckIs("turret number", techno.GetCurrentTurretNumber(), 3);
	Check("turret number: one", techno.HasCurrentTurretNumber());
	techno.CurrentTurretNumber = -1;
	Check("turret number: none", !techno.HasCurrentTurretNumber());
	techno.CurrentTurretNumber = 0;
	Check("turret number: 0 is one", techno.HasCurrentTurretNumber());

	techno.CurrentGattlingStage = 4;
	techno.GattlingValue = 90;
	CheckIs("gattling stage", techno.GetCurrentGattlingStage(), 4);
	CheckIs("gattling value", techno.GetGattlingValue(), 90);
	techno.DecreaseGattlingValue(30);
	CheckIs("gattling: less 30", techno.GattlingValue, 60);
	techno.DecreaseGattlingValue(61);
	CheckIs("gattling: below zero is zero", techno.GattlingValue, 0);
	techno.GattlingValue = 60;
	techno.DecreaseGattlingValue(0);
	CheckIs("gattling: an amount of 0 clears it", techno.GattlingValue, 0);
	techno.GattlingValue = 60;
	techno.DecreaseGattlingValue(60);
	CheckIs("gattling: down to exactly zero", techno.GattlingValue, 0);
	techno.GattlingValue = 10;
	techno.DecreaseGattlingValue(-5);
	CheckIs("gattling: a negative amount adds", techno.GattlingValue, 15);

	techno.CurrentWeaponNumber = 2;
	type.TurretCount = 0;
	type.IsGattling = false;
	bool const multi = type.HasMultipleTurrets();
	CheckIs("weapon number: as the type says", techno.GetMultiTurretWeaponNumber(), multi ? 2 : 0);
	type.TurretCount = 3;
	Check("weapon number: a multi-turret type", type.HasMultipleTurrets() && techno.GetMultiTurretWeaponNumber() == 2);
	type.TurretCount = 0;
	Check("weapon number: a plain type", !type.HasMultipleTurrets() && techno.GetMultiTurretWeaponNumber() == 0);

	FakeTechno other;
	Check("draining: nothing", !techno.IsDraining());
	techno.DrainTarget = &other;
	Check("draining: something", techno.IsDraining());
	techno.DrainTarget = nullptr;

	type.HasTurretTooltips = false;
	Check("turret tooltips: off", !techno.HasTurretTooltips());
	type.HasTurretTooltips = true;
	Check("turret tooltips: on", techno.HasTurretTooltips());
	type.HasTurretTooltips = false;

	static WeaponTypeClass gun;
	WeaponStruct slot{};
	Check("weapon slot: null", !TechnoClass::IsWeaponSlotFilled(nullptr));
	Check("weapon slot: empty", !TechnoClass::IsWeaponSlotFilled(&slot));
	slot.WeaponType = &gun;
	Check("weapon slot: filled", TechnoClass::IsWeaponSlotFilled(&slot));

	// Organic: an infantry always, a vehicle by its type, nothing else.
	FakeTechno unit(AbstractType::Unit);
	FakeTechno soldier(AbstractType::Infantry);
	FakeTechno building(AbstractType::Building);
	unit.TypePtr = &type;
	soldier.TypePtr = &type;
	building.TypePtr = &type;
	type.Organic = false;
	Check("organic: a plain vehicle", unit.IsInorganicVehicle() && !unit.IsOrganic());
	Check("organic: an infantry", !soldier.IsInorganicVehicle() && soldier.IsOrganic());
	Check("organic: a building", !building.IsInorganicVehicle() && !building.IsOrganic());
	type.Organic = true;
	Check("organic: an organic vehicle", !unit.IsInorganicVehicle() && unit.IsOrganic());
	Check("organic: a building of an organic type", !building.IsInorganicVehicle() && !building.IsOrganic());
	type.Organic = false;
}

void TestThreatAndSmoke()
{
	RulesClass * const savedRules = RulesClass::Instance;
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static PlainTechnoType type;
	static HouseClass house;
	static HouseClass * houses[1] = {&house};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	house.ArrayIndex = 0;
	FakeTechno techno;
	techno.TypePtr = &type;
	techno.Owner = &house;
	type.ThreatPosed = 12;

	CellClass cell;
	// The cell's threat goes to the map's zone threat when a map is there;
	// what is pinned here is the object's own record and the null guard.
	techno.ThreatPosed = 0;
	techno.AddThreatToCell(nullptr);
	CheckIs("threat: a null cell records nothing", static_cast<int>(techno.ThreatPosed), 0);
	techno.RemoveThreatFromCell(nullptr);
	techno.ThreatPosed = 7;
	techno.RemoveThreatFromCell(nullptr);
	CheckIs("threat: a null cell forgets nothing", static_cast<int>(techno.ThreatPosed), 7);
	{
		Board board;
		RectangleStruct const savedMap = MapClass::Instance.MapRect;
		MapClass::Instance.MapRect = RectangleStruct(0, 0, 0, 0);
		techno.AddThreatToCell(&cell);
		CheckIs("threat: the type's threat is recorded", static_cast<int>(techno.ThreatPosed), 12);
		techno.RemoveThreatFromCell(&cell);
		CheckIs("threat: and forgotten", static_cast<int>(techno.ThreatPosed), 0);
		MapClass::Instance.MapRect = savedMap;
	}

	// The damage smoke goes when the object is above ConditionYellow or
	// deep under the ground.
	Smoke smoke;
	techno.DamageParticleSystem = &smoke;
	type.Strength = 100;
	rules.ConditionYellow = 0.5;
	techno.Health = 50;
	techno.Height = 0;
	techno.StopDamageSmokeWhenHealthy();
	CheckIs("smoke: at the yellow line it stays", smoke.Gone, 0);
	techno.Health = 51;
	techno.StopDamageSmokeWhenHealthy();
	CheckIs("smoke: above it, it goes", smoke.Gone, 1);
	techno.Health = 20;
	techno.Height = -10;
	techno.StopDamageSmokeWhenHealthy();
	CheckIs("smoke: 10 under the ground it stays", smoke.Gone, 1);
	techno.Height = -11;
	techno.StopDamageSmokeWhenHealthy();
	CheckIs("smoke: 11 under the ground it goes", smoke.Gone, 2);
	techno.DamageParticleSystem = nullptr;
	techno.StopDamageSmokeWhenHealthy();
	CheckIs("smoke: none to tell", smoke.Gone, 2);

	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	RulesClass::Instance = savedRules;
}

void TestPassengers()
{
	FakeTechno transport;
	FakeFoot first;
	FakeFoot second;
	FakeObject cargo;     // not a FootClass: the chain ends before it
	FakeFoot beyond;
	first.NextObject = &second;
	second.NextObject = &cargo;
	cargo.NextObject = &beyond;
	FakeTechno target;

	// No passengers: nothing.
	transport.SetTargetForPassengers(&target);
	transport.MarkPassengersAsExited();
	transport.UpdatePassengerCoords();
	Check("passengers: none", first.TargetsSet == 0);

	transport.Passengers.FirstPassenger = &first;
	transport.SetTargetForPassengers(&target);
	Check("passengers: the foot chain gets the target", first.TargetsSet == 1 && first.LastTargetSet == &target
		&& second.TargetsSet == 1 && second.LastTargetSet == &target);
	Check("passengers: nothing past a non-foot", beyond.TargetsSet == 0);

	first.InOpenToppedTransport = true;
	second.InOpenToppedTransport = true;
	cargo.InOpenToppedTransport = true;
	beyond.InOpenToppedTransport = true;
	transport.MarkPassengersAsExited();
	Check("passengers: marked as exited", !first.InOpenToppedTransport && !second.InOpenToppedTransport);
	Check("passengers: the chain's end is left alone", cargo.InOpenToppedTransport && beyond.InOpenToppedTransport);

	transport.Location = CoordStruct{700, 800, 90};
	transport.UpdatePassengerCoords();
	Check("passengers: moved along", first.Location.X == 700 && first.Location.Y == 800 && first.Location.Z == 90
		&& second.Location.X == 700 && second.Location.Z == 90);
	Check("passengers: not the rest", cargo.Location.X != 700 && beyond.Location.X != 700);

	// A single passenger.
	second.NextObject = nullptr;
	first.NextObject = nullptr;
	first.TargetsSet = 0;
	transport.SetTargetForPassengers(nullptr);
	Check("passengers: one", first.TargetsSet == 1 && first.LastTargetSet == nullptr);
	transport.Passengers.FirstPassenger = nullptr;
	cargo.NextObject = nullptr;

	// Entering an open-topped transport.
	int const logic = LogicClass::Instance.Count;
	FakeFoot rider;
	rider.CurrentMission = Mission::Move;
	transport.EnteredOpenTopped(nullptr);
	Check("open topped: null", LogicClass::Instance.Count == logic);
	transport.EnteredOpenTopped(&rider);
	Check("open topped: flagged and guarding", rider.InOpenToppedTransport && rider.CurrentMission == Mission::Guard
		&& rider.TargetsSet == 1);
	Check("open topped: in the logic layer", LogicClass::Instance.Count == logic + 1
		&& LogicClass::Instance.Items[logic] == &rider);
	LogicClass::Instance.RemoveItem(logic);
}

// A techno that goes on the map without the map's help.
struct Lander : FakeTechno
{
	using FakeTechno::FakeTechno;
	bool Mark(MarkType) override { return true; }
	Layer InWhichLayer() const override { return Layer::None; }
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return 0; }
	CellClass * GetCell() const override { return Cell; }
	CellClass * Cell = nullptr;
};

void TestUnlimboAndSight()
{
	Board board;
	bool const savedActive = Game::IsActive;
	int const savedInit = Unsorted::ScenarioInit;
	RulesClass * const savedRules = RulesClass::Instance;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	RectangleStruct const savedMap = MapClass::Instance.MapRect;
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	static RulesClass rules;
	static TacticalClass tactical;
	RulesClass::Instance = &rules;
	TacticalClass::Instance = &tactical;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	// Usable cells: 24 < x + y <= 66, x - y < 24, y - x < 16.
	MapClass::Instance.MapRect = RectangleStruct(0, 0, 20, 20);
	MapClass::Instance.VisibleRect = RectangleStruct(2, 2, 20, 20);
	rules.LeptonsPerSightIncrease = 100;
	rules.VeteranSight = 0.0;

	static PlainTechnoType type;
	static HouseTypeClass country;
	static HouseClass house;
	static HouseClass * houses[1] = {&house};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	house.ArrayIndex = 0;
	house.Type = &country;
	type.Sight = 0;
	type.BombSight = 0;
	type.FireAngle = 0x120; // only the low byte 0x20 counts
	type.ThreatPosed = 0;

	RadarClass::Instance.RadarSizeFactor = 0.5f;
	RadarClass::Instance.unknown_1490 = 0;
	RadarClass::Instance.unknown_1498 = 0;
	RadarClass::Instance.unknown_rect_149C = RectangleStruct(0, 0, 100, 100);

	// Refused by ObjectClass (the zero position): nothing happens.
	{
		Lander techno;
		techno.TypePtr = &type;
		techno.Owner = &house;
		Check("unlimbo: refused", !techno.TechnoClass::Unlimbo(CoordStruct{0, 0, 0}, DirType::East)
			&& techno.InLimbo && techno.EnterIdles == 0 && !techno.IsInPlayfield);
	}
	// A dead object is placed and its playfield flag set, nothing more.
	{
		Lander techno;
		techno.TypePtr = &type;
		techno.Owner = &house;
		techno.IsAlive = false;
		CoordStruct const where{20 * 256 + 128, 20 * 256 + 128, 0};
		Check("unlimbo: a dead object", techno.TechnoClass::Unlimbo(where, DirType::East) && !techno.InLimbo
			&& techno.IsInPlayfield && techno.EnterIdles == 0);
		techno.InLimbo = true;
	}
	// The whole of it, inside the usable area, 250 leptons up.
	{
		Lander techno;
		techno.TypePtr = &type;
		techno.Owner = &house;
		techno.DiscoveredByCurrentPlayer = true;
		techno.IsTurretRotateSoundPlaying = 0;
		techno.TurretIsRotating = 1;
		CoordStruct const where{20 * 256 + 128, 20 * 256 + 128, 250};
		Check("unlimbo: placed", techno.TechnoClass::Unlimbo(where, DirType::East));
		Check("unlimbo: in the playfield", techno.IsInPlayfield && techno.DiscoveredByCurrentPlayer);
		// East is 64: the body faces 0x4000; the barrel is put at 0x4000
		// and asked to turn to 0x4000 - 0x2000.
		Check("unlimbo: the body faces east", techno.PrimaryFacing.DesiredFacing.Raw == 0x4000);
		Check("unlimbo: the barrel", techno.BarrelFacing.DesiredFacing.Raw == 0x2000);
		Check("unlimbo: the turret sound flags", techno.IsTurretRotateSoundPlaying == 1 && techno.TurretIsRotating == 0);
		Check("unlimbo: idle mode entered", techno.EnterIdles == 1 && techno.LastEnterIdleInitial
			&& techno.LastEnterIdleUnused && !techno.UnlimboingInfantry);
		// 250 / 100 = 2, times 10.
		CheckIs("unlimbo: the sight increase", techno.SightIncrease, 20);
		// Radar: column (0 - 5248 + 5248) * 0.5 / 256 = 0, row
		// (5248 + 5248) * 0.5 / 256 = 20.5 -> 20.
		Check("unlimbo: the radar position", techno.RadarPosition.X == 0 && techno.RadarPosition.Y == 20);
		techno.InLimbo = true;
	}
	// Outside the usable area: not in the playfield, no longer discovered;
	// an infantry is flagged around the idle call.
	{
		struct Soldier : Lander
		{
			using Lander::Lander;
			bool EnterIdleMode(bool initial, bool unused) override
			{
				FlagDuringIdle = UnlimboingInfantry;
				return Lander::EnterIdleMode(initial, unused);
			}
			bool FlagDuringIdle = false;
		};
		Soldier techno(AbstractType::Infantry);
		techno.TypePtr = &type;
		techno.Owner = &house;
		techno.DiscoveredByCurrentPlayer = true;
		CoordStruct const where{1 * 256 + 128, 1 * 256 + 128, 0};
		Check("unlimbo: off the playfield", techno.TechnoClass::Unlimbo(where, DirType::North)
			&& !techno.IsInPlayfield && !techno.DiscoveredByCurrentPlayer);
		Check("unlimbo: the infantry flag is set only during the call", techno.FlagDuringIdle
			&& !techno.UnlimboingInfantry);
		Check("unlimbo: north", techno.PrimaryFacing.DesiredFacing.Raw == 0);
		techno.InLimbo = true;
	}

	// UpdateSight by itself.
	{
		Lander techno;
		techno.TypePtr = &type;
		techno.Owner = &house;
		techno.Location = CoordStruct{20 * 256, 20 * 256, 250};
		type.Sight = 6;
		techno.IsInPlayfield = false;
		techno.UpdateSight(false, false, false, nullptr, 0);
		Check("sight: outside the playfield nothing", !techno.unknown_bool_250 && techno.LastSightRange == 0);
		techno.IsInPlayfield = true;
		country.MultiplayPassive = true;
		techno.UpdateSight(false, false, false, nullptr, 0);
		Check("sight: a passive country nothing", !techno.unknown_bool_250);
		country.MultiplayPassive = false;
		type.Sight = 0;
		techno.UpdateSight(false, false, false, nullptr, 0);
		Check("sight: no sight and no range nothing", !techno.unknown_bool_250 && techno.SightIncrease == 0);
		// Sight 6, 250 up: increase 20, 6 * 1.2 = 7.2 -> 7.
		type.Sight = 6;
		techno.UpdateSight(false, false, false, nullptr, 0);
		Check("sight: recorded", techno.unknown_bool_250 && techno.LastSightRange == 7
			&& techno.LastSightCoords.X == 20 * 256 && techno.LastSightCoords.Z == 250);
		CheckIs("sight: the increase", techno.SightIncrease, 20);
		// With a record nothing new is recorded (the range would be 9).
		techno.Location.Z = 510;
		techno.UpdateSight(false, false, false, nullptr, 0);
		Check("sight: an existing record stays", techno.LastSightRange == 7 && techno.LastSightCoords.Z == 250);
		CheckIs("sight: the increase follows the height", techno.SightIncrease, 50);
		// Slot 291 clears the record.
		techno.vt_entry_48C(false, false, false, nullptr);
		Check("sight taken back: the record is cleared", !techno.unknown_bool_250 && techno.LastSightRange == 7);
		// A veteran with the SIGHT ability: 6 * 1.5 = 9, times 1.5 = 13.5.
		rules.VeteranSight = 1.5;
		techno.Veterancy.Veterancy = 1.0f;
		type.VeteranAbilities.Flags[5] = true;
		techno.UpdateSight(false, false, false, nullptr, 0);
		CheckIs("sight: a veteran", techno.LastSightRange, 13);
		techno.vt_entry_48C(false, false, false, nullptr);
		// An elite with only the elite ability.
		type.VeteranAbilities.Flags[5] = false;
		type.EliteAbilities.Flags[5] = true;
		techno.UpdateSight(false, false, false, nullptr, 0);
		CheckIs("sight: a veteran without the ability", techno.LastSightRange, 9);
		techno.vt_entry_48C(false, false, false, nullptr);
		techno.Veterancy.Veterancy = 2.0f;
		techno.UpdateSight(false, false, false, nullptr, 0);
		CheckIs("sight: an elite", techno.LastSightRange, 13);
		techno.vt_entry_48C(false, false, false, nullptr);
		// A given range replaces it.
		techno.UpdateSight(false, false, false, nullptr, 4);
		CheckIs("sight: a given range", techno.LastSightRange, 4);
		// Without a record slot 291 does nothing unless asked for a house.
		techno.vt_entry_48C(false, false, false, nullptr);
		Check("sight taken back: once", !techno.unknown_bool_250);
		techno.vt_entry_48C(false, false, false, nullptr);
		techno.vt_entry_48C(false, false, true, nullptr);
		Check("sight taken back: nothing on record", !techno.unknown_bool_250);
		type.VeteranAbilities.Flags[5] = false;
		type.EliteAbilities.Flags[5] = false;
		type.Sight = 0;
		rules.VeteranSight = 0.0;
	}

	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	MapClass::Instance.MapRect = savedMap;
	MapClass::Instance.VisibleRect = savedVisible;
	TacticalClass::Instance = savedTactical;
	RulesClass::Instance = savedRules;
	Unsorted::ScenarioInit = savedInit;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	TestVeterancy();
	TestAccessors();
	TestThreatAndSmoke();
	TestPassengers();
	TestUnlimboAndSight();
	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
