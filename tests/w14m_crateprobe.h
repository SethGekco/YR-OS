#pragma once

// The crate pick-up as the locomotion tests meet it since wave 14b: the
// real CellClass::CollectCrate (0x481A00, converted by the lower range and
// verified in w14l_crate_test.cpp). Those tests answered the pick-up
// through a pending handler before; the middle range closed that seam, and
// this probe makes the real call's asking and answer visible instead.
//
// A cell without an overlay (every cell of the test worlds) answers true
// and changes nothing. Put(cell, answer) puts a crate there, an overlay of
// the probe's crate type (added to OverlayTypeClass::Array for the probe's
// life), in a campaign game (SessionClass GameMode 0):
//  - true: powerup 13 (Invulnerability) with its animation switched off:
//    picking it up only takes the crate away (MapClass::RemoveCrate: the
//    cell's overlay -1, a dirty area for the tactical view) and answers
//    true;
//  - false: powerup 1 (Unit) with the rules' UnitCrateType the probe's
//    stand-in type: its unit, a stand-in object, is put down on the crate
//    (Unlimbo answers true), and the answer is false. The stand-in notes
//    the cell it was put on and the house it was made for (the
//    collector's). Rules that list fewer than two refineries or
//    harvesters (BuildRefinery, HarvesterUnit) get two stand-in types of
//    each for the probe's life, as the game's rules always have: the
//    pick-up reads entries 0 and 1 of both lists unchecked.
// Either way HasCrate(cell) is false once the crate was picked up. With
// Kill set, that foot is marked dead while the crate is taken (the crate
// type's picture is asked for then): a test device for a crate that kills
// its collector (an explosion's, a napalm's, a trigger's), which the old
// handlers modelled; the answer stays the one Put chose. During, when set,
// runs at the same moment, possibly more than once (the crate's picture
// is asked for each of its two rectangles), for other such effects: a
// craft put in a tunnel meanwhile. The
// pick-up of a unit crate reads the collector's house (Owner) and the
// rules; RemoveCrate needs TacticalClass::Instance and the cell in the
// map's cell array at its MapCoords. The probe's types and stand-in are
// never freed (the type destructors announce themselves).
#include "fakes.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/powerups.h"
#include "buildingtype/buildingtypeclass.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <functional>
#include <vector>

namespace W14m {

class CrateProbe
{
public:
	static int const Nothing = 13; // Invulnerability: nothing but its animation
	static int const Unit = 1;

	CrateProbe()
	{
		SavedAnim = Powerups::Anims[Nothing];
		Powerups::Anims[Nothing] = -1;
		SavedDirty = Drawing::DirtyAreas.Count;
		Current() = this;
	}

	~CrateProbe()
	{
		Powerups::Anims[Nothing] = SavedAnim;
		if (Rules != nullptr) {
			Rules->UnitCrateType = SavedUnitType;
			Refineries.Restore(Rules->BuildRefinery);
			Harvesters.Restore(Rules->HarvesterUnit);
		}
		Release();
		if (Drawing::DirtyAreas.Count > SavedDirty) {
			Drawing::DirtyAreas.Count = SavedDirty;
		}
		Current() = nullptr;
	}

	// The crate type out of OverlayTypeClass::Array again (a test that
	// puts its own overlay types at fixed indices calls this first; a later
	// Put adds it back). Crates still lying about should be cleared first.
	static void Release()
	{
		int const index = OverlayTypeClass::Array.FindItemIndex(&Type());
		if (index != -1) {
			OverlayTypeClass::Array.RemoveItem(index);
		}
	}

	CrateProbe(CrateProbe const &) = delete;
	CrateProbe & operator=(CrateProbe const &) = delete;

	// A crate on `cell` whose pick-up answers `answer`.
	void Put(CellClass & cell, bool answer)
	{
		int index = OverlayTypeClass::Array.FindItemIndex(&Type());
		if (index == -1) {
			OverlayTypeClass::Array.AddItem(&Type());
			index = OverlayTypeClass::Array.Count - 1;
		}
		cell.OverlayTypeIndex = index;
		cell.OverlayData = static_cast<unsigned char>(answer ? Nothing : Unit);
		if (!answer && Rules == nullptr) {
			Rules = RulesClass::Instance;
			SavedUnitType = Rules->UnitCrateType;
			Rules->UnitCrateType = &StandInType();
			Refineries.Lend(Rules->BuildRefinery, StandInRefineries());
			Harvesters.Lend(Rules->HarvesterUnit, StandInHarvesters());
		}
	}

	// The probe's crate is (still) on `cell`.
	static bool HasCrate(CellClass const & cell)
	{
		return cell.OverlayTypeIndex >= 0 && cell.OverlayTypeIndex < OverlayTypeClass::Array.Count
			&& OverlayTypeClass::Array.Items[cell.OverlayTypeIndex] == &Type();
	}

	// Takes an unpicked crate off `cell` again.
	static void Clear(CellClass & cell)
	{
		if (HasCrate(cell)) {
			cell.OverlayTypeIndex = -1;
			cell.OverlayData = 0;
		}
	}

	// The cells of the refused crates whose units were put down, in order,
	// and the houses the units were made for.
	std::vector<CellStruct> Refused;
	std::vector<HouseClass *> Houses;
	// Marked dead while a crate is taken; During runs then.
	FootClass * Kill = nullptr;
	std::function<void()> During;

private:
	struct StandIn : FakeObject
	{
		bool Unlimbo(CoordStruct const & coords, DirType) override
		{
			CrateProbe * const probe = Current();
			if (probe != nullptr) {
				probe->Refused.push_back(CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)});
			}
			return true;
		}
	};

	// The crate's overlay type; asking for its picture (RemoveCrate does,
	// taking the crate) kills the probe's Kill.
	struct CrateType : OverlayTypeClass
	{
		SHPStruct * GetImage() const override
		{
			CrateProbe * const probe = Current();
			if (probe != nullptr && probe->Kill != nullptr) {
				probe->Kill->IsAlive = false;
			}
			if (probe != nullptr && probe->During) {
				probe->During();
			}
			return OverlayTypeClass::GetImage();
		}
	};

	struct StandInUnitType : UnitTypeClass
	{
		ObjectClass * CreateObject(HouseClass * owner) override
		{
			if (Current() != nullptr) {
				Current()->Houses.push_back(owner);
			}
			static StandIn * const unit = new StandIn;
			return unit;
		}
	};

	// A rules list with fewer than two entries replaced by two stand-ins,
	// and put back.
	template<class T>
	struct LentList
	{
		void Lend(DynamicVectorClass<T *> & list, T ** items)
		{
			if (list.Count >= 2) {
				return;
			}
			Lent = true;
			Items = list.Items;
			Count = list.Count;
			Capacity = list.Capacity;
			Allocated = list.IsAllocated;
			list.Items = items;
			list.Count = 2;
			list.Capacity = 2;
			list.IsAllocated = false;
		}
		void Restore(DynamicVectorClass<T *> & list)
		{
			if (!Lent) {
				return;
			}
			list.Items = Items;
			list.Count = Count;
			list.Capacity = Capacity;
			list.IsAllocated = Allocated;
			Lent = false;
		}
		bool Lent = false;
		T ** Items = nullptr;
		int Count = 0;
		int Capacity = 0;
		bool Allocated = false;
	};

	// The stand-in refineries and harvesters (types 0 and 1 of their
	// arrays; never added to them).
	static BuildingTypeClass ** StandInRefineries()
	{
		static BuildingTypeClass * items[2] = {};
		if (items[0] == nullptr) {
			for (int i = 0; i < 2; ++i) {
				items[i] = new BuildingTypeClass;
				items[i]->ArrayIndex = i;
			}
		}
		return items;
	}

	static UnitTypeClass ** StandInHarvesters()
	{
		static UnitTypeClass * items[2] = {};
		if (items[0] == nullptr) {
			for (int i = 0; i < 2; ++i) {
				items[i] = new UnitTypeClass;
				items[i]->ArrayIndex = i;
			}
		}
		return items;
	}

	static CrateProbe *& Current()
	{
		static CrateProbe * current = nullptr;
		return current;
	}

	static OverlayTypeClass & Type()
	{
		static OverlayTypeClass * const type = [] {
			OverlayTypeClass * const made = new CrateType;
			made->Crate = true;
			return made;
		}();
		return *type;
	}

	static UnitTypeClass & StandInType()
	{
		static StandInUnitType * const type = new StandInUnitType;
		return *type;
	}

	int SavedAnim = -1;
	int SavedDirty = 0;
	RulesClass * Rules = nullptr;
	UnitTypeClass * SavedUnitType = nullptr;
	LentList<BuildingTypeClass> Refineries;
	LentList<UnitTypeClass> Harvesters;
};

} // namespace W14m
