// Library Delta 6 (Phobos 0.5): the parasites' warhead keys; delta6.h.
//
// - [CombatDamage] Parasite.DisableParticleSystem= (no) and a warhead's
//   own: yes, a parasite's bite makes no sparks; a warhead's
//   Parasite.ParticleSystem= (the rules' DefaultSparkSystem) the system it
//   makes in their place (ParasiteClass::Update).
// - A warhead's Parasite.CullingTarget= (infantry; none, aircraft,
//   infantry, units, all): a victim of a listed kind is dealt its whole
//   health at the first bite, as gamemd deals a soldier
//   (ParasiteClass::Update). Not the squid's Culling= (its own rule).
// - [AudioVisual] Parasite.GrappleAnim= (SQDG) and a warhead's own: the
//   animation a squid's grab plays on the victim (ParasiteClass::
//   UpdateSquid).
// - [General] Parasite.AllowWaterExit= and a TechnoType's own (over it;
//   not given: gamemd's): with yes a parasite gets out onto water, a beach
//   or rock as a Naval= one does (the bridge checks skipped), with no it is
//   checked as one not Naval= is (ParasiteClass::CanExistOnVictimCell and
//   ExitCoords, the cell it gets out onto when its victim dies). Modelled:
//   ExitUnit's letting go asks CanExistOnVictimCell too, and so the key.

#include "library/delta6.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

unsigned const CullAircraft = 1;
unsigned const CullInfantry = 2;
unsigned const CullUnits = 4;

struct ParasiteKeys
{
	bool HasSystem = false;
	ParticleSystemTypeClass * System = nullptr; // Parasite.ParticleSystem=
	int Disable = -1;                           // Parasite.DisableParticleSystem=
	unsigned Culls = CullInfantry;              // Parasite.CullingTarget=
	bool HasGrapple = false;
	AnimTypeClass * Grapple = nullptr;          // Parasite.GrappleAnim=
};

bool disableSparks = false;  // [CombatDamage] Parasite.DisableParticleSystem=
bool hasGrapple = false;     // [AudioVisual] Parasite.GrappleAnim= given
AnimTypeClass * grapple = nullptr;
std::unordered_map<WarheadTypeClass const *, ParasiteKeys> keysOf;

char * Trimmed(char * text)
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

bool Read_Anim(INIClass * ini, char const * section, char const * key, AnimTypeClass ** anim)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	char * const name = Trimmed(value);
	*anim = *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(name);
	return true;
}

ParasiteKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = keysOf.find(warhead);
	return found != keysOf.end() ? &found->second : nullptr;
}

} // namespace

void Read_Parasite_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	disableSparks = ini->ReadBool("CombatDamage", "Parasite.DisableParticleSystem", disableSparks);
	if (Read_Anim(ini, "AudioVisual", "Parasite.GrappleAnim", &grapple)) {
		hasGrapple = true;
	}
}

void Read_Parasite_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"Parasite.ParticleSystem", "Parasite.DisableParticleSystem",
		"Parasite.CullingTarget", "Parasite.GrappleAnim"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	ParasiteKeys & keys = keysOf[warhead];
	char value[128];
	if (ini->ReadString(section, "Parasite.ParticleSystem", "", value, sizeof(value)) > 0) {
		char * const name = Trimmed(value);
		keys.HasSystem = true;
		keys.System = *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr
																		   : ParticleSystemTypeClass::FindOrAllocate(name);
	}
	if (ini->Exists(section, "Parasite.DisableParticleSystem")) {
		keys.Disable = ini->ReadBool(section, "Parasite.DisableParticleSystem", disableSparks) ? 1 : 0;
	}
	if (ini->ReadString(section, "Parasite.CullingTarget", "", value, sizeof(value)) > 0) {
		unsigned culls = 0;
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			char * const name = Trimmed(word);
			if (Platform_Stricmp(name, "aircraft") == 0) {
				culls |= CullAircraft;
			} else if (Platform_Stricmp(name, "infantry") == 0) {
				culls |= CullInfantry;
			} else if (Platform_Stricmp(name, "units") == 0) {
				culls |= CullUnits;
			} else if (Platform_Stricmp(name, "all") == 0) {
				culls |= CullAircraft | CullInfantry | CullUnits;
			}
		}
		keys.Culls = culls;
	}
	if (Read_Anim(ini, section, "Parasite.GrappleAnim", &keys.Grapple)) {
		keys.HasGrapple = true;
	}
}

ParticleSystemTypeClass * Parasite_Sparks(WarheadTypeClass const * warhead, ParticleSystemTypeClass * stock)
{
	if (!In_Series()) {
		return stock;
	}
	ParasiteKeys const * const keys = Keys_Of(warhead);
	bool const disabled = keys != nullptr && keys->Disable >= 0 ? keys->Disable != 0 : disableSparks;
	if (disabled) {
		return nullptr;
	}
	return keys != nullptr && keys->HasSystem ? keys->System : stock;
}

bool Parasite_Culls(WarheadTypeClass const * warhead, TechnoClass const * victim, bool gamemd)
{
	ParasiteKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || victim == nullptr) {
		return gamemd;
	}
	AbstractType const kind = victim->WhatAmI();
	unsigned const bit = kind == AbstractType::Infantry ? CullInfantry
		: kind == AbstractType::Aircraft				? CullAircraft
		: kind == AbstractType::Unit					? CullUnits
														: 0u;
	return (keys->Culls & bit) != 0;
}

AnimTypeClass * Grapple_Anim(WarheadTypeClass const * warhead, AnimTypeClass * stock)
{
	if (!In_Series()) {
		return stock;
	}
	ParasiteKeys const * const keys = Keys_Of(warhead);
	if (keys != nullptr && keys->HasGrapple) {
		return keys->Grapple;
	}
	return hasGrapple ? grapple : stock;
}

namespace {

int waterExitGeneral = -1; // [General] Parasite.AllowWaterExit= (-1: not given)
std::unordered_map<TechnoTypeClass const *, bool> waterExit; // a TechnoType's

} // namespace

void Read_Parasite_Exit_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr || !ini->Exists("General", "Parasite.AllowWaterExit")) {
		return;
	}
	waterExitGeneral = ini->ReadBool("General", "Parasite.AllowWaterExit", waterExitGeneral == 1) ? 1 : 0;
}

void Read_Parasite_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Parasite.AllowWaterExit")) {
		return;
	}
	auto const found = waterExit.find(type);
	waterExit[type] = ini->ReadBool(type->ID, "Parasite.AllowWaterExit",
		found != waterExit.end() ? found->second : waterExitGeneral == 1);
}

bool Parasite_Water_Exit(TechnoClass const * owner, bool naval)
{
	if (!In_Series() || owner == nullptr) {
		return naval;
	}
	if (!waterExit.empty()) {
		auto const found = waterExit.find(owner->GetTechnoType());
		if (found != waterExit.end()) {
			return found->second;
		}
	}
	return waterExitGeneral >= 0 ? waterExitGeneral == 1 : naval;
}

void Reset_Parasite()
{
	disableSparks = false;
	hasGrapple = false;
	grapple = nullptr;
	keysOf.clear();
	waterExitGeneral = -1;
	waterExit.clear();
}

} // namespace Delta6
} // namespace Library
