#include "library/gamma3.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <string>
#include <unordered_map>

// Not game functions: library Gamma 3, Ares 0.3, custom missiles
// (new/custommissiles); gamma3.h.

namespace Library {
namespace Gamma3 {

namespace {

struct MissileKeys
{
	bool Custom = false;                  // Missile.Custom=
	RocketStruct Rocket{};                // Missile.PauseFrames= ... LazyCurve= (all 0 / no)
	WarheadTypeClass * Warhead = nullptr; // Missile.Warhead= (none)
	WarheadTypeClass * EliteWarhead = nullptr;
	bool TakeOffGiven = false;            // Missile.TakeOffAnim= given
	AnimTypeClass * TakeOff = nullptr;    //   its type (null: none)
	bool TrailerGiven = false;            // Missile.TrailerAnim= given
	AnimTypeClass * Trailer = nullptr;
	int Separation = -1;                  // Missile.TrailerSeparation= (-1: not given)
};

// By the aircraft type's ID, upper case.
std::unordered_map<std::string, MissileKeys> Missiles;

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

MissileKeys const * Keys_Of(AircraftTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Missiles.find(Upper(type->ID));
	return found != Missiles.end() ? &found->second : nullptr;
}

bool Is_None(char const * value)
{
	return value[0] == '\0' || Game_stricmp(value, "none") == 0;
}

} // namespace

void Read_Missile_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::AircraftType) {
		return;
	}
	char const * const section = type->ID;
	std::string const id = Upper(section);
	bool const known = Missiles.find(id) != Missiles.end();
	auto const has = [&](char const * key) {
		return ini->Exists(section, key);
	};
	static char const * const Keys[] = {"Missile.Custom", "Missile.PauseFrames", "Missile.TiltFrames",
		"Missile.PitchInitial", "Missile.PitchFinal", "Missile.TurnRate", "Missile.RaiseRate", "Missile.Acceleration",
		"Missile.Altitude", "Missile.Damage", "Missile.EliteDamage", "Missile.BodyLength", "Missile.LazyCurve",
		"Missile.Warhead", "Missile.EliteWarhead", "Missile.TakeOffAnim", "Missile.TrailerAnim",
		"Missile.TrailerSeparation"};
	bool any = known;
	for (char const * key : Keys) {
		any = any || has(key);
	}
	if (!any) {
		return;
	}
	MissileKeys & keys = Missiles[id];
	RocketStruct & rocket = keys.Rocket;
	keys.Custom = ini->ReadBool(section, "Missile.Custom", keys.Custom);
	rocket.PauseFrames = ini->ReadInteger(section, "Missile.PauseFrames", rocket.PauseFrames);
	rocket.TiltFrames = ini->ReadInteger(section, "Missile.TiltFrames", rocket.TiltFrames);
	rocket.PitchInitial = static_cast<float>(ini->ReadDouble(section, "Missile.PitchInitial", rocket.PitchInitial));
	rocket.PitchFinal = static_cast<float>(ini->ReadDouble(section, "Missile.PitchFinal", rocket.PitchFinal));
	rocket.TurnRate = static_cast<float>(ini->ReadDouble(section, "Missile.TurnRate", rocket.TurnRate));
	// A float on the page; the rules' rockets keep it truncated.
	rocket.RaiseRate = static_cast<int>(ini->ReadDouble(section, "Missile.RaiseRate", rocket.RaiseRate));
	rocket.Acceleration = static_cast<float>(ini->ReadDouble(section, "Missile.Acceleration", rocket.Acceleration));
	rocket.Altitude = ini->ReadInteger(section, "Missile.Altitude", rocket.Altitude);
	rocket.Damage = ini->ReadInteger(section, "Missile.Damage", rocket.Damage);
	rocket.EliteDamage = ini->ReadInteger(section, "Missile.EliteDamage", rocket.EliteDamage);
	rocket.BodyLength = ini->ReadInteger(section, "Missile.BodyLength", rocket.BodyLength);
	rocket.LazyCurve = ini->ReadBool(section, "Missile.LazyCurve", rocket.LazyCurve);
	rocket.Type = static_cast<AircraftTypeClass *>(const_cast<TechnoTypeClass *>(type));
	char value[0x40];
	if (ini->ReadString(section, "Missile.Warhead", "", value, sizeof value) != 0) {
		keys.Warhead = Is_None(value) ? nullptr : WarheadTypeClass::FindOrAllocate(value);
	}
	if (ini->ReadString(section, "Missile.EliteWarhead", "", value, sizeof value) != 0) {
		keys.EliteWarhead = Is_None(value) ? nullptr : WarheadTypeClass::FindOrAllocate(value);
	}
	if (has("Missile.TakeOffAnim")) {
		ini->ReadString(section, "Missile.TakeOffAnim", "", value, sizeof value);
		keys.TakeOffGiven = true;
		keys.TakeOff = Is_None(value) ? nullptr : AnimTypeClass::FindOrAllocate(value);
	}
	if (has("Missile.TrailerAnim")) {
		ini->ReadString(section, "Missile.TrailerAnim", "", value, sizeof value);
		keys.TrailerGiven = true;
		keys.Trailer = Is_None(value) ? nullptr : AnimTypeClass::FindOrAllocate(value);
	}
	keys.Separation = ini->ReadInteger(section, "Missile.TrailerSeparation", keys.Separation);
}

bool Is_Custom_Missile(AircraftTypeClass const * type)
{
	MissileKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Custom;
}

RocketStruct const * Custom_Rocket(AircraftTypeClass const * type)
{
	MissileKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Custom ? &keys->Rocket : nullptr;
}

WarheadTypeClass * Missile_Warhead(AircraftTypeClass const * type, bool elite)
{
	MissileKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || !keys->Custom) {
		return nullptr;
	}
	return elite ? keys->EliteWarhead : keys->Warhead;
}

bool Missile_Anim(AircraftTypeClass const * type, bool takeOff, CoordStruct const & where, int loopDelay, int zAdjust)
{
	MissileKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || !(takeOff ? keys->TakeOffGiven : keys->TrailerGiven)) {
		return false;
	}
	if (AnimTypeClass * const anim = takeOff ? keys->TakeOff : keys->Trailer) {
		GameNew<AnimClass>(anim, where, loopDelay, 1, 0x600u, zAdjust, false);
	}
	return true;
}

int Trailer_Separation(AircraftTypeClass const * type, int fallback)
{
	MissileKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Separation >= 0 ? keys->Separation : fallback;
}

void Reset_Missiles()
{
	Missiles.clear();
}

} // namespace Gamma3
} // namespace Library
