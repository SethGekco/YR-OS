#include "library/gamma5.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/gamma11.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <climits>
#include <unordered_map>

// Not game functions: library Gamma 5, Ares 0.5; Tiberium storage, spill,
// remains, the explosive harvester, heal, damage and visceroids
// (new/tiberium; gamma5.h).

namespace Library {
namespace Gamma5 {

namespace {

// A type's keys: TiberiumSpill= (no), TiberiumRemains= (-1 not given: by
// TiberiumHeal= with [General] TiberiumHealEnabled=yes), the building's
// Refinery.UseStorage= (no), TiberiumProof= (-1 not given: yes but for
// soldiers, whose is gamemd's own key) and TiberiumTransmogrify= (INT_MIN
// not given: [General]'s).
struct TiberiumKeys
{
	bool Spill = false;
	int Remains = -1;
	bool UseStorage = false;
	int Proof = -1;
	int Transmogrify = INT_MIN;
};

// A [Tiberium] section's keys, each "not given" until read: Heal.Delay=
// (minutes; [General] TiberiumHeal), Heal.Step=, Heal.IStep=, Heal.UStep=
// ([General] RepairStep, IRepairStep, URepairStep), Damage= (Power / 10,
// at least 1) and Warhead= ([CombatDamage] C4Warhead).
struct OreKeys
{
	double HealDelay = -1.0;
	int HealStep = INT_MIN;
	int HealIStep = INT_MIN;
	int HealUStep = INT_MIN;
	int Damage = INT_MIN;
	bool WarheadGiven = false;
	WarheadTypeClass * Warhead = nullptr;
};

std::unordered_map<TechnoTypeClass const *, TiberiumKeys> Keys;
std::unordered_map<TiberiumClass const *, OreKeys> Ores;
std::unordered_map<TechnoClass const *, int> HealDue; // the frame of the next heal
bool HealEnabled = false;                          // [General] TiberiumHealEnabled
double HealMinutes = 1.13333;                      // [General] TiberiumHeal
int UnitRepairStep = INT_MIN;                      // [General] URepairStep (YR no longer reads it)
bool DamageEnabled = false;                        // [General] TiberiumDamageEnabled
WarheadTypeClass * ExplosiveWarhead = nullptr;     // [CombatDamage] TiberiumExplosiveWarhead

OreKeys const * Ore_Of(TiberiumClass const * ore)
{
	auto const found = Ores.find(ore);
	return found != Ores.end() ? &found->second : nullptr;
}

WarheadTypeClass * Read_Warhead(INIClass * ini, char const * section, char const * key, WarheadTypeClass * value)
{
	char name[0x40];
	if (ini->ReadString(section, key, "", name, sizeof(name)) <= 0) {
		return value;
	}
	return Platform_Stricmp(name, "none") == 0 ? nullptr : WarheadTypeClass::FindOrAllocate(name);
}

TiberiumKeys const * Keys_Of(TechnoTypeClass const * type)
{
	auto const found = Keys.find(type);
	return found != Keys.end() ? &found->second : nullptr;
}

bool Given(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	return ini->ReadString(section, key, "", value, sizeof(value)) > 0;
}

bool Spills(TechnoTypeClass const * type)
{
	TiberiumKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Spill;
}

bool Remains(TechnoTypeClass const * type)
{
	TiberiumKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->Remains != -1) {
		return keys->Remains != 0;
	}
	return HealEnabled && type->TiberiumHeal;
}

} // namespace

void Read_Tiberium_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Keys.erase(type);
	}
	char const * const section = type->ID;
	bool const spill = Given(ini, section, "TiberiumSpill");
	bool const remains = Given(ini, section, "TiberiumRemains");
	bool const storage = Given(ini, section, "Refinery.UseStorage");
	bool const proof = Given(ini, section, "TiberiumProof");
	bool const transmogrify = Given(ini, section, "TiberiumTransmogrify");
	if (!spill && !remains && !storage && !proof && !transmogrify) {
		return;
	}
	TiberiumKeys & keys = Keys[type];
	keys.Spill = ini->ReadBool(section, "TiberiumSpill", keys.Spill);
	if (remains) {
		keys.Remains = ini->ReadBool(section, "TiberiumRemains", false) ? 1 : 0;
	}
	if (type->WhatAmI() == AbstractType::BuildingType) {
		keys.UseStorage = ini->ReadBool(section, "Refinery.UseStorage", keys.UseStorage);
	}
	if (proof) {
		keys.Proof = ini->ReadBool(section, "TiberiumProof", true) ? 1 : 0;
	}
	if (transmogrify) {
		keys.Transmogrify = ini->ReadInteger(section, "TiberiumTransmogrify", 0);
	}
}

void Read_Tiberium(TiberiumClass const * ore, INIClass * ini)
{
	if (!In_Series() || ore == nullptr || ini == nullptr) {
		return;
	}
	Read_Chain_Keys(ore, ini);
	if (ini == CCINIClass::INI_Rules) {
		Ores.erase(ore);
	}
	char const * const section = ore->ID;
	char const * const names[] = {"Heal.Delay", "Heal.Step", "Heal.IStep", "Heal.UStep", "Damage", "Warhead"};
	bool any = false;
	for (char const * name : names) {
		any = any || Given(ini, section, name);
	}
	if (!any) {
		return;
	}
	OreKeys & keys = Ores[ore];
	if (Given(ini, section, "Heal.Delay")) {
		keys.HealDelay = ini->ReadDouble(section, "Heal.Delay", 0.0);
	}
	keys.HealStep = ini->ReadInteger(section, "Heal.Step", keys.HealStep);
	keys.HealIStep = ini->ReadInteger(section, "Heal.IStep", keys.HealIStep);
	keys.HealUStep = ini->ReadInteger(section, "Heal.UStep", keys.HealUStep);
	keys.Damage = ini->ReadInteger(section, "Damage", keys.Damage);
	if (Given(ini, section, "Warhead")) {
		keys.WarheadGiven = true;
		keys.Warhead = Read_Warhead(ini, section, "Warhead", keys.Warhead);
	}
}

void Read_Tiberium_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		HealEnabled = false;
		HealMinutes = 1.13333;
		UnitRepairStep = INT_MIN;
		DamageEnabled = false;
		ExplosiveWarhead = nullptr;
	}
	UnitRepairStep = ini->ReadInteger("General", "URepairStep", UnitRepairStep);
	HealEnabled = ini->ReadBool("General", "TiberiumHealEnabled", HealEnabled);
	HealMinutes = ini->ReadDouble("General", "TiberiumHeal", HealMinutes);
	DamageEnabled = ini->ReadBool("General", "TiberiumDamageEnabled", DamageEnabled);
	ExplosiveWarhead = Read_Warhead(ini, "CombatDamage", "TiberiumExplosiveWarhead", ExplosiveWarhead);
}

bool Tiberium_Heal_Enabled()
{
	return In_Series() && HealEnabled;
}

bool Uses_Storage(BuildingTypeClass const * type)
{
	TiberiumKeys const * const keys = Keys_Of(type);
	return In_Series() && keys != nullptr && keys->UseStorage;
}

bool Store_Tiberium(BuildingClass * refinery, float amount, int slot)
{
	if (refinery == nullptr || !Uses_Storage(refinery->Type)) {
		return false;
	}
	HouseClass * const house = refinery->GetOwningHouse();
	if (house == nullptr) {
		return false;
	}
	// Delta 3 (Phobos 0.3) Storage.TiberiumIndex=: stored as that one.
	if (Delta3::Storage_Index() >= 0) {
		slot = Delta3::Storage_Index();
	}
	int const oldTotal = static_cast<int>(house->OwnedTiberium.GetTotalAmount());
	int const oldStorage = house->TotalStorage;
	// The score as GiveTiberium counts it, for all of it.
	house->PointTotal = static_cast<int>(static_cast<double>(amount) * 5.0 + static_cast<double>(house->PointTotal));
	float left = amount;
	auto const put = [&](BuildingClass * building) {
		if (!(left > 0.0f) || building == nullptr || !building->IsAlive || building->InLimbo
			|| building->Type->Storage <= 0) {
			return;
		}
		float const room = static_cast<float>(building->Type->Storage) - building->Tiberium.GetTotalAmount();
		if (!(room > 0.0f)) {
			return;
		}
		float const share = left < room ? left : room;
		building->Tiberium.AddAmount(share, slot);
		house->OwnedTiberium.AddAmount(share, slot);
		left -= share;
	};
	// The refinery first, then the house's other buildings in turn; what
	// finds no room is lost.
	put(refinery);
	for (int i = 0; i < house->Buildings.Count && left > 0.0f; ++i) {
		if (house->Buildings.Items[i] != refinery) {
			put(house->Buildings.Items[i]);
		}
	}
	house->UpdateAllSilos(oldTotal, oldStorage);
	return true;
}

void Silos_Needed()
{
	if (In_Series()) {
		VoxClass::Play("EVA_SilosNeeded");
		// Gamma 7 (Ares 0.9): Message.SilosNeeded=.
		Gamma7::Silos_Message();
	}
}

bool Tiberium_Pips(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingTypeClass const * const type = static_cast<BuildingClass const *>(techno)->Type;
	if (type == nullptr || type->Storage <= 0 || type->Weeder) {
		return false;
	}
	return (!type->Refinery && !type->ResourceDestination) || Uses_Storage(type);
}

bool Building_Spills(BuildingClass const * building)
{
	return !In_Series() || (building != nullptr && Spills(building->Type));
}

void Tiberium_Death(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || TiberiumClass::Array.Count <= 0) {
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return;
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	// A vehicle's or soldier's load: up to nine bails of the first kind by
	// how full it is, at most its Storage, 256 to 768 leptons away (a
	// building's own is gamemd's spill in Destory).
	if (techno->WhatAmI() != AbstractType::Building && type->Storage > 0 && Spills(type)) {
		double const share = static_cast<double>(techno->Tiberium.GetTotalAmount()) / static_cast<double>(type->Storage);
		int bails = share > 0.0 ? static_cast<int>(share * 9.0) : 0;
		if (bails > type->Storage) {
			bails = type->Storage;
		}
		for (int i = 0; i < bails; ++i) {
			int const distance = random.RandomRanged(0x100, 0x300);
			CoordStruct spill;
			MapClass::GetRandomCoordsNear(spill, techno->Location, distance, true);
			MapClass::Instance.GetTargetCell(Point2D{spill.X, spill.Y})->IncreaseTiberium(0, 1);
		}
	}
	// Five tries at a bail of the first kind on a neighbouring cell.
	if (Remains(type)) {
		CellStruct const here{static_cast<short>(techno->Location.X / 256), static_cast<short>(techno->Location.Y / 256)};
		for (int i = 0; i < 5; ++i) {
			CellStruct const & step = Unsorted::AdjacentCell[random.RandomRanged(0, 7)];
			CellStruct const next{static_cast<short>(here.X + step.X), static_cast<short>(here.Y + step.Y)};
			if (MapClass::Instance.CoordinatesLegal(next)) {
				MapClass::Instance.GetCellAt(next)->IncreaseTiberium(0, 1);
			}
		}
	}
}

int Explosive_Damage(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || ExplosiveWarhead == nullptr || !RulesClass::Instance->TiberiumExplosive
		|| (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0) {
		return 0;
	}
	double sum = 0.0;
	int const kinds = TiberiumClass::Array.Count < 4 ? TiberiumClass::Array.Count : 4;
	for (int i = 0; i < kinds; ++i) {
		sum += static_cast<double>(techno->Tiberium.GetAmount(i)) * static_cast<double>(TiberiumClass::Array.Items[i]->Power);
	}
	return sum > 0.0 ? static_cast<int>(sum) : 0;
}

void Tiberium_Explodes(UnitClass * unit)
{
	Gamma11::Tiberium_Anim(unit); // Gamma 11 (2.0): TiberiumExplosiveAnim=
	int const damage = Explosive_Damage(unit);
	if (damage > 0) {
		MapClass::DamageArea(unit->Location, damage, unit, ExplosiveWarhead, true, unit->Owner);
	}
}

int Heal_Frames(TiberiumClass const * ore)
{
	OreKeys const * const keys = Ore_Of(ore);
	double const minutes = keys != nullptr && keys->HealDelay >= 0.0 ? keys->HealDelay : HealMinutes;
	int const frames = static_cast<int>(minutes * 900.0);
	return frames > 0 ? frames : 1;
}

int Heal_Step(TiberiumClass const * ore, TechnoClass const * techno)
{
	OreKeys const * const keys = Ore_Of(ore);
	RulesClass const * const rules = RulesClass::Instance;
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return keys != nullptr && keys->HealIStep != INT_MIN ? keys->HealIStep : rules->IRepairStep;
	case AbstractType::Unit:
		if (keys != nullptr && keys->HealUStep != INT_MIN) {
			return keys->HealUStep;
		}
		return UnitRepairStep != INT_MIN ? UnitRepairStep : rules->RepairStep;
	default:
		return keys != nullptr && keys->HealStep != INT_MIN ? keys->HealStep : rules->RepairStep;
	}
}

int Ore_Damage(TiberiumClass const * ore)
{
	OreKeys const * const keys = Ore_Of(ore);
	if (keys != nullptr && keys->Damage != INT_MIN) {
		return keys->Damage;
	}
	int const damage = ore->Power / 10;
	return damage > 1 ? damage : 1;
}

WarheadTypeClass * Ore_Warhead(TiberiumClass const * ore)
{
	OreKeys const * const keys = Ore_Of(ore);
	return keys != nullptr && keys->WarheadGiven ? keys->Warhead : RulesClass::Instance->C4Warhead;
}

namespace {

// The kind of ore under a foot near enough the ground (HoverHeight or
// less), -1 for none.
int Ore_Under(TechnoClass const * techno)
{
	if (techno->GetHeight() > RulesClass::Instance->HoverHeight) {
		return -1;
	}
	int const index = techno->GetCell()->GetContainedTiberiumIndex();
	return index >= 0 && index < TiberiumClass::Array.Count ? index : -1;
}

bool Is_Foot(TechnoClass const * techno)
{
	return (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

// [Basic] TiberiumDeathToVisceroid=yes: a death by ore turns into a
// [General] SmallVisceroid of Neutral's by the type's chance.
void Transmogrify(TechnoTypeClass const * type, CoordStruct const & where, bool bridge)
{
	UnitTypeClass * const visceroid = RulesClass::Instance->SmallVisceroid;
	if (type == nullptr || visceroid == nullptr || !ScenarioClass::Instance->TiberiumDeathToVisceroid) {
		return;
	}
	TiberiumKeys const * const keys = Keys_Of(type);
	int const chance = keys != nullptr && keys->Transmogrify != INT_MIN ? keys->Transmogrify
	                                                                     : RulesClass::Instance->TiberiumTransmogrify;
	if (chance <= 0 || ScenarioClass::Instance->Random.RandomRanged(0, 99) >= chance) {
		return;
	}
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral"));
	if (neutral == nullptr) {
		return;
	}
	ObjectClass * const object = visceroid->CreateObject(neutral);
	if (object == nullptr) {
		return;
	}
	object->OnBridge = bridge;
	if (!object->Unlimbo(where, DirType::North)) {
		delete object;
	}
}

} // namespace

void Tiberium_Heal(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	int ore = -1;
	if (HealEnabled && techno->IsAlive && !techno->InLimbo && Is_Foot(techno) && techno->Health > 0) {
		TechnoTypeClass const * const type = techno->GetTechnoType();
		// TIBERIUM_HEAL: ability 15.
		if (techno->Health < type->Strength && (type->TiberiumHeal || techno->HasAbility(15))) {
			ore = Ore_Under(techno);
		}
	}
	if (ore == -1) {
		HealDue.erase(techno);
		return;
	}
	TiberiumClass const * const kind = TiberiumClass::Array.Items[ore];
	int const now = Unsorted::CurrentFrame;
	auto const found = HealDue.find(techno);
	if (found == HealDue.end()) {
		HealDue[techno] = now + Heal_Frames(kind);
		return;
	}
	if (now < found->second) {
		return;
	}
	found->second = now + Heal_Frames(kind);
	// As the house's self-healing: held to what is missing, then the damage
	// smoke goes above ConditionYellow.
	int step = Heal_Step(kind, techno);
	int const missing = techno->GetTechnoType()->Strength - techno->Health;
	if (step > missing) {
		step = missing;
	}
	if (step <= 0) {
		return;
	}
	techno->Health += step;
	if ((techno->GetHealthPercentage() > RulesClass::Instance->ConditionYellow || techno->GetHeight() < -10)
		&& techno->DamageParticleSystem != nullptr) {
		techno->DamageParticleSystem->UnInit();
	}
}

bool Tiberium_Proof(TechnoClass const * techno)
{
	// TIBERIUM_PROOF: ability 7.
	if (techno->HasAbility(7)) {
		return true;
	}
	if (techno->WhatAmI() == AbstractType::Infantry) {
		return static_cast<InfantryClass const *>(techno)->Type->TiberiumProof;
	}
	TiberiumKeys const * const keys = Keys_Of(techno->GetTechnoType());
	return keys == nullptr || keys->Proof != 0;
}

void Tiberium_Damage(FootClass * foot)
{
	if (!In_Series() || !DamageEnabled || foot == nullptr || !foot->IsAlive || foot->Health <= 0
		|| Tiberium_Proof(foot)) {
		return;
	}
	int const ore = Ore_Under(foot);
	if (ore == -1) {
		return;
	}
	TiberiumClass const * const kind = TiberiumClass::Array.Items[ore];
	WarheadTypeClass * const warhead = Ore_Warhead(kind);
	int damage = Ore_Damage(kind);
	if (warhead == nullptr || damage == 0) {
		return;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	CoordStruct const where = foot->Location;
	bool const bridge = foot->OnBridge;
	if (foot->ReceiveDamage(&damage, 0, warhead, nullptr, false, false, nullptr) == DamageState::NowDead) {
		Transmogrify(type, where, bridge);
	}
}

bool Merge_Visceroids(UnitClass * unit)
{
	UnitTypeClass * const large = RulesClass::Instance->LargeVisceroid;
	if (!In_Series() || unit == nullptr || large == nullptr || !unit->Type->SmallVisceroid) {
		return false;
	}
	CellClass * const cell = unit->GetCell();
	for (ObjectClass * object = unit->OnBridge ? cell->AltObject : cell->FirstObject; object != nullptr;
		 object = object->NextObject) {
		if (object == unit || object->WhatAmI() != AbstractType::Unit || !object->IsAlive || object->InLimbo
			|| !static_cast<UnitClass *>(object)->Type->SmallVisceroid) {
			continue;
		}
		ObjectClass * const merged = large->CreateObject(unit->Owner);
		if (merged == nullptr) {
			return false;
		}
		CoordStruct const where = unit->Location;
		bool const bridge = unit->OnBridge;
		object->UnInit();
		unit->UnInit();
		merged->OnBridge = bridge;
		if (!merged->Unlimbo(where, DirType::North)) {
			delete merged;
		}
		return true;
	}
	return false;
}

void Forget_Tiberium(TechnoClass const * techno)
{
	HealDue.erase(techno);
}

void Tiberium_Cleared()
{
	HealDue.clear();
}

void Reset_Tiberium()
{
	Keys.clear();
	Ores.clear();
	HealDue.clear();
	HealEnabled = false;
	HealMinutes = 1.13333;
	UnitRepairStep = INT_MIN;
	DamageEnabled = false;
	ExplosiveWarhead = nullptr;
}

} // namespace Gamma5
} // namespace Library
