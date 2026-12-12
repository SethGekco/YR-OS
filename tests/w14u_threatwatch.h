#pragma once

// TechnoClass's greatest-threat search (0x6F8DF0, converted in wave 14b,
// upper range) seen from outside, for the tests of the searches built on
// it (not a game function). A Searcher records, while a search is
// watched, the guard ranges it is asked (slot 199: bit 0 asks 0, bit 1
// asks 1, or 2 on patrol), the candidates CanAutoTargetObject takes up
// (SelectWeapon, slot 185) and those it asks the fire error about (slot
// 239: not asked with the bits 0x200, 0x8000 or 0x10000). The Field holds
// candidates of an enemy house (house 7) around cell (5, 5): a vehicle
// (6, 5), a soldier (5, 6), a building (6, 6) and an aircraft standing at
// (4, 5), all disguised (their IsDisguisedAs, slot 50, records that they
// passed the class bits; the disguise's blink timer has run out, so the
// test of each ends there), and a vehicle at (5, 4), the Prey, that is
// not disguised and is found. Each is on the ground layer (in
// TechnoClass::Array, the aircraft in AircraftClass::Array too) and the
// only object of its cell while the field is in.

#include "w10a_world.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

namespace W14u {

// One search as seen from outside.
struct Seen
{
	std::vector<int> Ranges;                  // GetGuardRange's arguments
	std::vector<AbstractClass const *> Weighed; // SelectWeapon's targets
	std::vector<AbstractClass const *> Errors;  // GetFireErrorWithoutRange's targets
	std::vector<AbstractClass const *> Classed; // candidates past the class bits
	AbstractClass * Result = nullptr;
	int Searches = 0; // TechnoClass's searches made (GreatestThreatCalls)
	bool operator==(Seen const &) const = default;
};

inline Seen * Watching = nullptr;

// A searcher: records while watched (and then answers GuardAnswer, weapon
// 0 and fire error OK); the base class's answers otherwise.
template<class Base>
class Searcher : public Base
{
public:
	using Base::Base;
	int GetGuardRange(int mode) const override
	{
		if (Watching == nullptr) {
			return Base::GetGuardRange(mode);
		}
		Watching->Ranges.push_back(mode);
		return GuardAnswer;
	}
	int SelectWeapon(AbstractClass * target) const override
	{
		if (Watching == nullptr) {
			return Base::SelectWeapon(target);
		}
		Watching->Weighed.push_back(target);
		return 0;
	}
	int GetFireErrorWithoutRange(AbstractClass * target, int weaponIndex) override
	{
		if (Watching == nullptr) {
			return Base::GetFireErrorWithoutRange(target, weaponIndex);
		}
		Watching->Errors.push_back(target);
		return 0;
	}
	int GuardAnswer = 1024;
};

// A candidate: records that the class bits let it through; its layer
// (slot 30) is Layered when one is set.
template<class Base>
class Candidate : public Base
{
public:
	Layer InWhichLayer() const override { return Layered != Layer::None ? Layered : Base::InWhichLayer(); }
	bool IsDisguisedAs(HouseClass * house) const override
	{
		(void)house;
		if (Watching != nullptr) {
			Watching->Classed.push_back(this);
		}
		return Disguised;
	}
	bool Disguised = true;
	Layer Layered = Layer::None;
};

// `search` run while watched.
template<class Call>
Seen Watch(Call && search)
{
	Seen seen;
	Watching = &seen;
	int const before = TechnoClass::GreatestThreatCalls;
	seen.Result = search();
	seen.Searches = TechnoClass::GreatestThreatCalls - before;
	Watching = nullptr;
	return seen;
}

// Whether `search` (one built on TechnoClass's) did what TechnoClass's own
// search of `searcher` does with `threat`: one search, the same calls and
// the same answer.
template<class S, class Call>
bool Same(S & searcher, Call && search, unsigned threat, CoordStruct * coords, bool only)
{
	Seen const built = Watch(search);
	Seen const own = Watch([&] { return searcher.TechnoClass::GreatestThreat(threat, coords, only); });
	return own.Searches == 1 && built == own;
}

struct Field
{
	static constexpr int EnemyIndex = 7;

	Field()
	{
		Enemy.Type = &Country;
		Enemy.ArrayIndex = EnemyIndex;
		VehicleType.LegalTarget = true;
		VehicleType.Strength = 200;
		SoldierType.LegalTarget = true;
		SoldierType.Strength = 100;
		WorksType.LegalTarget = true;
		WorksType.Strength = 1000;
		PlaneType.LegalTarget = true;
		PlaneType.Strength = 150;
		Vehicle.Type = &VehicleType;
		Prey.Type = &VehicleType;
		Prey.Disguised = false;
		Soldier.Type = &SoldierType;
		Works.Type = &WorksType;
		Plane.Type = &PlaneType;
		Ready(Vehicle, 6, 5);
		Ready(Soldier, 5, 6);
		Ready(Works, 6, 6);
		Ready(Plane, 4, 5);
		Ready(Prey, 5, 4);
		Out();
	}

	// Each candidate on the ground layer and in its cell, the aircraft in
	// AircraftClass::Array.
	void In()
	{
		for (TechnoClass * t : All()) {
			t->LastLayer = Layer::Ground;
			t->NextObject = nullptr;
			CellStruct const cell{static_cast<short>(t->Location.X / 256), static_cast<short>(t->Location.Y / 256)};
			MapClass::Instance.GetCellAt(cell)->FirstObject = t;
		}
		AircraftClass::Array.AddItem(&Plane);
	}
	void Out()
	{
		for (TechnoClass * t : All()) {
			t->LastLayer = Layer::None;
			CellStruct const cell{static_cast<short>(t->Location.X / 256), static_cast<short>(t->Location.Y / 256)};
			if (MapClass::Instance.Cells.Items != nullptr && MapClass::Instance.GetCellAt(cell)->FirstObject == t) {
				MapClass::Instance.GetCellAt(cell)->FirstObject = nullptr;
			}
		}
		for (int i = AircraftClass::Array.Count - 1; i >= 0; --i) {
			if (AircraftClass::Array.Items[i] == &Plane) {
				AircraftClass::Array.RemoveItem(i);
			}
		}
	}
	// The aircraft up in the air (600 leptons, the air layer) and in
	// AircraftTrackerClass, or back on the ground.
	void Fly(bool up)
	{
		if (up) {
			Plane.Height = 600;
			Plane.Layered = Layer::Air;
			AircraftTrackerClass::Instance.Add(&Plane);
		} else {
			AircraftTrackerClass::Instance.Remove(&Plane);
			Plane.Height = 0;
			Plane.Layered = Layer::None;
		}
	}
	std::vector<TechnoClass *> All() { return {&Vehicle, &Soldier, &Works, &Plane, &Prey}; }

	void Ready(TechnoClass & t, int x, int y)
	{
		t.Owner = &Enemy;
		t.IsAlive = true;
		t.Health = 100;
		t.EstimatedHealth = 100;
		t.InLimbo = false;
		t.IsOnMap = true;
		t.IsInPlayfield = true;
		t.DiscoveredByCurrentPlayer = true;
		t.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		t.CurrentMission = Mission::Guard;
	}

	HouseTypeClass Country;
	HouseClass Enemy;
	UnitTypeClass VehicleType;
	InfantryTypeClass SoldierType;
	BuildingTypeClass WorksType;
	AircraftTypeClass PlaneType;
	Candidate<FakeUnit> Vehicle;
	Candidate<FakeInfantry> Soldier;
	Candidate<FakeBuilding> Works;
	Candidate<FakeAircraft> Plane;
	Candidate<FakeUnit> Prey;
};

// The one field (never deleted: its objects stay in TechnoClass::Array, on
// no layer while it is out). Make it after the world.
inline Field & TheField()
{
	static Field * const field = new Field;
	return *field;
}

} // namespace W14u
