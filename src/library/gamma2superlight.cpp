// Library Gamma 2 (Ares 0.2): the superweapons' lighting. Light.Enabled=,
// Light.Ambient=, Light.Red=, Light.Green=, Light.Blue= (docs/
// LIBRARIES.md, "Gamma 2"; see gamma2.h).

#include "library/gamma2.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "super/nukeflash.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

struct LightKeys
{
	bool Given = false;   // any Light.* key
	bool Enabled = true;  // Light.Enabled=
	int Ambient = -1;     // Light.Ambient= (-1: the scenario's)
	int Tint[3] = {-1, -1, -1}; // Light.Red=, .Green=, .Blue=
};

std::unordered_map<std::string, LightKeys> Keys; // by the weapon's ID, upper case

// The weapon whose lighting is in force, per effect: the nuclear flash,
// the lightning storm, the Psychic Dominator.
enum { Nuke, Storm, Dominator, Effects };
SuperWeaponTypeClass const * Lit[Effects] = {};
LightingStruct Built[Effects];

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return out;
}

int Effect_Of(int kind)
{
	switch (kind) {
	case 0: return Nuke;
	case 2: return Storm;
	case 7: return Dominator;
	default: return -1;
	}
}

// The keys of the weapon lighting `effect`, or null: outside the series,
// none launched, no Light.* key; the nuclear flash's only while it fades
// in (the chronosphere's screen effect takes the same lighting).
LightKeys const * Running(int effect)
{
	if (!In_Series() || effect < 0 || Lit[effect] == nullptr) {
		return nullptr;
	}
	if (effect == Nuke && !NukeFlash::IsFadingIn()) {
		return nullptr;
	}
	auto const found = Keys.find(Upper(Lit[effect]->ID));
	return found != Keys.end() && found->second.Given ? &found->second : nullptr;
}

} // namespace

void Read_Super_Light_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	LightKeys & keys = Keys[Upper(section)];
	static char const * const Names[5] = {"Light.Enabled", "Light.Ambient", "Light.Red", "Light.Green", "Light.Blue"};
	char value[0x20];
	for (char const * name : Names) {
		if (ini->ReadString(section, name, "", value, sizeof value) > 0) {
			keys.Given = true;
		}
	}
	keys.Enabled = ini->ReadBool(section, "Light.Enabled", keys.Enabled);
	keys.Ambient = ini->ReadInteger(section, "Light.Ambient", keys.Ambient);
	for (int i = 0; i < 3; ++i) {
		keys.Tint[i] = ini->ReadInteger(section, Names[2 + i], keys.Tint[i]);
	}
}

void Light_Launched(SuperClass const * super)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr) {
		return;
	}
	int const effect = Effect_Of(super->Type->Type);
	if (effect >= 0) {
		Lit[effect] = super->Type;
	}
}

LightingStruct const * Super_Lighting(int kind)
{
	int const effect = Effect_Of(kind);
	LightKeys const * const keys = Running(effect);
	ScenarioClass * const scenario = ScenarioClass::Instance;
	if (keys == nullptr || scenario == nullptr) {
		return nullptr;
	}
	if (!keys->Enabled) {
		// The lighting the readers take without this effect's: the
		// nuclear flash's while it fades in, else the map's own.
		return effect != Nuke && NukeFlash::IsFadingIn() ? &scenario->NukeLighting : &scenario->NormalLighting;
	}
	LightingStruct const & base = effect == Nuke ? scenario->NukeLighting
		: effect == Storm ? scenario->IonLighting : scenario->DominatorLighting;
	LightingStruct & out = Built[effect];
	out = base;
	int * const tint[3] = {&out.Tint.Red, &out.Tint.Green, &out.Tint.Blue};
	for (int i = 0; i < 3; ++i) {
		if (keys->Tint[i] != -1) {
			*tint[i] = keys->Tint[i];
		}
	}
	return &out;
}

bool Super_Lit(int kind)
{
	LightKeys const * const keys = Running(Effect_Of(kind));
	return keys == nullptr || keys->Enabled;
}

int Super_Ambient(int kind, int ambient)
{
	LightKeys const * const keys = Running(Effect_Of(kind));
	if (keys == nullptr) {
		return ambient;
	}
	if (!keys->Enabled) {
		ScenarioClass const * const scenario = ScenarioClass::Instance;
		return scenario != nullptr ? scenario->AmbientOriginal : ambient;
	}
	return keys->Ambient != -1 ? keys->Ambient : ambient;
}

void Reset_Super_Light()
{
	Keys.clear();
	for (auto & type : Lit) {
		type = nullptr;
	}
}

} // namespace Gamma2
} // namespace Library
