// Library Beta 4 to Beta 6: NPatch Extended's EMP (3, 3a; NPSE 2.0
// restates it) and NPSE 2.0's EMP keys; beta4.h.

#include "library/beta4.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Beta4 {

namespace {

struct EmpGeneralKeys
{
	int HitSound = -1;         // [AudioVisual] ActivateSound=: a unit EMPed
	int EndSound = -1;         // [AudioVisual] DeactivateSound=: the EMP over
	bool PulsePower = false;   // NPSE 2.0 [General] EMPulsePower=
	int PulsePowerTime = 1000; // NPSE 2.0 [General] EMPulsePowerTime=
};
EmpGeneralKeys EmpGeneral;

struct EmpTypeKeys
{
	bool Hardened = false;     // EMPHardened= (NPSE 2.0: ImmuneToEMP=)
	bool VeteranProof = false; // NPSE 2.0 VeteranAbilities=EMP_PROOF
	bool EliteProof = false;   // NPSE 2.0 EliteAbilities=EMP_PROOF
};
std::unordered_map<TechnoTypeClass const *, EmpTypeKeys> EmpTypes;

// NPSE 2.0 warhead EMPulsePower=: 1 yes, 0 no (not listed: [General]'s).
std::unordered_map<WarheadTypeClass const *, int> EmpPower;

int Read_Sound(INIClass * ini, char const * section, char const * key, int sound)
{
	char name[0x80];
	if (ini->ReadString(section, key, "", name, sizeof name) <= 0) {
		return sound;
	}
	return VocClass::FindIndex(name);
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

// 3a: what an EMP reaches (Generals' rules): infantry with Organic=no,
// Cyborg=yes, JumpJet=yes or BalloonHover=yes; vehicles and aircraft
// without Organic=yes; buildings with Powered=yes; none hardened.
bool Eligible(TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	auto const found = EmpTypes.find(type);
	if (found != EmpTypes.end()) {
		EmpTypeKeys const & keys = found->second;
		bool const elite = techno->Veterancy.IsElite();
		if (keys.Hardened || (keys.VeteranProof && (elite || techno->Veterancy.IsVeteran()))
			|| (keys.EliteProof && elite)) {
			return false;
		}
	}
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return !type->Organic || static_cast<InfantryClass const *>(techno)->Type->Cyborg || type->JumpJet
			|| type->BalloonHover;
	case AbstractType::Unit:
	case AbstractType::Aircraft:
		return !type->Organic;
	case AbstractType::Building: {
		BuildingTypeClass const * const building = static_cast<BuildingClass const *>(techno)->Type;
		// NPSE 2.0: a radar and a superweapon building drawing power too.
		return building->Powered
			|| (NPSE2() && (building->Radar
				|| ((building->SuperWeapon != -1 || building->SuperWeapon2 != -1) && building->Power < 0)));
	}
	default:
		return false;
	}
}

// The lepton distance from `coords` to `techno`'s centre (3D).
int Distance(CoordStruct const & coords, TechnoClass * techno)
{
	CoordStruct where;
	techno->GetCoords(&where);
	double const dx = static_cast<double>(where.X - coords.X);
	double const dy = static_cast<double>(where.Y - coords.Y);
	double const dz = static_cast<double>(where.Z - coords.Z);
	return static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
}

// The sound of a type's own key, else the general one, at the techno.
void Play(TechnoClass const * techno, int own, int general)
{
	int const sound = own != -1 ? own : general;
	if (sound != -1) {
		CoordStruct const where = techno->Location;
		VocClass::PlayAt(sound, where, nullptr);
	}
}

// What the EMP does to what it reaches first.
void Paralyse(TechnoClass * techno, TechnoClass * firer)
{
	if (techno->WhatAmI() == AbstractType::Building) {
		BuildingClass * const building = static_cast<BuildingClass *>(techno);
		if (!building->Type->InvisibleInGame) {
			building->DisableStuff();
			if (building->Type->Radar) {
				building->Owner->RecheckRadar = true;
			}
		}
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	Play(techno, type->ActivateSound, EmpGeneral.HitSound);
	if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return;
	}
	FootClass * const foot = static_cast<FootClass *>(techno);
	// Aircraft, jumpjets and balloons in the air crash.
	if ((techno->WhatAmI() == AbstractType::Aircraft || type->JumpJet || type->BalloonHover) && foot->IsInAir()) {
		if (foot->Crash(firer)) {
			return;
		}
	}
	// A hover unit on water sinks; elsewhere it lands (its locomotor off).
	if (type->SpeedType == 3 && !foot->IsInAir()) {
		CellClass const * const cell = foot->GetCell();
		if (cell != nullptr && cell->Land == LandType::Water) {
			foot->IsSinking = true;
			foot->Stun();
			return;
		}
	}
	if (foot->Locomotor == nullptr) {
		return;
	}
	foot->Locomotor->Power_Off();
	if (foot->Locomotor->Is_Moving()) {
		foot->Locomotor->Stop_Moving();
	}
	if (RulesClass::Instance->EMPulseSparkles != nullptr) {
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

// NPSE 2.0's EMPulsePower=: whether this warhead's EMP on a power plant
// blacks out its owner's grid.
bool Blacks_Out(WarheadTypeClass const * warhead)
{
	auto const found = EmpPower.find(warhead);
	return found != EmpPower.end() ? found->second == 1 : EmpGeneral.PulsePower;
}

} // namespace

void Read_Emp_General(CCINIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		EmpGeneral = EmpGeneralKeys{};
	}
	EmpGeneral.HitSound = Read_Sound(ini, "AudioVisual", "ActivateSound", EmpGeneral.HitSound);
	EmpGeneral.EndSound = Read_Sound(ini, "AudioVisual", "DeactivateSound", EmpGeneral.EndSound);
	if (NPSE2()) {
		EmpGeneral.PulsePower = ini->ReadBool("General", "EMPulsePower", EmpGeneral.PulsePower);
		EmpGeneral.PulsePowerTime = ini->ReadInteger("General", "EMPulsePowerTime", EmpGeneral.PulsePowerTime);
	}
}

void Read_Emp_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		EmpTypes.erase(type);
	}
	char const * const section = type->ID;
	char const * const key = NPSE2() ? "ImmuneToEMP" : "EMPHardened";
	bool const given = ini->Exists(section, key)
		|| (NPSE2() && (ini->Exists(section, "VeteranAbilities") || ini->Exists(section, "EliteAbilities")));
	if (!given) {
		return;
	}
	EmpTypeKeys & keys = EmpTypes[type];
	keys.Hardened = ini->ReadBool(section, key, keys.Hardened);
	if (NPSE2()) {
		keys.VeteranProof = Lists(ini, section, "VeteranAbilities", "EMP_PROOF", keys.VeteranProof);
		keys.EliteProof = Lists(ini, section, "EliteAbilities", "EMP_PROOF", keys.EliteProof);
	}
}

void Read_Emp_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		EmpPower.erase(warhead);
	}
	if (NPSE2() && ini->Exists(warhead->ID, "EMPulsePower")) {
		EmpPower[warhead] = ini->ReadBool(warhead->ID, "EMPulsePower", false) ? 1 : 0;
	}
}

bool Emp_Blast(CoordStruct const & coords, int damage, TechnoClass * source, WarheadTypeClass const * warhead,
	HouseClass const * house)
{
	if (!Line() || warhead == nullptr || !warhead->EMEffect) {
		return false;
	}
	int const spread = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(warhead->CellSpread), 256.0));
	// A list first: a crash or a sinking may change the array.
	std::vector<TechnoClass *> reached;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno != nullptr && techno->IsAlive && !techno->InLimbo && techno->Health > 0) {
			reached.push_back(techno);
		}
	}
	for (TechnoClass * const techno : reached) {
		int const distance = Distance(coords, techno);
		// Within the spread, or on the cell hit when it has none.
		if (distance > (spread > 128 ? spread : 128)) {
			continue;
		}
		if (house != nullptr && techno->Owner != nullptr && !warhead->AffectsAllies
			&& (techno->Owner == house || house->IsAlliedWith(techno->Owner))) {
			continue;
		}
		if (!Eligible(techno)) {
			continue;
		}
		TechnoTypeClass const * const type = techno->GetTechnoType();
		// The duration as damage: PercentAtMax= by distance, then Verses=.
		int const duration = MapClass::GetTotalDamage(damage, warhead, type->Armor, distance);
		if (duration <= 0) {
			continue;
		}
		int const before = static_cast<int>(techno->EMPLockRemaining);
		if (duration > before) {
			techno->EMPLockRemaining = static_cast<unsigned>(duration);
		}
		if (before <= 0) {
			Paralyse(techno, source);
		}
		// NPSE 2.0: a power plant blacks out its owner's grid.
		if (NPSE2() && techno->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(techno)->Type->Power > 0 && Blacks_Out(warhead) && techno->Owner != nullptr) {
			techno->Owner->PowerBlackoutTimer.Start(EmpGeneral.PulsePowerTime);
		}
	}
	return true;
}

void Emp_Ended(TechnoClass * techno)
{
	if (!Line() || techno == nullptr || techno->WhatAmI() == AbstractType::Building) {
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type != nullptr) {
		Play(techno, type->DeactivateSound, EmpGeneral.EndSound);
	}
}

bool Emp_Dark(TechnoClass const * techno)
{
	return Line() && techno != nullptr && static_cast<int>(techno->EMPLockRemaining) > 0;
}

bool Emp_Rewritten()
{
	return Line();
}

void Reset_Emp()
{
	EmpGeneral = EmpGeneralKeys{};
	EmpTypes.clear();
	EmpPower.clear();
}

bool Emp_Unpicked(ObjectClass const * object)
{
	return NPSE2() && object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		&& static_cast<TechnoClass const *>(object)->IsUnderEMP();
}

bool Super_Powered(BuildingClass const * building)
{
	return building->HasPower && !(NPSE2() && building->IsUnderEMP());
}

bool Emp_Low_Power(BuildingClass const * building)
{
	return NPSE2() && building != nullptr && building->IsUnderEMP();
}

} // namespace Beta4
} // namespace Library
