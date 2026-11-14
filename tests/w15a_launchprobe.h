#pragma once

// SuperClass::Launch (0x6CC390) is converted (wave 15a): the tests that
// recorded it through a pending handler read its effects instead. What
// each kind leaves behind:
//  - every launch through ClickFire of a weapon that is not PostClick: the
//    weapon is no longer ready (Spent);
//  - 0, a nuclear missile from a silo: the house's NukeTarget, the silo's
//    queued Missile mission (Silo);
//  - 1, 4, 7, 9 (curtain, warp, dominator, mutator): radar events of kind
//    13 at the cells (Radar); the curtain and the mutator also curtain or
//    damage the objects of the nine cells (the fakes count both);
//  - 2, a lightning storm: LightningStorm::Coords and Owner (Storm);
//  - 3, the chronosphere: the weapon's ChronoMapCoords, and for the
//    player Unsorted::CurrentSWType 4;
//  - 5, 6, 8 (paradrops, spy plane): the aircraft asked of PDPLANE and
//    SPYP, each with its house and target (Fleet);
//  - 10, the force shield: the weapon's SpecialSoundLocation;
//  - 11, the psychic reveal: nothing here (it reveals for the player at
//    this computer only).
// The animations the weapons place have no type in the tests' rules; they
// end at once and stay in AnimClass::Array and DestroyedObjects (Anims
// cuts both back). The chronosphere's lists the weapon with the animation
// notifications; Anims::Forget takes it off again.

#include "fakes.h"
#include "w10a_world.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "object/pointerexpirednotification.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "trigger/destroyedobjects.h"

#include <cstring>
#include <vector>

namespace W15aLaunch {

// A weapon ClickFire launched since it was charged (not PostClick).
inline bool Spent(SuperClass const & super)
{
	return !super.IsReady;
}

// The radar events made from now on; they are deleted again with Clear and
// by the destructor.
struct Radar
{
	Radar() : From(RadarEventClass::Array.Count) {}
	~Radar() { Clear(); }
	Radar(Radar const &) = delete;
	Radar & operator=(Radar const &) = delete;

	// The cells of the new events of kind 13, oldest first.
	std::vector<CellStruct> Cells() const
	{
		std::vector<CellStruct> cells;
		for (int i = From; i < RadarEventClass::Array.Count; ++i) {
			if (RadarEventClass::Array.Items[i]->Type == 13) {
				cells.push_back(RadarEventClass::Array.Items[i]->MapCoords);
			}
		}
		return cells;
	}

	// Whether one of the new events is at (x, y).
	bool At(int x, int y) const
	{
		for (CellStruct const & cell : Cells()) {
			if (cell.X == x && cell.Y == y) {
				return true;
			}
		}
		return false;
	}

	void Clear()
	{
		while (RadarEventClass::Array.Count > From) {
			RadarEventClass * const event = RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
			--RadarEventClass::Array.Count;
			delete event;
		}
	}

	int From;
};

// The lightning storm's globals, put back by the destructor. Reset leaves
// no storm, booked or under way, and Coords at (-9, -9), a cell no launch
// in the tests aims at.
struct Storm
{
	Storm()
		: Active(LightningStorm::Active), Deferment(LightningStorm::Deferment), Coords(LightningStorm::Coords),
		  Owner(LightningStorm::Owner), Duration(LightningStorm::Duration), StartTime(LightningStorm::StartTime)
	{
		Reset();
	}
	~Storm()
	{
		LightningStorm::Active = Active;
		LightningStorm::Deferment = Deferment;
		LightningStorm::Coords = Coords;
		LightningStorm::Owner = Owner;
		LightningStorm::Duration = Duration;
		LightningStorm::StartTime = StartTime;
	}
	Storm(Storm const &) = delete;
	Storm & operator=(Storm const &) = delete;

	static void Reset()
	{
		LightningStorm::Active = false;
		LightningStorm::Deferment = 0;
		LightningStorm::Coords = CellStruct{-9, -9};
		LightningStorm::Owner = nullptr;
		LightningStorm::Duration = 0;
	}

	// Whether a storm was called (booked, with the rules' deferment) at
	// (x, y) by `owner`.
	static bool At(int x, int y, HouseClass const * owner)
	{
		return LightningStorm::Coords.X == x && LightningStorm::Coords.Y == y && LightningStorm::Owner == owner;
	}

	bool Active;
	int Deferment;
	CellStruct Coords;
	HouseClass * Owner;
	int Duration;
	int StartTime;
};

// The animations made from now on, and the destroyed-objects list, cut
// back by the destructor (an animation still alive is deleted; the ones
// that ended are left alone).
struct Anims
{
	Anims() : Count(AnimClass::Array.Count), Destroyed(DestroyedObjects.Count) {}
	~Anims()
	{
		while (AnimClass::Array.Count > Count) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (anim->IsAlive) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
	Anims(Anims const &) = delete;
	Anims & operator=(Anims const &) = delete;

	// Takes `super` off the animation notifications and forgets its
	// animation (a chronosphere launched).
	static void Forget(SuperClass & super)
	{
		DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
		for (int i = watchers.Count - 1; i >= 0; --i) {
			if (watchers.Items[i] == &super) {
				watchers.RemoveItem(i);
			}
		}
		super.Animation = nullptr;
		super.AnimationGotInvalid = false;
	}

	int Count;
	int Destroyed;
};

// One aircraft a paradrop or a spy plane asked for.
struct Sent
{
	HouseClass * House = nullptr;
	AbstractClass * Target = nullptr;
	char const * Type = nullptr;
};

inline std::vector<Sent> & Planes()
{
	static std::vector<Sent> planes;
	return planes;
}

// The aircraft: it notes its target and cannot be put down, so the caller
// deletes it again (and answers one less).
struct Plane final : FakeAircraft
{
	Plane() { UnlimboResult = false; }
	void SetTarget(AbstractClass * target) override
	{
		Planes().back().Target = target;
	}
};

// An aircraft type that makes Planes.
struct PlaneType final : AircraftTypeClass
{
	explicit PlaneType(char const * id) { std::strcpy(ID, id); }
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Planes().push_back(Sent{owner, nullptr, ID});
		Plane * const plane = new Plane;
		plane->Owner = owner;
		return plane;
	}
};

// PDPLANE and SPYP lent to AircraftTypeClass::Array, and one kind of
// paratrooper (index 0, three of them) lent to each of the rules' four
// paradrop lists; all put back by the destructor. The types are never
// deleted.
struct Fleet
{
	explicit Fleet(RulesClass & rules)
		: Rules(rules), Lent(AircraftTypeClass::Array, Types, 2),
		  SavedLists{rules.AmerParaDropInf, rules.AllyParaDropInf, rules.SovParaDropInf, rules.YuriParaDropInf},
		  SavedNumbers{rules.AmerParaDropNum, rules.AllyParaDropNum, rules.SovParaDropNum, rules.YuriParaDropNum}
	{
		Planes().clear();
		Trooper()->ArrayIndex = 0;
		for (DynamicVectorClass<InfantryTypeClass *> * list : Lists()) {
			*list = DynamicVectorClass<InfantryTypeClass *>{};
			list->AddItem(Trooper());
		}
		for (DynamicVectorClass<int> * numbers : Numbers()) {
			*numbers = DynamicVectorClass<int>{};
			numbers->AddItem(3);
		}
	}
	~Fleet()
	{
		std::vector<DynamicVectorClass<InfantryTypeClass *> *> const lists = Lists();
		std::vector<DynamicVectorClass<int> *> const numbers = Numbers();
		for (int i = 0; i < 4; ++i) {
			*lists[static_cast<std::size_t>(i)] = SavedLists[i];
			*numbers[static_cast<std::size_t>(i)] = SavedNumbers[i];
		}
		Planes().clear();
	}
	Fleet(Fleet const &) = delete;
	Fleet & operator=(Fleet const &) = delete;

	std::vector<DynamicVectorClass<InfantryTypeClass *> *> Lists()
	{
		return {&Rules.AmerParaDropInf, &Rules.AllyParaDropInf, &Rules.SovParaDropInf, &Rules.YuriParaDropInf};
	}
	std::vector<DynamicVectorClass<int> *> Numbers()
	{
		return {&Rules.AmerParaDropNum, &Rules.AllyParaDropNum, &Rules.SovParaDropNum, &Rules.YuriParaDropNum};
	}

	static InfantryTypeClass * Trooper()
	{
		static InfantryTypeClass * const trooper = new InfantryTypeClass;
		return trooper;
	}

	// The aircraft of type `id` asked for so far, aimed at the cell
	// (x, y), for `house`.
	static int SentTo(char const * id, int x, int y, HouseClass const * house)
	{
		int count = 0;
		for (Sent const & sent : Planes()) {
			CellClass const * const cell = static_cast<CellClass const *>(sent.Target);
			if (std::strcmp(sent.Type, id) == 0 && sent.House == house && cell != nullptr && cell->MapCoords.X == x
				&& cell->MapCoords.Y == y) {
				++count;
			}
		}
		return count;
	}

	RulesClass & Rules;
	AircraftTypeClass * Types[2] = {new PlaneType("PDPLANE"), new PlaneType("SPYP")};
	W10a::LentArray<AircraftTypeClass *> Lent;
	DynamicVectorClass<InfantryTypeClass *> SavedLists[4];
	DynamicVectorClass<int> SavedNumbers[4];
};

// A nuclear silo for the weapon type of index `weaponIndex`: its type lent
// to BuildingTypeClass::Array (index 0), the building in `house`'s
// Buildings and counted in OwnedBuildingTypes; taken out again by the
// destructor.
struct Silo
{
	Silo(HouseClass & house, int weaponIndex)
		: House(house), Lent(BuildingTypeClass::Array, Types, 1)
	{
		Type->NukeSilo = true;
		Type->SuperWeapon = weaponIndex;
		Building.Type = Type;
		Building.Owner = &house;
		Building.InLimbo = false;
		Building.IsAlive = true;
		Building.FiringSWType = -1;
		house.Buildings.AddItem(&Building);
		house.OwnedBuildingTypes.Increment(0);
	}
	~Silo()
	{
		int const index = House.Buildings.FindItemIndex(&Building);
		if (index != -1) {
			House.Buildings.RemoveItem(index);
		}
		House.OwnedBuildingTypes.Decrement(0);
		Retire(Building);
	}
	Silo(Silo const &) = delete;
	Silo & operator=(Silo const &) = delete;

	HouseClass & House;
	BuildingTypeClass * Type = new BuildingTypeClass;
	BuildingTypeClass * Types[1] = {Type};
	W10a::LentArray<BuildingTypeClass *> Lent;
	FakeBuilding Building;
};

} // namespace W15aLaunch
