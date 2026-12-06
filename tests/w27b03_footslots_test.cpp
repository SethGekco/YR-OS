// The small slot bodies of TechnoClass's and FootClass's vtables in the
// lower range (wave 27, batch b03). Expected values by hand from the
// disassembly:
// - 0x41C010 (slot 49): `mov al, [ecx+0x1D8]`, the Disguised byte.
// - 0x41C020 (slot 50): the same byte, `ret 4` (the house is not read).
// - 0x41C050 (slot 164): Team (+0x5D4) not null (setne).
// - 0x41C060 (slot 313) and 0x41C080 (slot 318): `xor al, al`, false.
// - 0x41C070 (slot 48): the byte at +0x6B6, FrozenStill.
// - 0x41C150 / 0x41C160 (slots 189 / 190): the dword at +0x560
//   (LastFlightMapCoords) copied to *result, result answered / stored from
//   the argument.
// - 0x4D9C00 (slot 329): `xor eax, eax`, 0.
// - Bare returns, nothing of the object changes: 0x41C0F0, 0x41C100,
//   0x41C110 (slots 325 to 327, `ret`), 0x41C120 (slot 328, `ret 4`),
//   0x41C130 (slot 333, `ret 8`: eax is not set; both callers, 0x4B3E65
//   and 0x6A34B4, discard it, so the C++ answer false is unread),
//   0x41C140 (slot 336, `ret 4`), 0x4DBA30 and 0x4DBA40 (slots 338 and
//   339, `ret`), 0x4DE750 and 0x4DE760 (slots 309 and 310, `ret 4`).
// Which classes share each body comes from the packets' vtable data words:
// a class whose vtable holds the address must find the same C++ body (the
// type of &Class::Method names the class that declares it). 0x41C010 and
// 0x41C020 are slots 49 and 50 of TechnoClass's and BuildingClass's
// vtables as well (0x7F4A24, 0x7E3F80), so the body is TechnoClass's.
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "infantry/infantryclass.h"
#include "techno/technoclass.h"
#include "unit/unitclass.h"

#include <cstdio>
#include <cstring>
#include <type_traits>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class Foot : public FakeFoot
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

// The bytes of the foot, to see that a body changes none of them.
struct Snapshot
{
	explicit Snapshot(FootClass const & foot) : Foot(foot)
	{
		std::memcpy(Bytes, static_cast<void const *>(&foot), sizeof Bytes);
	}
	bool Same() const { return std::memcmp(Bytes, static_cast<void const *>(&Foot), sizeof Bytes) == 0; }
	FootClass const & Foot;
	unsigned char Bytes[sizeof(FootClass)];
};

// A pointer never dereferenced, standing for a house or a team.
alignas(8) unsigned char dummy[16];

template<class T>
T * Dummy()
{
	return reinterpret_cast<T *>(dummy);
}

// Slot sharing: the classes whose vtables hold the address.
// 0x41C010, slot 49: Techno, Building, Aircraft, Foot, Infantry, Unit.
static_assert(std::is_same_v<decltype(&TechnoClass::IsDisguised), bool (TechnoClass::*)() const>);
static_assert(std::is_same_v<decltype(&BuildingClass::IsDisguised), bool (TechnoClass::*)() const>);
static_assert(std::is_same_v<decltype(&AircraftClass::IsDisguised), bool (TechnoClass::*)() const>);
static_assert(std::is_same_v<decltype(&FootClass::IsDisguised), bool (TechnoClass::*)() const>);
static_assert(std::is_same_v<decltype(&InfantryClass::IsDisguised), bool (TechnoClass::*)() const>);
static_assert(std::is_same_v<decltype(&UnitClass::IsDisguised), bool (TechnoClass::*)() const>);
// 0x41C020, slot 50: Techno, Building, Aircraft, Foot.
using DisguisedAs = bool (TechnoClass::*)(HouseClass *) const;
static_assert(std::is_same_v<decltype(&TechnoClass::IsDisguisedAs), DisguisedAs>);
static_assert(std::is_same_v<decltype(&BuildingClass::IsDisguisedAs), DisguisedAs>);
static_assert(std::is_same_v<decltype(&AircraftClass::IsDisguisedAs), DisguisedAs>);
static_assert(std::is_same_v<decltype(&FootClass::IsDisguisedAs), DisguisedAs>);
// 0x41C050 (164), 0x41C070 (48), 0x41C140 (336), 0x41C150 / 0x41C160
// (189 / 190), 0x4D9C00 (329): Aircraft, Foot, Infantry, Unit.
static_assert(std::is_same_v<decltype(&AircraftClass::BelongsToATeam), bool (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&InfantryClass::BelongsToATeam), bool (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&UnitClass::BelongsToATeam), bool (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&AircraftClass::IsStandingStill), bool (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&InfantryClass::IsStandingStill), bool (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&UnitClass::IsStandingStill), bool (FootClass::*)() const>);
using PathSlot = void (FootClass::*)(PathFinderData const *);
static_assert(std::is_same_v<decltype(&AircraftClass::vt_entry_540), PathSlot>);
static_assert(std::is_same_v<decltype(&InfantryClass::vt_entry_540), PathSlot>);
static_assert(std::is_same_v<decltype(&UnitClass::vt_entry_540), PathSlot>);
using GetFlight = CellStruct * (FootClass::*)(CellStruct *) const;
using SetFlight = void (FootClass::*)(CellStruct);
static_assert(std::is_same_v<decltype(&AircraftClass::GetLastFlightMapCoords), GetFlight>);
static_assert(std::is_same_v<decltype(&InfantryClass::GetLastFlightMapCoords), GetFlight>);
static_assert(std::is_same_v<decltype(&UnitClass::GetLastFlightMapCoords), GetFlight>);
static_assert(std::is_same_v<decltype(&AircraftClass::SetLastFlightMapCoords), SetFlight>);
static_assert(std::is_same_v<decltype(&InfantryClass::SetLastFlightMapCoords), SetFlight>);
static_assert(std::is_same_v<decltype(&UnitClass::SetLastFlightMapCoords), SetFlight>);
static_assert(std::is_same_v<decltype(&AircraftClass::vt_entry_524), int (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&InfantryClass::vt_entry_524), int (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&UnitClass::vt_entry_524), int (FootClass::*)() const>);
// 0x41C060 (313), 0x41C130 (333), 0x4DE750 / 0x4DE760 (309 / 310):
// Aircraft, Foot, Infantry.
static_assert(std::is_same_v<decltype(&AircraftClass::CanDeployNow), bool (FootClass::*)() const>);
static_assert(std::is_same_v<decltype(&InfantryClass::CanDeployNow), bool (FootClass::*)() const>);
using CrushSlot = bool (FootClass::*)(CellStruct const &, bool);
static_assert(std::is_same_v<decltype(&AircraftClass::TryCrushCell), CrushSlot>);
static_assert(std::is_same_v<decltype(&InfantryClass::TryCrushCell), CrushSlot>);
using GunnerSlot = void (FootClass::*)(FootClass *);
static_assert(std::is_same_v<decltype(&AircraftClass::ReceiveGunner), GunnerSlot>);
static_assert(std::is_same_v<decltype(&InfantryClass::ReceiveGunner), GunnerSlot>);
static_assert(std::is_same_v<decltype(&AircraftClass::RemoveGunner), GunnerSlot>);
static_assert(std::is_same_v<decltype(&InfantryClass::RemoveGunner), GunnerSlot>);
// 0x41C080 (318), 0x41C0F0 to 0x41C120 (325 to 328), 0x4DBA30 / 0x4DBA40
// (338 / 339): Aircraft, Foot, Unit.
static_assert(std::is_same_v<decltype(&AircraftClass::vt_entry_4F8), bool (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&UnitClass::vt_entry_4F8), bool (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&AircraftClass::GoBerzerk), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&UnitClass::GoBerzerk), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&AircraftClass::Panic), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&UnitClass::Panic), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&AircraftClass::UnPanic), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&UnitClass::UnPanic), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&AircraftClass::PlayIdleAnim), void (FootClass::*)(int)>);
static_assert(std::is_same_v<decltype(&UnitClass::PlayIdleAnim), void (FootClass::*)(int)>);
static_assert(std::is_same_v<decltype(&AircraftClass::vt_entry_548), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&UnitClass::vt_entry_548), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&AircraftClass::vt_entry_54C), void (FootClass::*)()>);
static_assert(std::is_same_v<decltype(&UnitClass::vt_entry_54C), void (FootClass::*)()>);

void TestDisguise()
{
	// VERIFIES 0x41C010
	// VERIFIES 0x41C020
	Foot foot;
	ObjectClass & object = foot;
	foot.Disguised = true;
	Check("foot: IsDisguised answers the flag (set)", object.IsDisguised());
	Check("foot: IsDisguisedAs answers the flag, any house", object.IsDisguisedAs(Dummy<HouseClass>())
		&& object.IsDisguisedAs(nullptr));
	foot.Disguised = false;
	Check("foot: IsDisguised answers the flag (clear)", !object.IsDisguised());
	Check("foot: IsDisguisedAs answers the flag (clear)", !object.IsDisguisedAs(Dummy<HouseClass>()));

	// A building keeps TechnoClass's slots 49 and 50 (vtable 0x7E3EBC).
	FakeBuilding building;
	ObjectClass & asObject = building;
	building.Disguised = true;
	Check("building: IsDisguised answers the flag (set)", asObject.IsDisguised());
	Check("building: IsDisguisedAs answers the flag (set)", asObject.IsDisguisedAs(Dummy<HouseClass>()));
	building.Disguised = false;
	Check("building: IsDisguised answers the flag (clear)", !asObject.IsDisguised());
	Check("building: IsDisguisedAs answers the flag (clear)", !asObject.IsDisguisedAs(nullptr));
}

void TestAnswers()
{
	Foot foot;
	TechnoClass & techno = foot;

	// VERIFIES 0x41C050
	foot.Team = Dummy<TeamClass>();
	Check("BelongsToATeam: a team", techno.BelongsToATeam());
	foot.Team = nullptr;
	Check("BelongsToATeam: no team", !techno.BelongsToATeam());

	// VERIFIES 0x41C070
	foot.FrozenStill = false;
	Check("IsStandingStill: the byte (clear)", !techno.IsStandingStill());
	foot.FrozenStill = true;
	Check("IsStandingStill: the byte (set)", techno.IsStandingStill());

	Snapshot const before(foot);
	// VERIFIES 0x41C060
	Check("CanDeployNow: false", !foot.FootClass::CanDeployNow());
	// VERIFIES 0x41C080
	Check("vt_entry_4F8: false", !foot.FootClass::vt_entry_4F8());
	// VERIFIES 0x4D9C00
	Check("vt_entry_524: 0", foot.FootClass::vt_entry_524() == 0);
	Check("the answers change nothing", before.Same());
}

void TestFlightCoords()
{
	Foot foot;
	CellStruct const jumpjet = foot.CurrentJumpjetMapCoords;
	foot.LastMapCoords = CellStruct{1, 2};
	foot.LastFlightMapCoords = CellStruct{12, -5};
	foot.CurrentJumpjetMapCoords = CellStruct{3, 4};

	// VERIFIES 0x41C150
	CellStruct result{99, 99};
	CellStruct * const answer = foot.FootClass::GetLastFlightMapCoords(&result);
	Check("GetLastFlightMapCoords: the result pointer answered", answer == &result);
	Check("GetLastFlightMapCoords: the field copied", result.X == 12 && result.Y == -5);

	// VERIFIES 0x41C160
	foot.FootClass::SetLastFlightMapCoords(CellStruct{300, 7});
	Check("SetLastFlightMapCoords: the field stored", foot.LastFlightMapCoords.X == 300 && foot.LastFlightMapCoords.Y == 7);
	Check("SetLastFlightMapCoords: the neighbours kept", foot.LastMapCoords.X == 1 && foot.LastMapCoords.Y == 2
		&& foot.CurrentJumpjetMapCoords.X == 3 && foot.CurrentJumpjetMapCoords.Y == 4);
	// Through the vtable.
	TechnoClass & techno = foot;
	techno.SetLastFlightMapCoords(CellStruct{-8, 9});
	CellStruct again{};
	Check("through slots 189 and 190", techno.GetLastFlightMapCoords(&again) == &again && again.X == -8 && again.Y == 9);
	// The destructor looks these cells up on the map (none here).
	foot.LastMapCoords = CellStruct{0, 0};
	foot.CurrentJumpjetMapCoords = jumpjet;
}

void TestBareReturns()
{
	Foot foot;
	Foot other;
	foot.Health = 77;
	foot.Location = CoordStruct{10, 20, 30};
	Snapshot const before(foot);
	CellStruct const cell{5, 6};

	// VERIFIES 0x41C0F0
	foot.FootClass::GoBerzerk();
	Check("GoBerzerk changes nothing", before.Same());
	// VERIFIES 0x41C100
	foot.FootClass::Panic();
	Check("Panic changes nothing", before.Same());
	// VERIFIES 0x41C110
	foot.FootClass::UnPanic();
	Check("UnPanic changes nothing", before.Same());
	// VERIFIES 0x41C120
	foot.FootClass::PlayIdleAnim(3);
	Check("PlayIdleAnim changes nothing", before.Same());
	// VERIFIES 0x41C130
	bool const crushed = foot.FootClass::TryCrushCell(cell, true);
	Check("TryCrushCell changes nothing", before.Same() && !crushed);
	// VERIFIES 0x41C140
	foot.FootClass::vt_entry_540(nullptr);
	Check("vt_entry_540 changes nothing", before.Same());
	// VERIFIES 0x4DBA30
	foot.FootClass::vt_entry_548();
	Check("vt_entry_548 changes nothing", before.Same());
	// VERIFIES 0x4DBA40
	foot.FootClass::vt_entry_54C();
	Check("vt_entry_54C changes nothing", before.Same());
	Snapshot const gunner(other);
	// VERIFIES 0x4DE750
	foot.FootClass::ReceiveGunner(&other);
	Check("ReceiveGunner changes nothing", before.Same() && gunner.Same());
	// VERIFIES 0x4DE760
	foot.FootClass::RemoveGunner(&other);
	Check("RemoveGunner changes nothing", before.Same() && gunner.Same());
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	TestDisguise();
	TestAnswers();
	TestFlightCoords();
	TestBareReturns();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
