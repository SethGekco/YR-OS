// Library Gamma 9 (Ares 0.D): units' own turret turn (new/turretrot), fall
// rates (new/fallrate) and dig animations and sounds (new/dig); gamma9.h.

#include "library/gamma9.h"

#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "object/objectclass.h"
#include "audio/vocclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma9 {

namespace {

struct UnitKeys
{
	int TurretROT = -1; // -1: ROT
	int ParachuteStep = 1;
	bool NoParachuteGiven = false;
	int NoParachuteStep = 1;
	int ParachuteMax = 0; // 0: [General]'s
	int NoParachuteMax = 0;
	bool FallGiven = false;
	bool DigInGiven = false;
	AnimTypeClass * DigIn = nullptr;
	bool DigOutGiven = false;
	AnimTypeClass * DigOut = nullptr;
	bool DigInSoundGiven = false;
	int DigInSound = -1;
	bool DigOutSoundGiven = false;
	int DigOutSound = -1;
};

std::unordered_map<TechnoTypeClass const *, UnitKeys> Units;

UnitKeys const * Keys_Of(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr) {
		return nullptr;
	}
	TechnoTypeClass const * const type = object->GetTechnoType();
	if (type == nullptr) {
		return nullptr;
	}
	auto const found = Units.find(type);
	return found != Units.end() ? &found->second : nullptr;
}

AnimTypeClass * Read_Anim(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	ini->ReadString(section, key, "", value, sizeof(value));
	if (value[0] == '\0' || Game_stricmp(value, "none") == 0) {
		return nullptr;
	}
	return AnimTypeClass::FindOrAllocate(value);
}

int Read_Sound(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	ini->ReadString(section, key, "", value, sizeof(value));
	if (value[0] == '\0' || Game_stricmp(value, "none") == 0) {
		return -1;
	}
	return VocClass::FindIndex(value);
}

} // namespace

void Read_Unit_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	UnitKeys & keys = Units[type];
	if (ini->Exists(section, "TurretROT")) {
		int const rot = ini->ReadInteger(section, "TurretROT", 0);
		keys.TurretROT = rot < 0 ? 0 : (rot > 127 ? 127 : rot);
	}
	if (ini->Exists(section, "FallRate.Parachute")) {
		keys.ParachuteStep = ini->ReadInteger(section, "FallRate.Parachute", keys.ParachuteStep);
		keys.FallGiven = true;
	}
	if (ini->Exists(section, "FallRate.NoParachute")) {
		keys.NoParachuteStep = ini->ReadInteger(section, "FallRate.NoParachute", keys.NoParachuteStep);
		keys.NoParachuteGiven = true;
		keys.FallGiven = true;
	}
	if (ini->Exists(section, "FallRate.ParachuteMax")) {
		int const most = ini->ReadInteger(section, "FallRate.ParachuteMax", 0);
		keys.ParachuteMax = most < 0 ? most : keys.ParachuteMax;
		keys.FallGiven = true;
	}
	if (ini->Exists(section, "FallRate.NoParachuteMax")) {
		int const most = ini->ReadInteger(section, "FallRate.NoParachuteMax", 0);
		keys.NoParachuteMax = most < 0 ? most : keys.NoParachuteMax;
		keys.FallGiven = true;
	}
	if (ini->Exists(section, "DigIn")) {
		keys.DigInGiven = true;
		keys.DigIn = Read_Anim(ini, section, "DigIn");
	}
	if (ini->Exists(section, "DigOut")) {
		keys.DigOutGiven = true;
		keys.DigOut = Read_Anim(ini, section, "DigOut");
	}
	if (ini->Exists(section, "DigInSound")) {
		keys.DigInSoundGiven = true;
		keys.DigInSound = Read_Sound(ini, section, "DigInSound");
	}
	if (ini->Exists(section, "DigOutSound")) {
		keys.DigOutSoundGiven = true;
		keys.DigOutSound = Read_Sound(ini, section, "DigOutSound");
	}
}

int Turret_ROT(TechnoTypeClass const * type, int rot)
{
	if (!In_Series() || type == nullptr) {
		return rot;
	}
	auto const found = Units.find(type);
	return found != Units.end() && found->second.TurretROT >= 0 ? found->second.TurretROT : rot;
}

void Fall_Rate(ObjectClass const * object, bool parachute, int before, int * rate, int * limit)
{
	UnitKeys const * const keys = Keys_Of(object);
	if (keys == nullptr || !keys->FallGiven || rate == nullptr || limit == nullptr) {
		return;
	}
	if (parachute) {
		*rate = before - keys->ParachuteStep;
		if (keys->ParachuteMax < 0) {
			*limit = keys->ParachuteMax;
		}
	} else {
		if (keys->NoParachuteGiven) {
			*rate = before - keys->NoParachuteStep;
		}
		if (keys->NoParachuteMax < 0) {
			*limit = keys->NoParachuteMax;
		}
	}
}

AnimTypeClass * Dig_Anim(ObjectClass const * object, bool out, AnimTypeClass * stock)
{
	UnitKeys const * const keys = Keys_Of(object);
	if (keys == nullptr) {
		return stock;
	}
	if (out) {
		return keys->DigOutGiven ? keys->DigOut : stock;
	}
	return keys->DigInGiven ? keys->DigIn : stock;
}

int Dig_Sound(ObjectClass const * object, bool out, int stock)
{
	UnitKeys const * const keys = Keys_Of(object);
	if (keys == nullptr) {
		return stock;
	}
	if (out) {
		return keys->DigOutSoundGiven ? keys->DigOutSound : stock;
	}
	return keys->DigInSoundGiven ? keys->DigInSound : stock;
}

void Reset_Units()
{
	Units.clear();
}

} // namespace Gamma9
} // namespace Library
