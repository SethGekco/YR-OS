#include "library/gamma1.h"

#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's restored Tiberian Sun logic of
// part (e): EMP, the SellUnit and PowerToggle errors and spotlights
// (gamma1.h).

namespace Library {
namespace Gamma1 {

namespace {

struct EmpWarhead
{
	int Duration = 0;
	int Cap = -1;
	bool AffectsEnemies = true;
};

struct TechnoKeys
{
	int Immune = -1; // -1: the default by kind
	bool VeteranImmune = false;
	bool EliteImmune = false;
	bool HasSpotlight = false;
	int LightHeight = 250;
	bool LightHeightGiven = false; // Gamma 8: 430 when not
	int LightDistance = 1024;
	int LightAttachedTo = 0; // body, turret, barrel
	bool DisableRed = false;
	bool DisableGreen = false;
	bool DisableBlue = false;
	bool DisableColor = false;
};

std::unordered_map<std::string, EmpWarhead> EmpWarheads; // by ID
std::unordered_map<std::string, TechnoKeys> Technos;     // by ID

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

// Whether the comma list `key` of `section` names `ability`; `known`
// answers when the key is absent.
bool Lists(INIClass * ini, char const * section, char const * key, char const * ability, bool known)
{
	char buffer[512];
	if (ini->ReadString(section, key, "", buffer, sizeof buffer) <= 0) {
		return known;
	}
	for (char * token = std::strtok(buffer, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
		while (*token == ' ' || *token == '\t') {
			++token;
		}
		std::size_t length = std::strlen(token);
		while (length > 0 && (token[length - 1] == ' ' || token[length - 1] == '\t')) {
			token[--length] = '\0';
		}
		if (Platform_Stricmp(token, ability) == 0) {
			return true;
		}
	}
	return false;
}

TechnoKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	auto const found = Technos.find(Upper(type->ID));
	return found != Technos.end() ? &found->second : nullptr;
}

// The techno whose light this is, or null.
TechnoClass * Techno_Of(ObjectClass * object)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return nullptr;
	}
	return static_cast<TechnoClass *>(object);
}

// A light of the series' own: a vehicle's, an infantryman's or an
// aircraft's (a building keeps gamemd's).
TechnoKeys const * Unit_Light(ObjectClass const * owner)
{
	if (!In_Series()) {
		return nullptr;
	}
	TechnoClass * const techno = Techno_Of(const_cast<ObjectClass *>(owner));
	if (techno == nullptr || techno->WhatAmI() == AbstractType::Building) {
		return nullptr;
	}
	TechnoKeys const * const keys = Keys_Of(techno->GetTechnoType());
	return keys != nullptr && keys->HasSpotlight ? keys : nullptr;
}

EmpWarhead const * Emp_Of(WarheadTypeClass const * warhead)
{
	if (warhead == nullptr) {
		return nullptr;
	}
	auto const found = EmpWarheads.find(Upper(warhead->ID));
	return found != EmpWarheads.end() && found->second.Duration != 0 ? &found->second : nullptr;
}

bool Default_Immune(TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	switch (techno->WhatAmI()) {
	case AbstractType::Building: {
		BuildingTypeClass const * const building = static_cast<BuildingClass const *>(techno)->Type;
		bool const vulnerable = (building->Powered && building->Drain > 0) || building->Radar
			|| building->SuperWeapon != -1 || building->SuperWeapon2 != -1 || building->UndeploysInto != nullptr
			|| building->PowersUnit != nullptr || building->GapGenerator || building->SensorArray || building->Sensors
			|| building->LaserFencePost;
		return !vulnerable;
	}
	case AbstractType::Infantry:
		return !static_cast<InfantryClass const *>(techno)->Type->Cyborg;
	case AbstractType::Unit:
	case AbstractType::Aircraft:
		return type != nullptr && type->Organic;
	default:
		return true;
	}
}

// What gamemd's countdown does when the lock runs out (TechnoClass::
// Update).
void Wake(TechnoClass * techno)
{
	if (techno->WhatAmI() == AbstractType::Building) {
		BuildingClass * const building = static_cast<BuildingClass *>(techno);
		if (!building->Type->InvisibleInGame) {
			building->EnableStuff();
			if (building->Type->Radar) {
				building->Owner->RecheckRadar = true;
			}
		}
		Gamma2::Emp_Changed(building); // Gamma 2: its power
		Gamma7::Emp_Sparkle_End(building); // Gamma 7: its sparkles
		return;
	}
	// Gamma 7 (Ares 0.A): EMP.Sparkles= finish their round.
	Gamma7::Emp_Sparkle_End(techno);
	if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return;
	}
	FootClass * const foot = static_cast<FootClass *>(techno);
	if (foot->Locomotor != nullptr) {
		foot->Locomotor->Power_On();
	}
	for (int i = 0; i < AnimClass::Array.Count; ++i) {
		AnimClass * const anim = AnimClass::Array.Items[i];
		if (anim != nullptr && anim->OwnerObject == techno && anim->Type == RulesClass::Instance->EMPulseSparkles) {
			anim->RemainingIterations = 0;
		}
	}
	Gamma11::Emp_Recovered(foot); // Gamma 11 (2.0): EMPAIRecoverMission=
}

// What EMPulseClass::Pulse does to what it reaches; an aircraft in the
// air crashes, and a spawner's aircraft go.
void Paralyse(TechnoClass * techno, TechnoClass * firer, WarheadTypeClass const * warhead)
{
	if (techno->SpawnManager != nullptr) {
		techno->SpawnManager->KillNodes();
	}
	if (techno->WhatAmI() == AbstractType::Building) {
		BuildingClass * const building = static_cast<BuildingClass *>(techno);
		if (!building->Type->InvisibleInGame) {
			building->DisableStuff();
			if (building->Type->Radar) {
				building->Owner->RecheckRadar = true;
			}
		}
		Gamma2::Emp_Changed(building); // Gamma 2: its power
		// Gamma 7 (Ares 0.A): structures sparkle too.
		Gamma7::Emp_Sparkle(building, warhead);
		return;
	}
	// Gamma 2 (0.2): EMP.Threshold= decides instead.
	if (Gamma_Series() < 2 && techno->WhatAmI() == AbstractType::Aircraft && techno->IsInAir()) {
		techno->Crash(firer);
		return;
	}
	if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return;
	}
	FootClass * const foot = static_cast<FootClass *>(techno);
	if (foot->Locomotor == nullptr) {
		return;
	}
	foot->Locomotor->Power_Off();
	if (foot->Locomotor->Is_Moving()) {
		foot->Locomotor->Stop_Moving();
	}
	if (Gamma7::In_Series()) {
		// Gamma 7 (Ares 0.A): EMP.Sparkles=, looping while it lasts.
		Gamma7::Emp_Sparkle(foot, warhead);
	} else if (RulesClass::Instance->EMPulseSparkles != nullptr) {
		int const delay = ScenarioClass::Instance->Random.RandomRanged(0, 25);
		CoordStruct coords;
		foot->GetCoords(&coords);
		AnimClass * const sparkles = GameNew<AnimClass>(RulesClass::Instance->EMPulseSparkles, coords, delay, 1, 0x600u,
			0, false);
		if (sparkles != nullptr) {
			sparkles->SetOwnerObject(foot);
		}
	}
}

// Whether `techno` stands on a cell within `spread` cells of `centre`
// (a building on any of its cells).
bool Within(TechnoClass * techno, CellStruct centre, int spread)
{
	int const square = spread * spread;
	auto const near = [&](CellStruct cell) {
		int const dx = cell.X - centre.X;
		int const dy = cell.Y - centre.Y;
		return dx * dx + dy * dy <= square;
	};
	CellStruct buffer;
	CellStruct const here = *techno->GetMapCoords(&buffer);
	if (techno->WhatAmI() != AbstractType::Building) {
		return near(here);
	}
	for (CellStruct const * offset = static_cast<BuildingClass *>(techno)->GetFoundationData(false);
		 offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		if (near(CellStruct{static_cast<short>(here.X + offset->X), static_cast<short>(here.Y + offset->Y)})) {
			return true;
		}
	}
	return false;
}

} // namespace

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (warhead == nullptr || ini == nullptr) {
		return;
	}
	EmpWarhead & keys = EmpWarheads[Upper(warhead->ID)];
	keys.Duration = ini->ReadInteger(warhead->ID, "EMP.Duration", keys.Duration);
	keys.Cap = ini->ReadInteger(warhead->ID, "EMP.Cap", keys.Cap);
	keys.AffectsEnemies = ini->ReadBool(warhead->ID, "AffectsEnemies", keys.AffectsEnemies);
	Read_Warhead_Versus(warhead, ini);
	Read_Warhead_Keys(warhead, ini);
	Read_Control_Keys(warhead, ini);
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	TechnoKeys & keys = Technos[Upper(type->ID)];
	char buffer[16];
	if (ini->ReadString(type->ID, "ImmuneToEMP", "", buffer, sizeof buffer) > 0) {
		keys.Immune = ini->ReadBool(type->ID, "ImmuneToEMP", false) ? 1 : 0;
	}
	keys.VeteranImmune = Lists(ini, type->ID, "VeteranAbilities", "EMPIMMUNE", keys.VeteranImmune);
	keys.EliteImmune = Lists(ini, type->ID, "EliteAbilities", "EMPIMMUNE", keys.EliteImmune);
	keys.HasSpotlight = ini->ReadBool(type->ID, "HasSpotlight", keys.HasSpotlight);
	if (ini->Exists(type->ID, "Spotlight.StartHeight")) {
		keys.LightHeightGiven = true;
	}
	keys.LightHeight = ini->ReadInteger(type->ID, "Spotlight.StartHeight", keys.LightHeight);
	keys.LightDistance = ini->ReadInteger(type->ID, "Spotlight.Distance", keys.LightDistance);
	if (ini->ReadString(type->ID, "Spotlight.AttachedTo", "", buffer, sizeof buffer) > 0) {
		if (Platform_Stricmp(buffer, "turret") == 0) {
			keys.LightAttachedTo = 1;
		} else if (Platform_Stricmp(buffer, "barrel") == 0) {
			// Gamma 8 (0.C) no longer reads barrel: the earlier value.
			if (!Gamma8::In_Series()) {
				keys.LightAttachedTo = 2;
			}
		} else if (Platform_Stricmp(buffer, "body") == 0) {
			keys.LightAttachedTo = 0;
		}
	}
	keys.DisableRed = ini->ReadBool(type->ID, "Spotlight.DisableRed", keys.DisableRed);
	keys.DisableGreen = ini->ReadBool(type->ID, "Spotlight.DisableGreen", keys.DisableGreen);
	keys.DisableBlue = ini->ReadBool(type->ID, "Spotlight.DisableBlue", keys.DisableBlue);
	keys.DisableColor = ini->ReadBool(type->ID, "Spotlight.DisableColor", keys.DisableColor);
	Read_Survivor_Keys(type, ini);
	Read_Operator(type, ini);
	Read_Solid_Height(type);
	Read_Pass_Through(type, ini);
	Read_Raidable(type, ini);
	Read_Rubble(type, ini);
	Read_Trench(type, ini);
	Read_Prerequisites(type, ini);
	Read_Spy_And_Lab(type, ini);
	Read_Art_Keys(type, ini);
}

int EMP_Counter(int counter, int duration, int cap)
{
	if (counter < 0) {
		counter = 0;
	}
	if (duration > 0) {
		if (cap > 0) {
			if (counter >= cap) {
				return counter;
			}
			return counter + duration > cap ? cap : counter + duration;
		}
		if (cap == 0) {
			return counter + duration;
		}
		return counter > duration ? counter : duration;
	}
	if (duration < 0) {
		if (cap == 0) {
			return 0;
		}
		int reduced = counter + duration;
		if (reduced < 0) {
			reduced = 0;
		}
		if (cap > 0 && reduced > cap) {
			reduced = cap;
		}
		return reduced;
	}
	return counter;
}

bool Immune_To_EMP(TechnoClass const * techno)
{
	if (techno == nullptr) {
		return true;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	TechnoKeys const * const keys = Keys_Of(type);
	if (keys != nullptr) {
		bool const elite = techno->Veterancy.IsElite();
		if ((keys->VeteranImmune && (elite || techno->Veterancy.IsVeteran())) || (keys->EliteImmune && elite)) {
			return true;
		}
		if (keys->Immune != -1) {
			return keys->Immune == 1;
		}
	}
	return Default_Immune(techno);
}

void Apply_EMP(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer)
{
	EmpWarhead const * const keys = In_Series() ? Emp_Of(warhead) : nullptr;
	if (keys == nullptr) {
		return;
	}
	HouseClass * const house = firer != nullptr ? firer->Owner : nullptr;
	CellStruct const centre{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	int const spread = FPU::Ftol(warhead->CellSpread);
	bool const series2 = Gamma_Series() >= 2;
	std::vector<TechnoClass *> doomed; // Gamma 2: destroyed after the loop
	std::vector<std::pair<TechnoClass *, bool>> evented; // Gamma 12: events 62 to 65 after it
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->Health <= 0) {
			continue;
		}
		if (!Within(techno, centre, spread)) {
			continue;
		}
		if (house != nullptr && techno->Owner != nullptr) {
			bool const allied = house == techno->Owner || house->IsAlliedWith(techno->Owner);
			if (allied ? !warhead->AffectsAllies : !keys->AffectsEnemies) {
				continue;
			}
		}
		if (firer != nullptr && techno->GetTechnoType() != nullptr && techno->GetTechnoType()->TypeImmune
			&& firer->GetTechnoType() == techno->GetTechnoType()) {
			continue;
		}
		if (Immune_To_EMP(techno)) {
			continue;
		}
		int duration = keys->Duration;
		if (series2) {
			// Gamma 2 (0.2): no EMP at a Verses of 0%; EMP.Modifier=.
			TechnoTypeClass const * const type = techno->GetTechnoType();
			if (type == nullptr || Verse(warhead, type->Armor) == 0.0) {
				continue;
			}
			duration = Gamma2::Emp_Duration(techno, duration);
			if (keys->Duration > 0 && duration <= 0) {
				continue;
			}
		}
		int const before = static_cast<int>(techno->EMPLockRemaining);
		int const after = EMP_Counter(before, duration, keys->Cap);
		techno->EMPLockRemaining = static_cast<unsigned>(after);
		if (series2 && Gamma2::Emp_Destroys(techno, after)) {
			doomed.push_back(techno); // Gamma 2: EMP.Threshold=
			continue;
		}
		if (before <= 0 && after > 0) {
			Paralyse(techno, firer, warhead);
			if (techno->AttachedTag != nullptr) {
				evented.emplace_back(techno, true);
			}
		} else if (before > 0 && after == 0) {
			Wake(techno);
			if (techno->AttachedTag != nullptr) {
				evented.emplace_back(techno, false);
			}
		}
	}
	for (TechnoClass * const techno : doomed) {
		Gamma2::Emp_Destroy(techno, const_cast<WarheadTypeClass *>(warhead), firer);
	}
	// Gamma 12 (Ares 3.0): trigger events 63 and 62, 65 and 64, for those
	// still there.
	for (auto const & entry : evented) {
		if (TechnoClass::Array.FindItemIndex(entry.first) != -1) {
			Gamma12::Raise_Emp(entry.first, entry.second, house);
		}
	}
}

void Apply_Iron_Curtain(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer)
{
	int const duration = Iron_Curtain_Duration(warhead);
	// Gamma 2 (0.2): after the damage, by its own rules.
	if (duration == 0 || Gamma_Series() >= 2) {
		return;
	}
	HouseClass * const house = firer != nullptr ? firer->Owner : nullptr;
	CellStruct const centre{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	int const spread = FPU::Ftol(warhead->CellSpread);
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->Health <= 0) {
			continue;
		}
		if (Within(techno, centre, spread)) {
			Curtain(techno, duration, house);
		}
	}
}

void Curtain_Capped(TechnoClass * techno, int duration, int cap, HouseClass * house)
{
	if (techno == nullptr || duration == 0) {
		return;
	}
	bool const curtained = techno->IsIronCurtained();
	int const left = curtained ? techno->IronCurtainTimer.GetTimeLeft() : 0;
	int next;
	if (duration > 0) {
		if (cap < 0) {
			next = duration;
		} else if (cap == 0) {
			next = left + duration;
		} else {
			next = left + duration < cap ? left + duration : cap;
			if (next < left) {
				next = left;
			}
		}
	} else {
		next = left + duration > 0 ? left + duration : 0;
		if (cap >= 0 && next > cap) {
			next = cap;
		}
	}
	if (curtained) {
		techno->IronCurtainTimer.TimeLeft += next - left;
	} else if (next > 0) {
		techno->IronCurtain(next, house, false);
	}
}

void Curtain_After_Damage(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer)
{
	int const duration = Iron_Curtain_Duration(warhead);
	if (duration == 0 || Gamma_Series() < 2) {
		return;
	}
	int const cap = Gamma2::Curtain_Cap(warhead);
	HouseClass * const house = firer != nullptr ? firer->Owner : nullptr;
	CellStruct const centre{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	int const spread = FPU::Ftol(warhead->CellSpread);
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->Health <= 0) {
			continue;
		}
		if (!Within(techno, centre, spread)) {
			continue;
		}
		if (house != nullptr && techno->Owner != nullptr) {
			if (!warhead->AffectsAllies && house->IsAlliedWith(techno->Owner)) {
				continue;
			}
			if (Spares_Enemy(warhead, house, techno->Owner)) {
				continue;
			}
		}
		TechnoTypeClass const * const type = techno->GetTechnoType();
		if (type == nullptr || Verse(warhead, type->Armor) == 0.0) {
			continue;
		}
		int given = duration;
		if (duration > 0) {
			given = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(duration), Gamma2::Curtain_Modifier(type)));
			if (given <= 0) {
				continue;
			}
		}
		Curtain_Capped(techno, given, cap, house);
	}
}

bool Leave_Bunker(FootClass * unit)
{
	if (!In_Series() || unit == nullptr || unit->BunkerLinkedItem == nullptr
		|| unit->BunkerLinkedItem->WhatAmI() != AbstractType::Building) {
		return false;
	}
	static_cast<BuildingClass *>(unit->BunkerLinkedItem)->ClearBunker();
	return true;
}

bool Toggles_Nothing(ObjectClass const * object)
{
	return In_Series() && object == nullptr;
}

unsigned Spotlight_Flags(ObjectClass const * owner)
{
	if (!In_Series()) {
		return 0;
	}
	TechnoClass * const techno = Techno_Of(const_cast<ObjectClass *>(owner));
	TechnoKeys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	if (keys == nullptr) {
		return 0;
	}
	if (keys->DisableColor) {
		return 1;
	}
	return (keys->DisableRed ? 2u : 0u) | (keys->DisableGreen ? 4u : 0u) | (keys->DisableBlue ? 8u : 0u);
}

bool Draws_Spotlight(ObjectClass const * owner)
{
	return Unit_Light(owner) != nullptr && owner->IsAlive && !owner->InLimbo;
}

int Spotlight_Height(ObjectClass const * owner, int height)
{
	TechnoKeys const * const keys = Unit_Light(owner);
	if (keys == nullptr) {
		return height;
	}
	// Gamma 8 (0.C): 430 when not given (250 before), 0 or more.
	if (!keys->LightHeightGiven) {
		return Gamma8::In_Series() ? 430 : 250;
	}
	return Gamma8::In_Series() && keys->LightHeight < 0 ? 0 : keys->LightHeight;
}

bool Aim_Spotlight(BuildingLightClass * light)
{
	TechnoKeys const * const keys = light != nullptr ? Unit_Light(light->OwnerObject) : nullptr;
	if (keys == nullptr) {
		return false;
	}
	TechnoClass * const owner = static_cast<TechnoClass *>(light->OwnerObject);
	TechnoTypeClass const * const type = owner->GetTechnoType();
	FacingClass const * facing = &owner->PrimaryFacing;
	if (keys->LightAttachedTo != 0 && type->Turret) {
		facing = keys->LightAttachedTo == 2 ? &owner->BarrelFacing : &owner->SecondaryFacing;
	}
	// As BuildingLightClass's start (AheadOf): the facing word less
	// 0x3FFF, times -2 pi / 65534.
	int const turn = static_cast<short>(facing->Current().Raw) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(turn), -9.587672516830327e-05);
	double const reach = static_cast<double>(keys->LightDistance);
	CoordStruct const centre = owner->Location;
	CoordStruct place;
	place.X = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), reach), static_cast<double>(centre.X)));
	place.Y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(centre.Y), FPU::Chop_Multiply(Math::sin(angle), reach)));
	place.Z = 0;
	place.Z = MapClass::Instance.GetZPos(place);
	light->SetLocation(place); // slot 109
	return true;
}

void Light_Up(FootClass * foot)
{
	if (Unit_Light(foot) == nullptr || !foot->IsAlive) {
		return;
	}
	for (int i = 0; i < BuildingLightClass::Array.Count; ++i) {
		BuildingLightClass const * const light = BuildingLightClass::Array.Items[i];
		if (light != nullptr && light->OwnerObject == foot && light->IsAlive) {
			return;
		}
	}
	GameNew<BuildingLightClass>(static_cast<TechnoClass *>(foot));
}

void Light_Out(FootClass * foot)
{
	if (Unit_Light(foot) == nullptr) {
		return;
	}
	for (int i = BuildingLightClass::Array.Count - 1; i >= 0; --i) {
		BuildingLightClass * const light = BuildingLightClass::Array.Items[i];
		if (light != nullptr && light->OwnerObject == foot && light->IsAlive) {
			light->UnInit(); // slot 62, as a building's light goes
		}
	}
}

void Reset_Type3()
{
	EmpWarheads.clear();
	Technos.clear();
}

} // namespace Gamma1
} // namespace Library
