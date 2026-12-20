// HouseClass: where the computer houses aim their superweapons, and the
// spy planes they send (wave 14b, middle range). Written from the
// pseudocode and the disassembly.

#include "house/houseclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "factory/factoryclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha3.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"
#include "super/superclass.h"
#include "team/quarry.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

bool IsZeroCell(CellStruct const & cell)
{
	// CellStruct's operator== 0x50E470 against the zero cell at 0xA8EF98.
	return cell.X == 0 && cell.Y == 0;
}

// The cell of a coordinate: each part divided by 256, toward zero (the
// compiler's signed shift with the bias added).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

CellStruct Offset(CellStruct const & cell, int spread)
{
	CellStruct const & step = Unsorted::CellSpreadTable[spread];
	return CellStruct{static_cast<short>(cell.X + step.X), static_cast<short>(cell.Y + step.Y)};
}

template<class T>
bool Contains(DynamicVectorClass<T> const & vector, T const & item)
{
	for (int i = 0; i < vector.Count; ++i) {
		if (vector.Items[i] == item) {
			return true;
		}
	}
	return false;
}

// What the enemy's techno is worth to the ion cannon (the AIIonCannon
// values for the house's difficulty, read without a bounds check as the
// original does); 1 for an aircraft or anything else.
int IonCannonValue(TechnoClass * techno, int difficulty)
{
	RulesClass const & rules = *RulesClass::Instance;
	switch (techno->WhatAmI()) {
	case AbstractType::Unit: {
		UnitTypeClass const * const type = static_cast<UnitClass *>(techno)->Type; // +0x6C4
		if (type->Harvester) { // +0xE0E
			return rules.AIIonCannonHarvesterValue.Items[difficulty]; // +0x1240
		}
		// BuildConst holds BuildingTypeClass pointers; DeploysInto (+0x404)
		// is compared against each of them.
		if (Contains(rules.BuildConst, type->DeploysInto)) { // +0x8B0
			return rules.AIIonCannonMCVValue.Items[difficulty]; // +0x125C
		}
		if (type->Passengers < 1) { // +0x5E0
			return 2;
		}
		return rules.AIIonCannonAPCValue.Items[difficulty]; // +0x1278
	}
	case AbstractType::Building: {
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(techno)->Type; // +0x520
		if constexpr (Library::Points) {
			// LIBRARY Beta4 AISWTargetingSpecialValue= (NPatch Extended):
			// over every other trait.
			int special = 0;
			if (Library::Beta4::Special_Target_Value(type, difficulty, &special)) {
				return special;
			}
		}
		if (type->Factory == AbstractType::BuildingType) { // +0xEB8
			return rules.AIIonCannonConYardValue.Items[difficulty]; // +0x1198
		}
		if (type->Factory == AbstractType::UnitType && !type->Naval) { // +0xCCE
			return rules.AIIonCannonWarFactoryValue.Items[difficulty]; // +0x11B4
		}
		if (type->Drain < type->Power) { // +0xEE4, +0xEE0
			return rules.AIIonCannonPowerValue.Items[difficulty]; // +0x11D0
		}
		if (type->IsBaseDefense) { // +0x1706
			return rules.AIIonCannonBaseDefenseValue.Items[difficulty]; // +0x1294
		}
		// LIBRARY Beta4 (NPatch Extended): these three no longer rated.
		if (type->IsPlug && (!Library::Points || Library::Beta4::Old_Special_Targets())) { // +0x154D
			return rules.AIIonCannonPlugValue.Items[difficulty]; // +0x12B0
		}
		if (type->IsTemple && (!Library::Points || Library::Beta4::Old_Special_Targets())) { // +0x154C
			return rules.AIIonCannonTempleValue.Items[difficulty]; // +0x12E8
		}
		if (type->HoverPad && (!Library::Points || Library::Beta4::Old_Special_Targets())) { // +0x154E
			return rules.AIIonCannonHelipadValue.Items[difficulty]; // +0x12CC
		}
		if (Contains(rules.BuildTech, const_cast<BuildingTypeClass *>(type))) { // +0x920
			return rules.AIIonCannonTechCenterValue.Items[difficulty]; // +0x11EC
		}
		return 4;
	}
	case AbstractType::Infantry: {
		InfantryTypeClass const * const type = static_cast<InfantryClass *>(techno)->Type; // +0x6C0
		if (type->Engineer) { // +0xEC3
			return rules.AIIonCannonEngineerValue.Items[difficulty]; // +0x1208
		}
		if (type->VehicleThief) { // +0xEC6
			return rules.AIIonCannonThiefValue.Items[difficulty]; // +0x1224
		}
		return 2;
	}
	default:
		return 1;
	}
}

} // namespace

// gamemd 0x50D170 HouseClass::PickTargetByType(CellStruct *, QuarryType) const
CellStruct * HouseClass::PickTargetByType(CellStruct * result, int quarry) const
{
	unsigned const threat = QuarryToThreat(quarry); // 0x645BB0
	// The first team the house owns. The search stops at it; when none
	// matches, the last team looked at is checked again and fails.
	TeamClass * team = nullptr;
	for (int i = 0; i < TeamClass::Array.Count; ++i) { // 0x8B40EC, 0x8B40F8
		team = TeamClass::Array.Items[i];
		if (team->Owner == this) { // +0x2C
			break;
		}
	}
	if (team == nullptr || team->Owner != this) {
		*result = CellStruct{0, 0};
		return result;
	}
	FootClass * const leader = team->FetchLeader();
	if constexpr (Fixes::Enabled) {
		// FIX HouseTargetNoLeader: an empty team has no leader, and the
		// executable asks the null pointer (a fault); this answers the
		// zero cell.
		if (leader == nullptr) {
			*result = CellStruct{0, 0};
			return result;
		}
	}
	CoordStruct where{};
	AbstractClass * const target = leader->GreatestThreat(threat, leader->GetCoords(&where), true); // slots 18, 241
	if (target == nullptr) {
		*result = CellStruct{0, 0};
		return result;
	}
	CoordStruct at{};
	*result = CellOf(*target->GetCoords(&at));
	return result;
}

// gamemd 0x509F60 HouseClass::Fire_GenMutator(SuperClass *)
void HouseClass::Fire_GenMutator(SuperClass * super)
{
	if (!IsZeroCell(PreferredTargetCell)) { // +0x54F0
		return;
	}
	CellStruct best{0, 0};
	int bestCount = 0;
	DynamicVectorClass<InfantryClass *> const & infantry = InfantryClass::Array; // 0xA83DE8
	for (int i = infantry.Count - 1; i >= 0; --i) {
		InfantryClass * const soldier = infantry.Items[i];
		if (soldier->InLimbo) { // +0x81
			continue;
		}
		bool const onBridge = soldier->OnBridge; // +0x8C
		CellClass * const centre = soldier->GetCell(); // slot 111
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9): the AI's requirements and extras.
			if (Library::Gamma7::AI_Skips(this, soldier, &centre->MapCoords)) {
				continue;
			}
		}
		int count = 0;
		// Quirk: ten cells, one more than the nine of a spread of 1
		// (CellSpread::NumCells[1]); the tenth is the first of the next
		// ring.
		for (int spread = 0; spread < 10; ++spread) {
			CellClass * const cell = MapClass::Instance.GetCellAt(Offset(centre->MapCoords, spread)); // +0x24
			for (ObjectClass * object = cell->GetInfantry(onBridge); object != nullptr;) {
				// IsAlliedWith(HouseClass const *) inlined: an object without
				// a house counts.
				// LIBRARY Gamma7 (Ares 0.9, Type 1): no cloaked one.
				if (!IsAlliedWith(object->GetOwningHouse()) && !object->IsInAir() // slots 15, 21
					&& !(Library::Points && Library::Gamma7::Hidden_Target(object))) {
					++count;
				}
				object = object->NextObject; // +0x30
				if (object == nullptr || object->WhatAmI() != AbstractType::Infantry) {
					break;
				}
			}
		}
		if (count > bestCount) {
			best = centre->MapCoords;
			bestCount = count;
		}
	}
	if (bestCount == 0 || IsZeroCell(best)) {
		return;
	}
	if (MapClass::Instance.IsWithinUsableArea(best, true)) { // 0x578460
		Fire_SW(Supers.FindItemIndex(super), best); // +0x254 slot 4
	}
}

// gamemd 0x50A150 HouseClass::Fire_PsyDom(SuperClass *)
void HouseClass::Fire_PsyDom(SuperClass * super)
{
	if (PsyDom::Active() || EnemyHouseIndex == -1) { // 0x53B400, +0x5600
		return;
	}
	if (!IsZeroCell(PreferredTargetCell)) { // +0x54F0
		return;
	}
	CellStruct best{0, 0};
	int bestCount = 0;
	for (int i = FootClass::Array.Count - 1; i >= 0; --i) { // 0x8B3DC0
		FootClass * const foot = FootClass::Array.Items[i];
		if (foot->InLimbo) { // +0x81
			continue;
		}
		CellClass * const centre = foot->GetCell(); // slot 111
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9): the AI's requirements and extras.
			if (Library::Gamma7::AI_Skips(this, foot, &centre->MapCoords)) {
				continue;
			}
		}
		int count = 0;
		// Quirk: 38 cells, one more than the 37 of a spread of 3.
		for (int spread = 0; spread < 38; ++spread) {
			CellClass * const cell = MapClass::Instance.GetCellAt(Offset(centre->MapCoords, spread));
			for (ObjectClass * object = cell->FirstObject; // +0xE4
				 object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
				 object = object->NextObject) {
				// LIBRARY Gamma7 (Ares 0.9, Type 1): no cloaked one.
				if (!IsAlliedWith(object->GetOwningHouse()) && !object->IsInAir()
					&& static_cast<TechnoClass *>(object)->CanBePermaMindControlled() // 0x53C450
					&& !(Library::Points && Library::Gamma7::Hidden_Target(object))) {
					++count;
				}
			}
		}
		if (count > bestCount) {
			best = centre->MapCoords;
			bestCount = count;
		}
	}
	if (bestCount == 0 || IsZeroCell(best)) {
		return;
	}
	if (MapClass::Instance.IsWithinUsableArea(best, true)) {
		Fire_SW(Supers.FindItemIndex(super), best);
	}
}

// gamemd 0x509CD0 HouseClass::Fire_ParaDrop(SuperClass *)
void HouseClass::Fire_ParaDrop(SuperClass * super)
{
	// The enemy house, read unchecked from HouseClass::Array; -1 takes the
	// house itself.
	HouseClass const * target = this;
	bool known = EnemyHouseIndex != -1; // +0x5600
	if constexpr (Fixes::Enabled) {
		// FIX HouseParaDropEnemyBound: the executable reads
		// HouseClass::Array at any index but -1 unchecked (past the array:
		// garbage); this takes the house itself for an index outside it.
		known = known && EnemyHouseIndex >= 0 && EnemyHouseIndex < HouseClass::ArrayCount;
	}
	if (known) {
		target = HouseClass::ArrayItems[EnemyHouseIndex]; // 0xA8022C
	}
	CellStruct cell = PreferredTargetCell; // +0x54F0
	if (IsZeroCell(cell)) {
		if (PreferredTargetType == 1) { // +0x54EC, QuarryType Anything
			CellStruct const base = IsZeroCell(target->BaseCenter) ? target->BaseSpawnCell : target->BaseCenter; // +0x5494, +0x5490
			CellStruct const closeTo{0, 0};
			CellStruct found;
			MapClass::Instance.NearByLocation(found, base, 0, -1, static_cast<MovementZone>(0), false, 5, 5, false,
				false, false, true, closeTo, false, false); // 0x56DC20 on 0x87F7E8
			cell = CellStruct{static_cast<short>(found.X + 2), static_cast<short>(found.Y + 2)};
		} else {
			PickTargetByType(&cell, PreferredTargetType); // 0x50D170
		}
	}
	if (IsZeroCell(cell)) {
		return;
	}
	Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
}

// gamemd 0x509E00 HouseClass::Fire_LightningStorm(SuperClass *)
void HouseClass::Fire_LightningStorm(SuperClass * super)
{
	if (LightningStorm::IsActive() || EnemyHouseIndex == -1) { // 0x53A100, +0x5600
		return;
	}
	CellStruct cell = PreferredTargetCell; // +0x54F0
	if (IsZeroCell(cell)) {
		if (PreferredTargetType == 1) { // +0x54EC
			PickIonCannonTarget(&cell); // 0x50CBF0
		} else {
			PickTargetByType(&cell, PreferredTargetType); // 0x50D170
		}
	}
	if (!IsZeroCell(cell)) {
		Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
	}
}

// gamemd 0x5098F0 HouseClass::AI_TryFireSW()
void HouseClass::AI_TryFireSW()
{
	if (IsControlledByHuman()) { // 0x50B730 in line: +0x1EC, +0x1ED; SessionClass::Instance.GameMode
		return;
	}
	for (int i = 0; i < Supers.Count; ++i) { // +0x264, read each time round
		SuperClass * const super = Supers.Items[i]; // +0x258
		if (super == nullptr || !super->IsReady) { // +0x6F
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha3 AITargetingType (1.06): the AI fires a clone as
			// it fires the kind its AITargetingType names (gamemd: never, its
			// kind is none).
			int const kind = Library::Alpha3::AI_Kind(super->Type);
			if (kind != -1) {
				Library::Alpha3::AI_Fire_As(this, super, kind);
				continue;
			}
			// LIBRARY Gamma2 SW.AITargeting= (Ares 0.2): the weapon's mode,
			// not its kind.
			if (Library::Gamma2::AI_Fire(this, super)) {
				continue;
			}
		}
		switch (super->Type->Type) { // +0x28, +0xB4
		case 0: { // Nuke
			if (EnemyHouseIndex == -1) { // +0x5600
				break;
			}
			CellStruct cell = PreferredTargetCell; // +0x54F0
			if (IsZeroCell(cell)) {
				if (PreferredTargetType == 1) { // +0x54EC
					PickIonCannonTarget(&cell); // 0x50CBF0
				} else {
					PickTargetByType(&cell, PreferredTargetType); // 0x50D170
				}
			}
			if (!IsZeroCell(cell)) {
				Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
			}
			break;
		}
		case 2: // LightningStorm
			Fire_LightningStorm(super);
			break;
		case 5:  // ParaDrop
		case 6:  // AmerParaDrop
		case 8:  // SpyPlane
		case 11: // PsychicReveal
			Fire_ParaDrop(super);
			break;
		case 7: // PsychicDominator
			Fire_PsyDom(super);
			break;
		case 9: // GeneticMutator
			Fire_GenMutator(super);
			break;
		case 10: { // ForceShield
			CellStruct cell = PreferredDefensiveCell2; // +0x54F8
			if (IsZeroCell(cell)) {
				if (IsZeroCell(PreferredDefensiveCell) // +0x54F4
					|| PreferredDefensiveCellStartTime + RulesClass::Instance->AISuperDefenseFrames // +0x54FC; +0xEE0
						<= Unsorted::CurrentFrame) { // 0xA8ED84
					break;
				}
				cell = PreferredDefensiveCell;
			}
			if (!IsZeroCell(cell)) {
				Fire_SW(Supers.FindItemIndex(super), cell); // +0x254 slot 4; 0x4FAE50
			}
			break;
		}
		default:
			break;
		}
	}
}

// gamemd 0x50CBF0 HouseClass::PickIonCannonTarget(CellStruct *) const
//
// Every techno of TechnoClass::Array is weighed. One of the enemy house is
// worth at least 1 (IonCannonValue above) and is eligible when it is on
// the ground layer, alive and out of limbo, or else, for a house of the
// hard difficulty (0), when some factory of FactoryClass::Array is making
// it at a rate and is not suspended (every factory is asked). Any techno
// whose cell is outside the usable area is worth 0, and a cloaked one
// (CloakState 2) or a building fully translucent (Translucency 15) - of
// any house, eligible or not - is worth a draw of Scenario's Random from
// 0 to the best so far + 10. An eligible techno worth more than the best
// starts the list again; one worth the best joins it (so one worth 0
// joins while the best is 0). The cell of a random member of the list is
// the answer.
CellStruct * HouseClass::PickIonCannonTarget(CellStruct * result) const
{
	// HouseClass::Array at EnemyHouseIndex, read unchecked (index -1, no
	// enemy, reads the word before the storage).
	HouseClass * enemy = nullptr;
	bool known = true;
	if constexpr (Fixes::Enabled) {
		// FIX HouseIonTargetEnemyBound: the executable reads
		// HouseClass::Array at EnemyHouseIndex unchecked (index -1 reads
		// the word before the storage: garbage); this leaves no enemy for
		// an index outside the array (no techno is eligible, the random
		// draws for the cloaked ones are still made).
		known = EnemyHouseIndex >= 0 && EnemyHouseIndex < HouseClass::ArrayCount;
	}
	if (known) {
		enemy = HouseClass::ArrayItems[EnemyHouseIndex]; // 0xA8022C
	}
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	DynamicVectorClass<TechnoClass *> picks;
	int best = 0;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC78
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		int value = 0;
		bool eligible = false;
		// (Without the fix the owner is compared whatever was read.)
		if ((!Fixes::Enabled || enemy != nullptr) && techno->Owner == enemy) { // +0x21C
			if (techno->InWhichLayer() == Layer::Ground && techno->IsAlive && !techno->InLimbo) { // slot 30, +0x90, +0x81
				eligible = true;
			} else if (AIDifficulty == 0) { // +0x184
				for (int f = 0; f < FactoryClass::Array.Count; ++f) { // 0xA83E34, 0xA83E40
					FactoryClass * const factory = FactoryClass::Array.Items[f];
					if (factory->GetObject() == techno && factory->Production.Rate != 0 // 0x4CA160, +0x38
						&& !factory->IsSuspended) { // +0x70
						eligible = true;
					}
				}
			}
			value = IonCannonValue(techno, AIDifficulty);
		}
		CoordStruct where{};
		if (!MapClass::Instance.IsWithinUsableArea(CellOf(*techno->GetCoords(&where)), true)) { // slot 18, 0x578460
			value = 0;
		}
		if (techno->CloakState == 2 // +0x220
			|| (techno->WhatAmI() == AbstractType::Building
				&& static_cast<BuildingClass *>(techno)->Translucency == 0xF)) { // +0x6ED
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): never a target.
				if (Library::Gamma1::Skip_Cloaked_Targets()) {
					continue;
				}
			}
			value = random.RandomRanged(0, best + 10); // 0x65C7E0
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9): the AI's requirements and extras.
			if (Library::Gamma7::AI_Skips(this, techno, nullptr)) {
				continue;
			}
		}
		if (!eligible) {
			continue;
		}
		if (value > best) {
			picks.Clear();
			picks.AddItem(techno);
			best = value;
		} else if (value == best) {
			picks.AddItem(techno);
		}
	}
	if (picks.Count > 0) {
		TechnoClass * const chosen = picks.Items[random.RandomRanged(0, picks.Count - 1)];
		if (chosen != nullptr) {
			CoordStruct where{};
			*result = CellOf(*chosen->GetCoords(&where));
			return result;
		}
	}
	*result = CellStruct{0, 0};
	return result;
}

// gamemd 0x65EAB0 HouseClass::SendSpyPlanes(int, int, Mission, AbstractClass *, ObjectClass *)
int HouseClass::SendSpyPlanes(int aircraftTypeIndex, int count, Mission mission, AbstractClass * target,
	AbstractClass * destination)
{
	AircraftTypeClass * const type = AircraftTypeClass::Array.Items[aircraftTypeIndex]; // 0xA8B21C
	int made = 0;
	if (count <= 0) {
		return made;
	}
	do {
		++Unsorted::ScenarioInit; // 0xA8E7AC
		ObjectClass * const object = type->CreateObject(this); // slot 35
		--Unsorted::ScenarioInit;
		if (object == nullptr) {
			return made;
		}
		TechnoClass * const aircraft = static_cast<TechnoClass *>(object);
		aircraft->Spawned = true; // +0x3D4
		int edge = StartingEdge; // +0x1E0
		if (edge < 0 || edge > 3) {
			edge = GetEdge(); // 0x50DA80
		}
		// A cell on the edge for a Winged object (speed type 4), checked,
		// zone 0, with the zero cell at 0xB04C38 as the place and the
		// fallback.
		CellStruct const none{InitialValues::g_b04c38, InitialValues::g_b04c3a};
		CellStruct buffer{0, 0};
		CellStruct const cell
			= *MapClass::Instance.PickCellOnEdge(&buffer, edge, none, none, 4, true, MovementZone::Normal); // 0x4AA440
		aircraft->QueueMission(mission, false); // slot 122
		if (destination != nullptr) {
			aircraft->SetDestination(destination, true); // slot 288
		}
		if (target != nullptr) {
			aircraft->SetTarget(target); // slot 242
		}
		CoordStruct const at{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		++Unsorted::ScenarioInit;
		// LIBRARY Delta4 SpawnDistanceFromTarget= (Phobos 0.4).
		bool const placed
			= aircraft->Unlimbo(Library::Points ? Library::Delta4::Spawn_At(type, target, destination, at) : at,
				DirType::North); // slot 54
		--Unsorted::ScenarioInit;
		if (!placed) {
			// The deleting destructor (slot 8 with 1). Quirk kept: the
			// answer is one less than the aircraft placed so far.
			delete aircraft;
			return made - 1;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 SpawnHeight= (Phobos 0.4).
			Library::Delta4::Spawn_Height(aircraft);
		}
		aircraft->NextMission(); // slot 123
		++made;
	} while (made < count);
	return made;
}
