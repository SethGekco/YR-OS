// CellClass: the crate a vehicle or soldier picks up. Converted from the
// pseudocode and, where it is degraded (the arguments of the __fastcall
// statics, the unit powerup's placement, which damage copy each call
// gets), from the disassembly. The sixteen debug prints (0x4068E0, "Crate
// at %d,%d contains ...", compiled out in the executable) are left out.
#include "cell/cellclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "house/unittrackerclass.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma5.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/powerups.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The powerups in YRpp's Powerup order (Powerups::Effects).
namespace Powerup {
enum : int
{
	Money = 0,
	Unit = 1,
	HealBase = 2,
	Cloak = 3,
	Explosion = 4,
	Napalm = 5,
	Squad = 6,
	Darkness = 7,
	Reveal = 8,
	Armor = 9,
	Speed = 10,
	Firepower = 11,
	ICBM = 12,
	Veteran = 14,
	Gas = 16,
	Tiberium = 17,
};
} // namespace Powerup

bool Has_Flag(AbstractClass const * object, AbstractFlag flag)
{
	return (object->AbstractFlags & static_cast<unsigned char>(flag)) != 0; // +0x14
}

// The centre of the cell at its floor height: the cell's X and Y times 256
// plus 128 (the CoordStruct built at 0x41C230) and GetFloorHeight
// (0x47B3A0) at (128, 128). The crate's sounds and animations are placed
// there; the executable works it out afresh each time.
CoordStruct Floor_Centre(CellClass const & cell)
{
	CellStruct const at = cell.MapCoords; // +0x24
	return CoordStruct{at.X * 256 + 128, at.Y * 256 + 128, cell.GetFloorHeight(Point2D{128, 128})};
}

// How far `object` is from `centre`, in whole leptons: Ftol of
// Math::sqrt (0x4CAC40) of the sum of the squared differences. The sum is
// of integers below 2^53 and exact in any order (the firepower loop adds
// them in another order than the others).
int Distance_From(CoordStruct const & centre, ObjectClass const * object)
{
	CoordStruct at;
	object->GetCoords(&at); // slot 18
	int const dx = centre.X - at.X;
	int const dy = centre.Y - at.Y;
	int const dz = centre.Z - at.Z;
	double const sum = static_cast<double>(dx) * dx + static_cast<double>(dy) * dy + static_cast<double>(dz) * dz;
	return FPU::Ftol(Math::sqrt(sum));
}

// HouseClass::FirstOwnedFromArray (0x505310) takes any list of techno
// types in the executable (it reads OwnerFlags, TechnoTypeClass +0x6CC,
// only); the tree declares it for building lists (MERGE: HouseClass). The
// unit lists of the rules go through it as they are.
UnitTypeClass * First_Owned_Unit(HouseClass const * house, DynamicVectorClass<UnitTypeClass *> const & types)
{
	DynamicVectorClass<BuildingTypeClass *> const & asTechno =
		reinterpret_cast<DynamicVectorClass<BuildingTypeClass *> const &>(types);
	TechnoTypeClass * const found = house->FirstOwnedFromArray(asTechno);
	return static_cast<UnitTypeClass *>(found);
}

// The ArrayIndex (+0xDF8) of entry `index` of a rules list. The executable
// reads entries 0 and 1 of BuildRefinery and HarvesterUnit without looking
// at the count (the game's rules list three of each).
template<class Type>
int Index_Of_Entry(DynamicVectorClass<Type *> const & types, int index)
{
	if constexpr (Fixes::Enabled) {
		// FIX CrateRulesListBound: the executable reads entry 0 or 1 of a
		// BuildRefinery or HarvesterUnit list shorter than that (past its
		// items, or through none: a fault); this counts the missing entry
		// as a type nobody owns (-1).
		if (index >= types.Count) {
			return -1;
		}
	}
	return types.Items[index]->ArrayIndex;
}

int Owned_Count(CounterClass & counter, int index)
{
	if constexpr (Fixes::Enabled) {
		if (index < 0) {
			return 0; // a missing entry (FIX CrateRulesListBound)
		}
	}
	return counter.GetItemCount(index); // 0x49FAE0
}

bool Is_Listed(DynamicVectorClass<UnitTypeClass *> const & types, UnitTypeClass const * type)
{
	for (int i = 0; i < types.Count; ++i) {
		if (types.Items[i] == type) {
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x481A00 CellClass::CollectCrate(FootClass *)
// gamemd 0x482B80 CellClass::CollectCrate(FootClass *) (no function starts there: part of 0x481A00)
bool CellClass::CollectCrate(FootClass * foot)
{
	if (foot == nullptr) {
		return true;
	}
	if (OverlayTypeIndex == -1) { // +0x44
		return true;
	}
	if (!OverlayTypeClass::ArrayItems[OverlayTypeIndex]->Crate) { // 0xA83D84; +0x2AA
		return true;
	}
	bool forced = false;
	int amount = 0;
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 0 && foot->Owner->Type->MultiplayPassive) { // +0x21C, +0x34, +0x1A6
		return true;
	}
	if (OverlayTypeClass::ArrayItems[OverlayTypeIndex]->CrateTrigger) { // +0x2AB
		if (foot->AttachedTag != nullptr) { // +0x34
			// Event 0x31 (49), at the zero cell (0x89E748).
			foot->AttachedTag->RaiseEvent(0x31, foot, CellStruct{InitialValues::g_89e748, InitialValues::g_89e74a},
				false, nullptr); // 0x6E53A0
			if (!foot->IsAlive) { // +0x90
				return false;
			}
		}
		ScenarioClass::Instance->PickedUpAnyCrate = true; // 0xA8B230, +0x34BE
	}

	ScenarioClass & scenario = *ScenarioClass::Instance;
	RulesClass & rules = *RulesClass::Instance; // 0x8871E0
	int powerup = 0;
	if (OverlayData < Powerups::Count) { // +0x11E
		powerup = OverlayData;
	} else {
		int total = 0;
		for (int weight : Powerups::Weights) { // 0x81DA8C
			total += weight;
		}
		int const roll = scenario.Random.RandomRanged(1, total); // +0x218; 0x65C7E0
		int sum = 0;
		for (; powerup < Powerups::Count; ++powerup) {
			sum += Powerups::Weights[powerup];
			if (roll <= sum) {
				break;
			}
		}
	}

	if (session.GameMode == 0) {
		// A campaign: a crate with OverlayData 0 is the rules' crate for
		// its picture, holding SoloCrateMoney.
		if (OverlayData == 0) {
			amount = rules.SoloCrateMoney; // +0x1140
			OverlayTypeClass const * const type = OverlayTypeClass::ArrayItems[OverlayTypeIndex];
			if (type == rules.CrateImg) { // +0xFC
				powerup = rules.SilverCrate; // +0x1464
			}
			if (type == rules.WoodCrateImg) { // +0xF8
				powerup = rules.WoodCrate; // +0x1468
			}
			if (type == rules.WaterCrateImg) { // +0x100
				powerup = rules.WaterCrate; // +0x146C
			}
		}
	} else {
		HouseClass * const owner = foot->Owner;
		UnitTypeClass * const base = First_Owned_Unit(owner, rules.BaseUnit); // +0xB20
		// A house with nothing built, money to spare and no construction
		// vehicle gets one when bases are on. The executable reads
		// base->ArrayIndex unguarded: a fault for a country that owns no
		// BaseUnit.
		bool baseChecked = true;
		if constexpr (Fixes::Enabled) {
			// FIX CrateNoBaseUnit: the executable reads the ArrayIndex of
			// the house's BaseUnit without looking whether it owns one (a
			// fault for a country that owns none); this gives that house
			// no construction vehicle.
			baseChecked = base != nullptr;
		}
		// LIBRARY Delta4 FreeMCV=, FreeMCV.CreditsThreshold= (Phobos 0.4).
		if (owner->OwnedBuildings == 0 // +0x2F0
			&& (Library::Points ? Library::Delta4::Free_MCV(owner) : owner->Available_Money() > 1500) && baseChecked
			&& owner->OwnedUnitTypes.GetItemCount(base->ArrayIndex) == 0 && session.Config.Bases) { // +0x5514; 0xA8B258
			powerup = Powerup::Unit;
			forced = true;
		}
		switch (powerup) {
		case Powerup::Unit:
		case Powerup::Squad:
			// LIBRARY Delta4 UnitCrateVehicleCap= (Phobos 0.4).
			if (powerup == Powerup::Unit ? (Library::Points ? Library::Delta4::Unit_Crate_Capped(owner) : owner->OwnedUnits > 50) // +0x2E8
										 : owner->OwnedInfantry > 100) { // +0x2F4
				powerup = Powerup::Money;
			}
			if (Land == LandType::Water || Land == LandType::Beach) { // +0xEC
				powerup = Powerup::Money;
			}
			break;
		case Powerup::Cloak:
			if (foot->Cloakable) { // +0x3D2
				powerup = Powerup::Money;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma5 Cloakable.Allowed=no (Ares 0.5): money.
				if (!Library::Gamma5::Cloak_Allowed(foot)) {
					powerup = Powerup::Money;
				}
			}
			break;
		case Powerup::Armor:
			if (foot->ArmorMultiplier != 1.0) { // +0x158 (compared by its bits)
				powerup = Powerup::Money;
			}
			break;
		case Powerup::Speed:
			if (foot->SpeedMultiplier != 1.0 || foot->WhatAmI() == AbstractType::Aircraft) { // +0x580
				powerup = Powerup::Money;
			}
			break;
		case Powerup::Firepower:
			if (foot->FirepowerMultiplier != 1.0 || !foot->IsArmed()) { // +0x160; slot 171
				powerup = Powerup::Money;
			}
			break;
		case Powerup::Veteran:
			if (Has_Flag(foot, AbstractFlag::Techno)) {
				if (!foot->GetTechnoType()->Trainable) { // slot 33; +0xC8E
					powerup = Powerup::Money;
				} else if (Has_Flag(foot, AbstractFlag::Techno) && foot->Veterancy.IsElite()) { // +0x150; 0x750010
					powerup = Powerup::Money;
				}
			}
			break;
		default:
			break;
		}
		// A draw past the tables (half the rolls when every weight is 0:
		// RandomRanged(1, 0) is 0 or 1) reads the byte after Naval, the
		// zero at 0x89ECD3 (nothing stores there): on water such a draw
		// becomes money.
		bool const naval = powerup < Powerups::Count ? Powerups::Naval[powerup] : false; // 0x89ECC0
		if (Land == LandType::Water && !naval) {
			powerup = Powerup::Money;
		}
		if (session.GameMode == 4) {
			foot->Owner->CollectedCrates.IncrementUnitCount(powerup); // +0x4B70, 0x749020
		}
	}

	CellStruct const here = MapCoords;
	MapClass::Instance.RemoveCrate(here); // 0x56C020
	if (session.GameMode != 0 && Unsorted::Crates) { // 0xA8B261
		MapClass::Instance.PlaceRandomCrate(); // 0x56BD40
	}
	if (powerup == Powerup::Squad) {
		powerup = Powerup::Money;
	}
	// A draw past the tables (every weight 0) reaches the animation below,
	// read past Anims.
	if constexpr (Fixes::Enabled) {
		// FIX CrateDrawPastTables: with every weight 0 the executable's
		// draw can answer one past the tables; it then reads the word after
		// Anims ("spec", the start of the string next to it) as an
		// animation type index (a fault); this does nothing more and the
		// answer is true.
		if (powerup >= Powerups::Count) {
			return true;
		}
	}
	// Modelling: past the tables the executable reads the first eight
	// bytes of Naval (0x89ECC0) as the argument; no mod sees it, as the
	// switch's default reads no argument.
	double const argument = powerup < Powerups::Count ? Powerups::Arguments[powerup] : 0.0; // 0x89EC28
	bool played = false;

	switch (powerup) {
	case Powerup::Gas: {
		WarheadTypeClass * const gas = WarheadTypeClass::Find("GAS"); // 0x75E4A0
		int const damage = FPU::Ftol(argument);
		CoordStruct at;
		MapClass::DamageArea(*GetCoords(&at), damage, nullptr, gas, false, nullptr); // slot 18; 0x489280
		for (int direction = 0; direction < 8; ++direction) {
			CellStruct const from = MapCoords;
			CellStruct next;
			CellClass * const cell = MapClass::Instance.GetCellAt(*Adjacent_Cell(&next, &from, direction)); // 0x487EA0; 0x5657A0
			MapClass::DamageArea(*cell->GetCoords(&at), damage, nullptr, gas, false, nullptr);
		}
		break;
	}
	case Powerup::Tiberium: {
		int ore = scenario.Random.RandomRanged(0, TiberiumClass::Array.Count - 1); // 0xB0F4F8
		// Quirk kept: the second ore type is never spread; the first comes
		// out instead.
		if (ore == 1) {
			ore = 0;
		}
		IncreaseTiberium(ore, 1); // 0x487190
		for (int left = scenario.Random.RandomRanged(10, 20); left != 0; --left) {
			int const distance = scenario.Random.RandomRanged(0, 0x300);
			CoordStruct at;
			CoordStruct near;
			MapClass::GetRandomCoordsNear(near, *GetCoords(&at), distance, true); // 0x49F420
			MapClass::Instance.GetTargetCell(Point2D{near.X, near.Y})->IncreaseTiberium(ore, 1); // 0x565730
		}
		break;
	}
	case Powerup::Darkness:
		MapClass::Instance.Reshroud(foot->Owner); // 0x577AB0
		break;
	case Powerup::Reveal:
		MapClass::Instance.Reveal(foot->Owner); // 0x577D90
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.5's fix): in a campaign, another
			// house the player controls reveals the map for the player
			// (gamemd's Reveal acts only for the current player's own).
			HouseClass * const player = HouseClass::CurrentPlayer;
			if (Library::Delta6::In_Series() && SessionClass::Instance.GameMode == 0 && player != nullptr
				&& foot->Owner != player && foot->Owner->IsControlledByCurrentPlayer()) {
				MapClass::Instance.Reveal(player);
			}
		}
		// Played for everyone, not only the player who took it.
		VocClass::PlayAt(rules.CrateRevealSound, Floor_Centre(*this)); // +0x1E8; 0x7509E0
		break;
	case Powerup::Unit: {
		UnitTypeClass * type = nullptr;
		if (forced) {
			type = First_Owned_Unit(foot->Owner, rules.BaseUnit);
		}
		if (type == nullptr) {
			// A house with a refinery and no harvester gets a harvester.
			HouseClass * const owner = foot->Owner;
			if ((Owned_Count(owner->OwnedBuildingTypes, Index_Of_Entry(rules.BuildRefinery, 0)) > 0 // +0x5500; +0x8E4
					|| Owned_Count(owner->OwnedBuildingTypes, Index_Of_Entry(rules.BuildRefinery, 1)) > 0)
				&& Owned_Count(owner->OwnedUnitTypes, Index_Of_Entry(rules.HarvesterUnit, 0)) == 0 // +0xB3C
				&& Owned_Count(owner->OwnedUnitTypes, Index_Of_Entry(rules.HarvesterUnit, 1)) == 0) {
				type = First_Owned_Unit(owner, rules.HarvesterUnit);
			}
		}
		if (rules.UnitCrateType != nullptr) { // +0x1148
			type = rules.UnitCrateType;
		}
		if (type == nullptr) {
			// A random CrateGoodie; with bases off never a construction
			// vehicle, with bases on one only for a human or a forced crate.
			for (;;) {
				type = UnitTypeClass::Array.Items[scenario.Random.RandomRanged(0, UnitTypeClass::Array.Count - 1)];
				bool const isBase = Is_Listed(rules.BaseUnit, type);
				bool const human = foot->Owner->IsControlledByHuman(); // 0x50B730
				// LIBRARY Delta4 CrateGoodie.RerollChance= (Phobos 0.4).
				if (!type->CrateGoodie || (Library::Points && Library::Delta4::Crate_Reroll(type))) { // +0xE0D
					continue;
				}
				if (!session.Config.Bases) {
					if (!isBase) {
						break;
					}
					continue;
				}
				if (!isBase || human || forced) {
					break;
				}
			}
			if (type == nullptr) {
				break;
			}
		}
		ObjectClass * const unit = type->CreateObject(foot->Owner); // slot 35
		if (unit == nullptr) {
			break;
		}
		if (unit->Unlimbo(Floor_Centre(*this), DirType::North)) { // slot 54
			if (foot->Owner->IsControlledByCurrentPlayer()) { // 0x50B6F0
				VocClass::PlayAt(rules.CrateUnitSound, Floor_Centre(*this)); // +0x1F8
			}
			return false;
		}
		// No room on the crate: the nearest place the unit can stand.
		CellStruct spot;
		CellStruct const from = MapCoords;
		CellStruct const anywhere{0, 0};
		MapClass::Instance.NearByLocation(spot, from, static_cast<UnitClass *>(unit)->Type->SpeedType, -1, // +0x6C4; +0x67C
			MovementZone(0), false, 1, 1, false, false, false, true, anywhere, false, false); // 0x56DC20
		if (spot.X != InitialValues::g_89e748 || spot.Y != InitialValues::g_89e74a) {
			CoordStruct const there{spot.X * 256 + 128, spot.Y * 256 + 128, 0};
			if (unit->Unlimbo(there, DirType::North)) {
				if (foot->Owner->IsControlledByCurrentPlayer()) {
					VocClass::PlayAt(rules.CrateUnitSound, Floor_Centre(*this));
				}
				return false;
			}
		}
		// Nowhere to put it: the unit goes (the deleting destructor, slot
		// 8) and the crate gives money instead. Quirk kept: the amount is
		// worked out from the unit powerup's argument.
		delete unit;
		powerup = Powerup::Money;
		[[fallthrough]];
	}
	case Powerup::Money:
		if (amount == 0) {
			int const least = FPU::Ftol(argument);
			// LIBRARY Gamma8 [CrateRules] RandomCrateMoney= (Ares 0.C).
			int const spread = Library::Points ? Library::Gamma8::Crate_Money_Spread(900) : 900;
			amount = scenario.Random.RandomRanged(least, least + spread);
		}
		// In a campaign the player's money goes to the player's house.
		if (foot->Owner->IsControlledByCurrentPlayer() && session.GameMode == 0) {
			HouseClass::CurrentPlayer->GiveMoney(amount); // 0xA83D4C; 0x4F9950
		} else {
			foot->Owner->GiveMoney(amount);
		}
		if (foot->Owner->IsControlledByCurrentPlayer()) {
			VocClass::PlayAt(rules.CrateMoneySound, Floor_Centre(*this)); // +0x1E4
		}
		break;
	case Powerup::Explosion: {
		// ReceiveDamage gets a copy of the damage; the blasts use the
		// amount as it was.
		int const damage = FPU::Ftol(argument);
		int taken = damage;
		foot->ReceiveDamage(&taken, 0, rules.C4Warhead, nullptr, true, false, nullptr); // +0xFA8; slot 91
		for (int left = 5; left != 0; --left) {
			int const distance = scenario.Random.RandomRanged(0, 0x200);
			CoordStruct at;
			MapClass::GetRandomCoordsNear(at, Floor_Centre(*this), distance, false);
			MapClass::DamageArea(at, damage, nullptr, rules.C4Warhead, true, nullptr);
			AnimTypeClass * const blast = MapClass::SelectDamageAnimation(damage, rules.C4Warhead, LandType::Clear, at); // 0x48A4F0
			GameNew<AnimClass>(blast, at, 0, 1, 0x2600u, Game::GetExplosionZAdjust(at), false); // 0x48ACE0; 0x421EA0
			MapClass::FlashbangWarheadAt(damage, rules.C4Warhead, at, false, 0); // 0x48A620
		}
		break;
	}
	case Powerup::Napalm: {
		// Halfway between the crate and the collector (C division).
		CoordStruct const centre = Floor_Centre(*this);
		CoordStruct at;
		foot->GetCoords(&at);
		CoordStruct const middle{(centre.X + at.X) / 2, (centre.Y + at.Y) / 2, (centre.Z + at.Z) / 2};
		GameNew<AnimClass>(AnimTypeClass::Array.Items[0], middle, 0, 1, 0x600u, 0, false); // 0x8B4154
		int const damage = FPU::Ftol(argument);
		int taken = damage;
		foot->ReceiveDamage(&taken, 0, rules.FlameDamage, nullptr, true, false, nullptr); // +0xF84
		MapClass::DamageArea(middle, damage, nullptr, rules.FlameDamage, true, nullptr);
		break;
	}
	case Powerup::Cloak:
		// Everything on the map within CrateRadius may cloak from now on.
		for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0x8A0394
			TechnoClass * const techno = TechnoClass::Array.Items[i];
			if (techno != nullptr && techno->IsOnMap && Has_Flag(techno, AbstractFlag::Techno)) { // +0x74
				if (Distance_From(Floor_Centre(*this), techno) < rules.CrateRadius) { // +0x172C
					if constexpr (Library::Points) {
						// LIBRARY Gamma5 Cloakable.Allowed=no (Ares 0.5): no bonus.
						if (!Library::Gamma5::Cloak_Allowed(techno)) {
							continue;
						}
					}
					techno->Cloakable = true;
				}
			}
		}
		break;
	case Powerup::Veteran:
		// Everything trainable on the map within CrateRadius goes up one
		// rank per whole step of the argument (a rookie below 0 goes to 0).
		for (int i = 0; i < TechnoClass::Array.Count; ++i) {
			TechnoClass * const techno = TechnoClass::Array.Items[i];
			if (techno != nullptr && techno->IsOnMap && Has_Flag(techno, AbstractFlag::Techno)) {
				if (Distance_From(Floor_Centre(*this), techno) < rules.CrateRadius
					&& techno->GetTechnoType()->Trainable && 0.0 < argument) {
					int step = 0;
					do {
						VeterancyStruct & rank = techno->Veterancy;
						if (rank.IsVeteran()) { // 0x74FF90
							rank.SetElite(true); // 0x7500B0
						}
						if (rank.IsRookie()) { // 0x74FFC0
							rank.SetVeteran(true); // 0x750090
						}
						if (rank.IsNegative()) { // 0x74FFF0
							rank.Reset(); // 0x750080
						}
						++step;
					} while (static_cast<double>(step) < argument);
				}
			}
		}
		if (foot->Owner->IsControlledByCurrentPlayer()) {
			VocClass::PlayAt(rules.CratePromoteSound, Floor_Centre(*this)); // +0x1FC
		}
		// The executable's call sits in the shared tail 0x4832F0 (the case
		// pushes its sound at 0x482B81 and jumps there); Ghidra made a
		// function of 0x482B80, a byte inside this case (wave 25b: kind d).
		break;
	case Powerup::HealBase:
		if (foot->Owner->IsControlledByCurrentPlayer()) {
			VocClass::PlayAt(rules.HealCrateSound, Floor_Centre(*this)); // +0x718
		}
		// Everything of the collector's house in the logic list is healed
		// to full strength (negative damage, C4Warhead). Quirk kept: the
		// Techno flag tested is the collector's, not the object's.
		for (int i = 0; i < LogicClass::Instance.Count; ++i) { // 0x87F77C
			ObjectClass * const object = LogicClass::Instance.Items[i];
			if (object != nullptr && Has_Flag(foot, AbstractFlag::Techno) && object->GetOwningHouse() == foot->Owner) { // slot 15
				int damage = object->Health - object->GetType()->Strength; // +0x6C; slot 34; +0xA0
				if constexpr (Library::Points) {
					// LIBRARY Delta6 HealBaseNoScatter= (Phobos 0.6): not
					// hit for 0 at full strength (no scatter).
					if (Library::Delta6::Heal_Base_Skips(damage)) {
						continue;
					}
				}
				object->ReceiveDamage(&damage, 0, rules.C4Warhead, nullptr, true, true, nullptr);
			}
		}
		break;
	case Powerup::ICBM: {
		// The first superweapon type of action 0x14.
		SuperWeaponTypeClass * const type = SuperWeaponTypeClass::FindFirstOfAction(0x14); // 0x6CEEB0
		HouseClass * const owner = foot->Owner;
		for (int i = 0; i < owner->Supers.Count; ++i) {
			if (owner->Supers.Items[i]->Type->Type == 0) { // +0x28; +0xB4
				// Quirk kept: the super granted is the one at the type's
				// index, not the one found. Without such a type the
				// executable reads the null's ArrayIndex (a fault).
				if constexpr (Fixes::Enabled) {
					// FIX CrateICBMNoType: the executable reads the
					// ArrayIndex of the superweapon type of action 0x14
					// without looking whether there is one (a fault); this
					// grants nothing then.
					if (type == nullptr) {
						break;
					}
				}
				SuperClass * const super = owner->Supers.Items[type->ArrayIndex]; // +0x98
				if (super->Grant(true, false, false) && foot->IsOwnedByCurrentPlayer) { // 0x6CB560; +0x41A
					TabClass::Instance.AddCameo(AbstractType::Special, type->ArrayIndex); // 0x6A6300
				}
				break;
			}
		}
		break;
	}
	case Powerup::Armor:
	case Powerup::Firepower: {
		// Everything within CrateRadius with its multiplier still 1.0 gets
		// the argument as its multiplier (the product with 1.0 is exact);
		// the EVA speaks when one of them is the player's.
		bool const armor = powerup == Powerup::Armor;
		for (int i = 0; i < TechnoClass::Array.Count; ++i) {
			TechnoClass * const techno = TechnoClass::Array.Items[i];
			if (techno != nullptr && Has_Flag(techno, AbstractFlag::Techno)) {
				double & multiplier = armor ? techno->ArmorMultiplier : techno->FirepowerMultiplier; // +0x158, +0x160
				if (Distance_From(Floor_Centre(*this), techno) < rules.CrateRadius && multiplier == 1.0) {
					multiplier = argument * multiplier;
					if (techno->GetOwningHouse()->IsControlledByCurrentPlayer()) {
						played = true;
					}
				}
			}
		}
		if (played) {
			VoxClass::Play(armor ? "EVA_UnitArmorUpgraded" : "EVA_UnitFirePowerUpgraded", -1, -1); // 0x752700
		}
		if (foot->Owner->IsControlledByCurrentPlayer()) {
			VocClass::PlayAt(armor ? rules.CrateArmourSound : rules.CrateFireSound, Floor_Centre(*this)); // +0x1F0, +0x1EC
		}
		break;
	}
	case Powerup::Speed:
		// The same for the speed of every foot that is not an aircraft;
		// here the EVA speaks for one of a house in the player's control.
		for (int i = 0; i < TechnoClass::Array.Count; ++i) {
			TechnoClass * const techno = TechnoClass::Array.Items[i];
			if (techno != nullptr && Has_Flag(techno, AbstractFlag::Foot)) {
				FootClass * const mover = static_cast<FootClass *>(techno);
				if (Distance_From(Floor_Centre(*this), mover) < rules.CrateRadius && mover->SpeedMultiplier == 1.0
					&& mover->WhatAmI() != AbstractType::Aircraft) {
					mover->SpeedMultiplier = argument * mover->SpeedMultiplier;
					if (mover->Owner->IsInPlayerControl) { // +0x1ED
						played = true;
					}
				}
			}
		}
		if (played) {
			VoxClass::Play("EVA_UnitSpeedUpgraded", -1, -1);
		}
		if (foot->Owner->IsControlledByCurrentPlayer()) {
			VocClass::PlayAt(rules.CrateSpeedSound, Floor_Centre(*this)); // +0x1F4
		}
		break;
	default:
		// Invulnerability, IonStorm and Pod do nothing but their animation.
		break;
	}

	// 0x81DAD8; past the table the word at 0x81DB24, "spec" (the start
	// of the string "special_2"), an index far past the anim types.
	int const anim = powerup < Powerups::Count ? Powerups::Anims[powerup] : 0x63657073;
	if (anim != -1) {
		CoordStruct above = Floor_Centre(*this);
		above.Z += 200;
		GameNew<AnimClass>(AnimTypeClass::Array.Items[anim], above, 0, 1, 0x600u, 0, false);
	}
	return true;
}
