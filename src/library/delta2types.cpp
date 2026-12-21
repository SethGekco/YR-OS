// Library Delta 2 (Phobos 0.2 to 0.2.2.2): the types' keys (locomotor
// names, TurretOffset=F,L,H, CameoPriority=, NoManualMove=, the per-type
// chrono keys), the weapons' (Bolt.Disable1= to 3=, Strafing.*) and
// [AudioVisual] MissingCameo=; delta2.h. Delta 6 (Phobos 0.5): WarpOut=,
// WarpIn=, WarpAway= and Chronoshift.WarpOut=/.WarpIn= as lists, one
// played at random.

#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/delta6anims.h"

#include "aircraft/aircraftclass.h"
#include "animtype/animtypeclass.h"
#include "graphics/matrix3dmath.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "platform/stricmp.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta2 {

namespace {

template<class T>
struct Given
{
	bool Set = false;
	T Value{};
};

// Delta 6 (Phobos 0.5): an animation key read as a list, one of it played
// at random (Value the first).
struct GivenAnim : Given<AnimTypeClass *>
{
	std::vector<AnimTypeClass *> List;
	AnimTypeClass * Pick() const { return Delta6::One_Of(Value, List); }
};

struct TypeKeys
{
	int TurretLateral = 0;
	int TurretHeight = 0;
	int CameoPriority = 0;
	bool NoManualMove = false;
	GivenAnim WarpOut;
	GivenAnim WarpIn;
	GivenAnim WarpAway;
	GivenAnim ChronoWarpOut; // Chronoshift.WarpOut= (Delta 6)
	GivenAnim ChronoWarpIn;  // Chronoshift.WarpIn= (Delta 6)
	Given<bool> ChronoTrigger;
	Given<int> ChronoDistanceFactor;
	Given<int> ChronoMinimumDelay;
	Given<int> ChronoRangeMinimum;
	Given<int> ChronoDelay;
};

struct WeaponKeys
{
	unsigned BoltOff = 0; // bit 0 to 2: Bolt.Disable1= to 3=
	int StrafeShots = 5;
	bool StrafeShotsSet = false; // Strafing.Shots= given (Delta 4's spy planes)
	bool SimulateBurst = false;
};

std::unordered_map<TechnoTypeClass const *, TypeKeys> Types;
std::unordered_map<WeaponTypeClass const *, WeaponKeys> Weapons;
std::unordered_map<SuperWeaponTypeClass const *, int> Supers;
std::unordered_map<EBolt const *, unsigned> Bolts;
char MissingCameo[64] = {};

struct Alias
{
	char const * Name;
	ClassID Id;
};

// The locomotors by name (the Phobos 0.2.2.2 documentation's table).
Alias const Aliases[] = {
	{"Drive", {0x4A582741u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}},
	{"Jumpjet", {0x92612C46u, 0xF71F, 0x11D1, {0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}},
	{"Hover", {0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}},
	{"Rocket", {0xB7B49766u, 0xE576, 0x11D3, {0x9B, 0xD9, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}}},
	{"Tunnel", {0x4A582743u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}},
	{"Walk", {0x4A582744u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}},
	{"DropPod", {0x4A582745u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}},
	{"Fly", {0x4A582746u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}},
	{"Teleport", {0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}},
	{"Mech", {0x55D141B8u, 0xDB94, 0x11D1, {0xAC, 0x98, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}},
	{"Ship", {0x2BEA74E1u, 0x7CCA, 0x11D3, {0xBE, 0x14, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}},
};

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

TypeKeys const * Type_Keys(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Types.empty()) {
		return nullptr;
	}
	auto const found = Types.find(type);
	return found != Types.end() ? &found->second : nullptr;
}

WeaponKeys const * Weapon_Keys(WeaponTypeClass const * weapon)
{
	if (!In_Series() || weapon == nullptr || Weapons.empty()) {
		return nullptr;
	}
	auto const found = Weapons.find(weapon);
	return found != Weapons.end() ? &found->second : nullptr;
}

void Read_Anim(INIClass * ini, char const * section, char const * key, GivenAnim & given)
{
	if (Delta6::In_Series()) {
		// Delta 6 (Phobos 0.5): a list, one played at random.
		if (Delta6::Read_Anim_List(ini, section, key, given.List)) {
			given.Set = true;
			given.Value = given.List.empty() ? nullptr : given.List.front();
		}
		return;
	}
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		given.Set = true;
		given.Value = *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(name);
	}
}

void Read_Int(INIClass * ini, char const * section, char const * key, Given<int> & given)
{
	if (ini->Exists(section, key)) {
		given.Value = ini->ReadInteger(section, key, given.Value);
		given.Set = true;
	}
}

int Strafe_Shots(AircraftClass * aircraft)
{
	if (aircraft->Target == nullptr) {
		return 5;
	}
	WeaponStruct * const slot = aircraft->GetWeapon(aircraft->SelectWeapon(aircraft->Target));
	WeaponKeys const * const keys = slot != nullptr ? Weapon_Keys(slot->WeaponType) : nullptr;
	return keys != nullptr ? std::clamp(keys->StrafeShots, 1, 5) : 5;
}

} // namespace

void Read_Techno_Changes(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	char value[128];
	// Locomotor= by name; gamemd read the CLSID and kept the old for a name.
	if (ini->ReadString(section, "Locomotor", "", value, sizeof(value)) > 0) {
		char const * const name = Trim(value);
		for (Alias const & alias : Aliases) {
			if (Platform_Stricmp(name, alias.Name) == 0) {
				type->Locomotor = alias.Id;
			}
		}
	}
	if (ini == CCINIClass::INI_Rules) {
		Types.erase(type);
	}
	static char const * const names[] = {"TurretOffset", "CameoPriority", "NoManualMove", "WarpOut", "WarpIn", "WarpAway",
		"ChronoTrigger", "ChronoDistanceFactor", "ChronoMinimumDelay", "ChronoRangeMinimum", "ChronoDelay"};
	if (std::none_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); })
		&& !Delta6::Given(ini, section, "Chronoshift.WarpOut") && !Delta6::Given(ini, section, "Chronoshift.WarpIn")) {
		return;
	}
	TypeKeys & keys = Types[type];
	// TurretOffset=F,L,H: gamemd's read takes F.
	if (ini->ReadString(section, "TurretOffset", "", value, sizeof(value)) > 0) {
		int parts[3] = {0, 0, 0};
		char * cursor = value;
		for (int & part : parts) {
			part = static_cast<int>(std::strtol(cursor, nullptr, 10));
			cursor = std::strchr(cursor, ',');
			if (cursor == nullptr) {
				break;
			}
			++cursor;
		}
		keys.TurretLateral = parts[1];
		keys.TurretHeight = parts[2];
	}
	keys.CameoPriority = ini->ReadInteger(section, "CameoPriority", keys.CameoPriority);
	keys.NoManualMove = ini->ReadBool(section, "NoManualMove", keys.NoManualMove);
	Read_Anim(ini, section, "WarpOut", keys.WarpOut);
	Read_Anim(ini, section, "WarpIn", keys.WarpIn);
	Read_Anim(ini, section, "WarpAway", keys.WarpAway);
	if (Delta6::In_Series()) {
		Read_Anim(ini, section, "Chronoshift.WarpOut", keys.ChronoWarpOut);
		Read_Anim(ini, section, "Chronoshift.WarpIn", keys.ChronoWarpIn);
	}
	if (ini->Exists(section, "ChronoTrigger")) {
		keys.ChronoTrigger.Value = ini->ReadBool(section, "ChronoTrigger", keys.ChronoTrigger.Value);
		keys.ChronoTrigger.Set = true;
	}
	Read_Int(ini, section, "ChronoDistanceFactor", keys.ChronoDistanceFactor);
	Read_Int(ini, section, "ChronoMinimumDelay", keys.ChronoMinimumDelay);
	Read_Int(ini, section, "ChronoRangeMinimum", keys.ChronoRangeMinimum);
	Read_Int(ini, section, "ChronoDelay", keys.ChronoDelay);
}

void Read_Weapon_Keys(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Weapons.erase(weapon);
	}
	char const * const section = weapon->ID;
	static char const * const names[] = {"Bolt.Disable1", "Bolt.Disable2", "Bolt.Disable3", "Strafing.Shots",
		"Strafing.SimulateBurst"};
	if (std::none_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); })) {
		return;
	}
	WeaponKeys & keys = Weapons[weapon];
	for (unsigned line = 0; line < 3; ++line) {
		if (ini->ReadBool(section, names[line], (keys.BoltOff & (1u << line)) != 0)) {
			keys.BoltOff |= 1u << line;
		} else {
			keys.BoltOff &= ~(1u << line);
		}
	}
	keys.StrafeShotsSet = keys.StrafeShotsSet || ini->Exists(section, "Strafing.Shots");
	keys.StrafeShots = ini->ReadInteger(section, "Strafing.Shots", keys.StrafeShots);
	keys.SimulateBurst = ini->ReadBool(section, "Strafing.SimulateBurst", keys.SimulateBurst);
}

void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Supers.erase(type);
	}
	if (ini->Exists(type->ID, "CameoPriority")) {
		auto const found = Supers.find(type);
		Supers[type] = ini->ReadInteger(type->ID, "CameoPriority", found != Supers.end() ? found->second : 0);
	}
}

float Turret_Lateral(TechnoTypeClass const * type)
{
	TypeKeys const * const keys = Type_Keys(type);
	return keys != nullptr ? static_cast<float>(keys->TurretLateral) : 0.0f;
}

float Turret_Height(TechnoTypeClass const * type)
{
	TypeKeys const * const keys = Type_Keys(type);
	return keys != nullptr ? static_cast<float>(keys->TurretHeight) : 0.0f;
}

bool Turret_Sideways(TechnoTypeClass const * type)
{
	TypeKeys const * const keys = Type_Keys(type);
	return keys != nullptr && (keys->TurretLateral != 0 || keys->TurretHeight != 0);
}

void Turret_Draw(Matrix3D * matrix, TechnoTypeClass const * type, double scale)
{
	TypeKeys const * const keys = Type_Keys(type);
	if (keys == nullptr || (keys->TurretLateral == 0 && keys->TurretHeight == 0)) {
		return;
	}
	Matrix3D_Translate(matrix, 0.0f, static_cast<float>(keys->TurretLateral * scale),
		static_cast<float>(keys->TurretHeight * scale));
}

int Cameo_Order(AbstractType kind1, int index1, AbstractType kind2, int index2)
{
	if (!In_Series() || (Types.empty() && Supers.empty())) {
		return 0;
	}
	auto const priority = [](AbstractType kind, int index) {
		if (kind == AbstractType::Super || kind == AbstractType::Special || kind == AbstractType::SuperWeaponType) {
			if (index < 0 || index >= SuperWeaponTypeClass::Array.Count) {
				return 0;
			}
			auto const found = Supers.find(SuperWeaponTypeClass::Array.Items[index]);
			return found != Supers.end() ? found->second : 0;
		}
		TypeKeys const * const keys = Type_Keys(TechnoTypeClass::GetByTypeAndIndex(kind, index));
		return keys != nullptr ? keys->CameoPriority : 0;
	};
	int const first = priority(kind1, index1);
	int const second = priority(kind2, index2);
	return first > second ? 1 : first < second ? -1 : 0;
}

char const * Missing_Cameo(char const * fallback)
{
	if (!In_Series() || CCINIClass::INI_Rules == nullptr) {
		return fallback;
	}
	char value[64];
	if (CCINIClass::INI_Rules->ReadString("AudioVisual", "MissingCameo", "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	char const * const name = Trim(value);
	std::size_t const length = std::strlen(name);
	// Modelled: a .pcx name (Phobos draws PCX cameos) falls back.
	if (length == 0 || (length > 4 && Platform_Stricmp(name + length - 4, ".pcx") == 0)) {
		return fallback;
	}
	std::snprintf(MissingCameo, sizeof(MissingCameo), "%s", name);
	return MissingCameo;
}

int Manual_Action(TechnoTypeClass const * type, int action)
{
	TypeKeys const * const keys = Type_Keys(type);
	return keys != nullptr && keys->NoManualMove && action == 1 ? 2 : action;
}

void Mark_Bolt(EBolt const * bolt, WeaponTypeClass const * weapon)
{
	WeaponKeys const * const keys = Weapon_Keys(weapon);
	if (bolt != nullptr && keys != nullptr && keys->BoltOff != 0) {
		Bolts[bolt] = keys->BoltOff;
	}
}

bool Bolt_Line_Off(EBolt const * bolt, int line)
{
	if (Bolts.empty() || line < 0 || line > 2) {
		return false;
	}
	auto const found = Bolts.find(bolt);
	return found != Bolts.end() && (found->second & (1u << line)) != 0;
}

void Forget_Bolt(EBolt const * bolt)
{
	if (!Bolts.empty()) {
		Bolts.erase(bolt);
	}
}

int Strafe_Next_Step(AircraftClass * aircraft, int next)
{
	if (!In_Series() || aircraft == nullptr || Weapons.empty()) {
		return next;
	}
	int const shots = Strafe_Shots(aircraft);
	// Steps 6 to 9 fire shots 2 to 5, 9 ends the run; one shot ends it now.
	return shots == 1 ? 3 : 11 - shots;
}

void Strafe_Burst(AircraftClass * aircraft, int step)
{
	if (!In_Series() || aircraft == nullptr || aircraft->Target == nullptr || Weapons.empty()) {
		return;
	}
	WeaponStruct * const slot = aircraft->GetWeapon(aircraft->SelectWeapon(aircraft->Target));
	WeaponKeys const * const keys = slot != nullptr ? Weapon_Keys(slot->WeaponType) : nullptr;
	if (keys == nullptr || !keys->SimulateBurst || slot->WeaponType->Burst != 1) {
		return;
	}
	// The shot's number in the run: the first is step 4's (from Delta 4
	// the run's own count, past 5 shots too).
	aircraft->CurrentBurstIndex = Delta_Series() >= 4 ? Delta4::Strafe_Count(aircraft)
		: step - 10 + std::clamp(keys->StrafeShots, 1, 5);
}

int Strafe_Shots_Of(WeaponTypeClass const * weapon, bool * given)
{
	WeaponKeys const * const keys = In_Series() && weapon != nullptr ? Weapon_Keys(weapon) : nullptr;
	if (given != nullptr) {
		*given = keys != nullptr && keys->StrafeShotsSet;
	}
	return keys != nullptr ? keys->StrafeShots : 5;
}

void Chrono_Keys(TechnoTypeClass const * type, int & delay, int & factor, bool & trigger, int & minimum, int & range)
{
	TypeKeys const * const keys = Type_Keys(type);
	if (keys == nullptr) {
		return;
	}
	delay = keys->ChronoDelay.Set ? keys->ChronoDelay.Value : delay;
	factor = keys->ChronoDistanceFactor.Set ? keys->ChronoDistanceFactor.Value : factor;
	trigger = keys->ChronoTrigger.Set ? keys->ChronoTrigger.Value : trigger;
	minimum = keys->ChronoMinimumDelay.Set ? keys->ChronoMinimumDelay.Value : minimum;
	range = keys->ChronoRangeMinimum.Set ? keys->ChronoRangeMinimum.Value : range;
}

AnimTypeClass * Warp_Out(TechnoTypeClass const * type, AnimTypeClass * fallback)
{
	TypeKeys const * const keys = Type_Keys(type);
	return keys != nullptr && keys->WarpOut.Set ? keys->WarpOut.Pick() : fallback;
}

AnimTypeClass * Warp_In(TechnoTypeClass const * type, AnimTypeClass * fallback)
{
	TypeKeys const * const keys = Type_Keys(type);
	if (keys != nullptr && keys->WarpIn.Set) {
		return keys->WarpIn.Pick();
	}
	// Delta 4 (Phobos 0.4): [General] WarpIn= (gamemd reads it and never
	// shows it) when given.
	if (Delta_Series() >= 4 && RulesClass::Instance != nullptr && RulesClass::Instance->WarpIn != nullptr) {
		return RulesClass::Instance->WarpIn;
	}
	return Warp_Out(type, fallback);
}

AnimTypeClass * Warp_Anim(TechnoTypeClass const * type, bool arriving, bool chronosphere, AnimTypeClass * fallback)
{
	if (!chronosphere) {
		return arriving ? Warp_In(type, fallback) : Warp_Out(type, fallback);
	}
	TypeKeys const * const keys = Type_Keys(type);
	if (Delta6::In_Series()) {
		GivenAnim const * const given = keys == nullptr ? nullptr
			: arriving ? &keys->ChronoWarpIn : &keys->ChronoWarpOut;
		if (given != nullptr && given->Set) {
			return given->Pick();
		}
		return arriving ? Warp_In(type, fallback) : Warp_Out(type, fallback);
	}
	// Phobos 0.4.0.2's documentation: [General] WarpOut= played at both
	// ends; WarpAway= replaces it at the source, the destination keeps it.
	return !arriving && keys != nullptr && keys->WarpAway.Set ? keys->WarpAway.Pick() : fallback;
}

AnimTypeClass * Warp_Away(TechnoTypeClass const * type, AnimTypeClass * fallback)
{
	if (!Delta6::In_Series()) {
		return fallback;
	}
	TypeKeys const * const keys = Type_Keys(type);
	return keys != nullptr && keys->WarpAway.Set ? keys->WarpAway.Pick() : fallback;
}

void Reset_Types()
{
	Types.clear();
	Weapons.clear();
	Supers.clear();
	Bolts.clear();
	MissingCameo[0] = '\0';
}

} // namespace Delta2
} // namespace Library
