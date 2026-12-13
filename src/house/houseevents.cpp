// HouseClass: what the house hears about its objects (an attack on a
// building, a new object, a powered centre gained or lost), the
// capture-the-flag bookkeeping and a few lookups.

#include "house/houseclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

namespace {

// The zero cell at 0xA8EF98: "no cell".
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0;
}

// Whether the player hears about `house` (in line wherever it is used): in
// a campaign a house a human plays or controls, otherwise the player's own
// house.
bool PlayerHears(HouseClass const * house)
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return house->IsHumanPlayer || house->IsInPlayerControl; // +0x1EC, +0x1ED
	}
	return house == HouseClass::CurrentPlayer; // 0xA83D4C
}

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (in line).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

} // namespace

// gamemd 0x4F9B50 HouseClass::MakeAlly(int, bool)
void HouseClass::MakeAlly(int index, bool announce)
{
	MakeAlly(ArrayItems[index], announce); // 0xA8022C, unchecked; 0x4F9B70
}

// gamemd 0x4F9F70 HouseClass::MakeEnemy(int, bool)
void HouseClass::MakeEnemy(int index, bool announce)
{
	MakeEnemy(ArrayItems[index], announce); // 0xA8022C, unchecked; 0x4F9F90
}

// gamemd 0x4F6E70 HouseClass::GetStoragePercentage()
double HouseClass::GetStoragePercentage() const
{
	// The ore held, truncated by the compiler helper (0x7C5F00; only the
	// low word of its answer is tested): nothing held is 0.
	if (FPU::Ftol(OwnedTiberium.GetTotalAmount()) == 0) { // +0x2FC; 0x6C9650
		return 0.0; // 0x7E2800
	}
	// Quirk kept: the amount is divided by TotalStorage without a test
	// (no capacity gives an infinite share). The x87 division keeps
	// extended precision; a double here.
	return static_cast<double>(OwnedTiberium.GetTotalAmount()) / static_cast<double>(TotalStorage); // +0x310
}

// gamemd 0x4F83C0 HouseClass::GetFactoryProducing(TechnoTypeClass const *) const
FactoryClass * HouseClass::GetFactoryProducing(TechnoTypeClass const * type) const
{
	for (int i = 0; i < FactoryClass::Array.Count; ++i) { // 0xA83E40
		FactoryClass * const factory = FactoryClass::Array.Items[i]; // 0xA83E34
		if (factory->Owner != this || factory->GetObject() == nullptr) { // +0x6C; 0x4CA160
			continue;
		}
		if (factory->GetObject()->GetTechnoType() == type) { // asked again; slot 33
			return factory;
		}
	}
	return nullptr;
}

// gamemd 0x4FD060 HouseClass::FindBuildingOfType(int, int)
BuildingClass * HouseClass::FindBuildingOfType(int typeIndex, int zone)
{
	if (OwnedBuildingTypes.GetItemCount(typeIndex) <= 0) { // +0x5500; 0x49FAE0
		return nullptr;
	}
	for (int i = 0; i < Buildings.Count; ++i) { // +0x78
		BuildingClass * const building = Buildings.Items[i]; // +0x6C
		if (building == nullptr || building->InLimbo) { // +0x81
			continue;
		}
		// The type's place in BuildingTypeClass::Array, searched for in
		// line (-1 when it is not there).
		int index = -1;
		for (int j = 0; j < BuildingTypeClass::ArrayCount; ++j) { // 0xA83C78
			if (BuildingTypeClass::ArrayItems[j] == building->Type) { // 0xA83C6C; +0x520
				index = j;
				break;
			}
		}
		if (index != typeIndex) {
			continue;
		}
		if (zone == -1) {
			return building;
		}
		CoordStruct coords;
		if (WhichZone(*building->GetCoords(&coords)) == zone) { // slot 18; 0x4FFB20
			return building;
		}
	}
	return nullptr;
}

// gamemd 0x50E010 HouseClass::RegainedPoweredCenter(TechnoTypeClass *) (?)
void HouseClass::RegainedPoweredCenter(TechnoTypeClass * type)
{
	if (++PoweredUnitCenters != 1 || type == nullptr) { // +0x2D8
		return;
	}
	bool woken = false;
	for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->Owner == this && techno->GetTechnoType() == type && !techno->InLimbo) { // +0x21C; slot 33; +0x81
			techno->Reactivate(); // 0x70FBE0
			woken = true;
		}
	}
	if (woken && Game::IsActive && PlayerHears(this) && Unsorted::ScenarioInit == 0) { // 0xA8E9A0; 0xA8E7AC
		VoxClass::Play("EVA_RobotTanksBackOnline"); // 0x824FE4
	}
}

// gamemd 0x50E0E0 HouseClass::LostPoweredCenter(TechnoTypeClass *)
void HouseClass::LostPoweredCenter(TechnoTypeClass * type)
{
	if (--PoweredUnitCenters != 0 || type == nullptr) { // +0x2D8
		return;
	}
	bool stopped = false;
	for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->Owner == this && techno->GetTechnoType() == type && !techno->InLimbo) { // +0x21C; slot 33; +0x81
			techno->Deactivate(); // 0x70FC90
			stopped = true;
		}
	}
	if (stopped && Game::IsActive && PlayerHears(this) && Unsorted::ScenarioInit == 0) { // 0xA8E9A0; 0xA8E7AC
		VoxClass::Play("EVA_RobotTanksOffline"); // 0x824E4C
	}
}

// gamemd 0x4FBE40 HouseClass::UpdateFlagCoords(UnitClass*, DWORD)
bool HouseClass::UpdateFlagCoords(AbstractClass * holder, bool clearHome)
{
	if (holder == nullptr) {
		return false; // the home cell is left alone too
	}
	bool removed = false;
	if (holder->WhatAmI() == AbstractType::Unit) { // slot 11
		removed = static_cast<UnitClass *>(holder)->FlagRemove(); // 0x740E20
	} else {
		CoordStruct coords;
		CellStruct const cell = CellUnder(*holder->GetCoords(&coords)); // slot 18
		if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300 on 0x87F7E8
			removed = MapClass::Instance.GetCellAt(cell)->RemoveFlag(); // 0x5657A0, 0x483460
		}
	}
	if (removed && OurFlagCarrier == holder) { // +0x53DC
		OurFlagCarrier = nullptr;
	}
	if (clearHome && !IsZeroCell(OurFlagCoords)) { // +0x53E0
		MapClass::Instance.GetCellAt(OurFlagCoords)->OverlayTypeIndex = -1; // +0x44
		OurFlagCoords = CellStruct{0, 0};
	}
	return removed;
}

// gamemd 0x4FC060 HouseClass::PickedUpFlag(UnitClass*, DWORD)
bool HouseClass::PickedUpFlag(UnitClass * unit, bool clearHome)
{
	if (unit == nullptr || unit->InLimbo) { // +0x81
		return false;
	}
	UpdateFlagCoords(OurFlagCarrier, clearHome); // +0x53DC; 0x4FBE40
	unit->FlagAttach(Type->ArrayIndex); // +0x34, +0xB8; 0x740DF0
	OurFlagCarrier = unit;
	return true;
}

// gamemd 0x4FBF60 HouseClass::DroppedFlag(CellStruct *, UnitClass *)
bool HouseClass::DroppedFlag(CellStruct const & where, bool clearHome)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (!map.CoordinatesLegal(where)) { // 0x568300
		return false;
	}
	UpdateFlagCoords(OurFlagCarrier, clearHome); // +0x53DC; 0x4FBE40, its answer dropped
	CellStruct cell = where;
	bool placed = map.GetCellAt(cell)->PlaceFlag(Type->ArrayIndex); // 0x5657A0; +0x34, +0xB8; 0x483410
	if (!placed) {
		CellStruct found;
		map.NearByLocation(found, where, 1, -1, MovementZone::Normal, false, 1, 1, false, false, false, true,
			CellStruct{0, 0}, false, false); // 0x56DC20
		if (IsZeroCell(found)) { // CellStruct::operator== with 0xA8EF98
			return false;
		}
		cell = found;
		placed = map.GetCellAt(cell)->PlaceFlag(Type->ArrayIndex);
		if (!placed) {
			return false;
		}
	}
	OurFlagCarrier = map.GetCellAt(cell); // +0x53DC
	return placed;
}

// gamemd 0x50BD10 HouseClass::ReshroudMap()
void HouseClass::ReshroudMap()
{
	if (!SpySatActive) { // +0x577A
		MapClass::Instance.Reshroud(this); // 0x87F7E8; 0x577AB0
	}
}

// gamemd 0x43B5E0 HouseClass::PsiWarn(HouseClass *, AbstractClass *, BulletClass *, char const *) (?)
AnimClass * HouseClass::PsiWarn(HouseClass * house, AbstractClass * target, BulletClass * bullet, char const * animName)
{
	// The type array is indexed with the name's index unchecked: an
	// unknown name (-1, a mod without PSIWARN) reads the word before the
	// array as the type.
	int const index = AnimTypeClass::FindIndex(animName); // 0x427CB0
	AnimTypeClass * type = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX PsiWarnUnknownAnim: the executable indexes the animation
		// types with the name's index unchecked (an unknown name, -1,
		// reads the word before the array as a type); this gives no type,
		// and an animation without a type takes itself off at once
		// (AnimClass's constructor).
		type = index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr;
	} else {
		type = AnimTypeClass::ArrayItems[index]; // 0x8B4154
	}
	CoordStruct coords;
	target->GetCoords(&coords); // slot 18
	// The executable takes the null answer of a failed allocation on,
	// unchecked: the calls below go through it (a fault).
	AnimClass * const anim = GameNew<AnimClass>(type, coords, 0, 1, 0x600u, 0, false); // 0x421EA0
	if constexpr (Fixes::Enabled) {
		// FIX PsiWarnNoMemory: the executable attaches the bullet and the
		// house to the null answer of a failed animation allocation (a
		// fault); this answers null.
		if (anim == nullptr) {
			return nullptr;
		}
	}
	anim->SetAttachedBullet(bullet); // 0x424C90
	anim->SetOwnerHouse(house); // 0x424CA0
	anim->Invisible = true; // +0x19D
	return anim;
}

// gamemd 0x4F93E0 HouseClass::BuildingUnderAttack(BuildingClass*)
void HouseClass::BuildingUnderAttack(BuildingClass * building)
{
	if (building != nullptr && building->IsStrange()) { // slot 32
		return;
	}
	bool const heard = PlayerHears(this);
	// A house allied to the player (the player's bit in this house's
	// Allies, or the same index); in a multiplayer game not when the
	// building's owner is a passive country.
	HouseClass const * const player = CurrentPlayer;
	bool ally = false;
	if (player != nullptr && player != this) {
		int const index = player->ArrayIndex; // +0x30
		if (index == ArrayIndex || (index != -1 && (Allies & (1u << (index & 0x1F))) != 0)) { // +0x5788
			// The executable reads the owner only in a multiplayer game,
			// through the building unchecked; a null building counts as
			// a passive one here.
			ally = SessionClass::Instance.GameMode == 0
				|| (building != nullptr && !building->Owner->Type->MultiplayPassive); // +0x21C; +0x34; +0x1A6
		}
	}
	// The executable takes the building's position unchecked in each
	// branch below; without a building nothing is reported here.
	if (building != nullptr) {
		CoordStruct coords;
		if (heard) {
			BuildingTypeClass const * const type = building->Type; // +0x520
			if (type != nullptr && type->UndeploysInto != nullptr && type->ResourceGatherer) { // +0x408; +0x5EC
				bool quiet = false;
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 Malicious= (Ares 0.2): no announcement.
					quiet = Library::Gamma2::Miner_Alert_Quiet();
				}
				if (RadarEventClass::Create(4, CellUnder(*building->GetCoords(&coords))) && !quiet) { // slot 18; 0x65FA70
					VoxClass::Play("EVA_OreMinerUnderAttack"); // 0x824784
				}
			} else if (RadarEventClass::Create(3, CellUnder(*building->GetCoords(&coords)))) {
				VoxClass::Play("EVA_OurBaseIsUnderAttack"); // 0x824768
				VocClass::PlayGlobal(RulesClass::Instance->BaseUnderAttackSound, 0x2000, 1.0f); // +0x184; 0x750920
			}
		} else if (ally && RadarEventClass::Create(0x10, CellUnder(*building->GetCoords(&coords)))) {
			VoxClass::Play("EVA_OurAllyIsUnderAttack"); // 0x82474C
			VocClass::PlayGlobal(RulesClass::Instance->BaseUnderAttackSound, 0x2000, 1.0f); // +0x184
		}
	}
	// The count is read again after every tag.
	for (int i = 0; i < RelatedTags.Count; ++i) { // +0x48
		RelatedTags.Items[i]->RaiseEvent(6, nullptr, CellStruct{0, 0}, false, nullptr); // +0x3C; 0x6E53A0; the zero cell 0xA8EF98
	}
}

// gamemd 0x4FB6B0 HouseClass::RegisterJustBuilt(TechnoClass*)
void HouseClass::RegisterJustBuilt(TechnoClass * techno)
{
	IsBuiltSomething = true; // +0x246
	TechnoTypeClass * const type = techno->GetTechnoType(); // slot 33
	int sound = -1;
	// The last of each kind built, and its count unless DontScore (+0xC9F).
	// The fields at +0x274 and +0x278 carry YRpp's names
	// LastBuiltAircraftType and LastBuiltVehicleType: a vehicle's index is
	// kept at +0x274, an aircraft's at +0x278.
	switch (techno->WhatAmI()) { // slot 11
	case AbstractType::Unit:
		LastBuiltAircraftType = type->GetArrayIndex(); // +0x274; slot 16
		if (!type->DontScore) {
			FactoryProducedUnitTypes.Increment(type->GetArrayIndex()); // +0x55B4; 0x49FA00
		}
		sound = RulesClass::Instance->CreateUnitSound; // +0x178
		break;
	case AbstractType::Aircraft:
		LastBuiltVehicleType = type->GetArrayIndex(); // +0x278
		if (!type->DontScore) {
			FactoryProducedAircraftTypes.Increment(type->GetArrayIndex()); // +0x55DC
		}
		sound = RulesClass::Instance->CreateAircraftSound; // +0x180
		break;
	case AbstractType::Building:
		LastBuiltBuildingType = type->GetArrayIndex(); // +0x26C
		if (!type->DontScore) {
			FactoryProducedBuildingTypes.Increment(type->GetArrayIndex()); // +0x55A0
		}
		break;
	case AbstractType::Infantry:
		LastBuiltInfantryType = type->GetArrayIndex(); // +0x270
		if (!type->DontScore) {
			FactoryProducedInfantryTypes.Increment(type->GetArrayIndex()); // +0x55C8
		}
		sound = RulesClass::Instance->CreateInfantrySound; // +0x17C
		break;
	default:
		break;
	}
	if (type->CreateSound != -1) { // +0x534
		sound = type->CreateSound;
	}
	if (sound != -1) {
		VocClass::PlayAt(sound, techno->Location); // +0x9C; 0x7509E0
	}
	RecheckTechTree = true; // +0x1FC
}
