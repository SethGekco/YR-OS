#include "library/gamma11.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "ebolt/ebolt.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "wave/waveclass.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 11's weapon keys (Ares 2.0:
// [Weapon] Bolt.ParticleSystem=, Wave.Color= and Wave.Intensity=,
// [Projectile] RetargetSelf= with the Splits retargeting,
// [CombatDamage] TiberiumExplosiveAnim=); gamma11.h.

namespace Library {
namespace Gamma11 {

namespace {

struct WeaponKeys
{
	bool SystemGiven = false;
	ParticleSystemTypeClass * System = nullptr; // Bolt.ParticleSystem= (none: no sparks)
	bool ColorGiven = false;
	int Color[3] = {};                          // Wave.Color=
	bool IntensityGiven = false;
	int Intensity[3] = {};                      // Wave.Intensity=
};
std::unordered_map<std::string, WeaponKeys> Weapons; // by the weapon's ID, upper case

// The bolt being made (TechnoClass::CreateEBolt, Gamma 2's prism) and its
// weapon's sparks, until its Fire.
EBolt const * PendingBolt = nullptr;
ParticleSystemTypeClass * PendingSystem = nullptr;

// The wave being drawn: what each channel gains (Wave_Shade).
int ShadeColor[3] = {};
int ShadeIntensity[3] = {};

// By WaveType (Sonic, BigLaser, Laser, Magnetron): gamemd's own colour
// (the big laser as the laser), taken with a Wave.Intensity= alone.
// gamemd's intensities (sonic 0,256,256, magnetic 128,0,1024) are its own
// shading: without either key the wave keeps it.
int const DefaultColor[4][3] = {{0, 0, 0}, {64, 0, 96}, {64, 0, 96}, {0, 0, 0}};

AnimTypeClass * ExplosiveAnim = nullptr; // [CombatDamage] TiberiumExplosiveAnim=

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

WeaponKeys const * Keys_Of(WeaponTypeClass const * weapon)
{
	if (!In_Series() || weapon == nullptr || Weapons.empty()) {
		return nullptr;
	}
	auto const found = Weapons.find(Upper(weapon->ID));
	return found != Weapons.end() ? &found->second : nullptr;
}

// One integer of a list: decimal, or hexadecimal with an h after it
// (40h); a sign allowed. False when it is no number.
bool Read_Number(char const * text, int * value)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char const * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		--end;
	}
	if (end == text) {
		return false;
	}
	std::string const word(text, end);
	bool const hex = word.back() == 'h' || word.back() == 'H';
	std::string const digits = hex ? word.substr(0, word.size() - 1) : word;
	if (digits.empty()) {
		return false;
	}
	char * stop = nullptr;
	long const number = std::strtol(digits.c_str(), &stop, hex ? 16 : 10);
	if (stop == digits.c_str() || *stop != '\0') {
		return false;
	}
	*value = static_cast<int>(number);
	return true;
}

// Wave.Color=, Wave.Intensity=: three integers. False (noted) when the
// value is not three numbers; false without a value.
bool Read_Triple(INIClass * ini, char const * section, char const * key, int out[3])
{
	char value[0x80];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	int numbers[3] = {};
	int count = 0;
	char const * start = value;
	for (;;) {
		char const * const comma = std::strchr(start, ',');
		std::string const part = comma != nullptr ? std::string(start, comma) : std::string(start);
		if (count == 3 || !Read_Number(part.c_str(), &numbers[count])) {
			count = -1;
			break;
		}
		++count;
		if (comma == nullptr) {
			break;
		}
		start = comma + 1;
	}
	if (count != 3) {
		Gamma3::Note_Bad_Triple(section, key, value);
		return false;
	}
	out[0] = numbers[0];
	out[1] = numbers[1];
	out[2] = numbers[2];
	return true;
}

int Cut(long long value)
{
	return value < 0 ? 0 : value > 0xFF ? 0xFF : static_cast<int>(value);
}

} // namespace

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	std::string const id = Upper(section);
	if (ini == CCINIClass::INI_Rules) {
		Weapons.erase(id);
	}
	auto const found = Weapons.find(id);
	WeaponKeys keys = found != Weapons.end() ? found->second : WeaponKeys();
	char value[0x40];
	if (ini->ReadString(section, "Bolt.ParticleSystem", "", value, sizeof(value)) > 0) {
		keys.SystemGiven = true;
		keys.System = Platform_Stricmp(value, "none") == 0 ? nullptr : ParticleSystemTypeClass::FindOrAllocate(value);
	}
	int triple[3];
	if (Read_Triple(ini, section, "Wave.Color", triple)) {
		keys.ColorGiven = true;
		std::memcpy(keys.Color, triple, sizeof(triple));
	}
	if (Read_Triple(ini, section, "Wave.Intensity", triple)) {
		keys.IntensityGiven = true;
		std::memcpy(keys.Intensity, triple, sizeof(triple));
	}
	if (found != Weapons.end()) {
		found->second = keys;
	} else if (keys.SystemGiven || keys.ColorGiven || keys.IntensityGiven) {
		Weapons.emplace(id, keys);
	}
}

void Read_Weapons_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		ExplosiveAnim = nullptr;
	}
	char value[0x40];
	if (ini->ReadString("CombatDamage", "TiberiumExplosiveAnim", "", value, sizeof(value)) > 0) {
		ExplosiveAnim = Platform_Stricmp(value, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(value);
	}
}

void Bolt_Weapon(EBolt const * bolt, WeaponTypeClass const * weapon)
{
	PendingBolt = nullptr;
	WeaponKeys const * const keys = Keys_Of(weapon);
	if (bolt == nullptr || keys == nullptr || !keys->SystemGiven) {
		return;
	}
	PendingBolt = bolt;
	PendingSystem = keys->System;
}

bool Bolt_Sparks(EBolt const * bolt, CoordStruct const & at)
{
	if (bolt == nullptr || bolt != PendingBolt) {
		return false;
	}
	PendingBolt = nullptr;
	if (PendingSystem != nullptr) {
		GameNew<ParticleSystemClass>(PendingSystem, at, nullptr, nullptr, CoordStruct{0, 0, 0}, nullptr);
	}
	return true;
}

bool Wave_Shade(WaveClass const * wave, WeaponTypeClass const * weapon, ColorStruct const * house)
{
	if (!In_Series() || wave == nullptr) {
		return false;
	}
	WeaponKeys const * const keys = Keys_Of(weapon);
	bool const colored = keys != nullptr && keys->ColorGiven;
	bool const intense = keys != nullptr && keys->IntensityGiven;
	if (!colored && !intense && house == nullptr) {
		return false; // gamemd's shading
	}
	int type = static_cast<int>(wave->Type);
	type = type < 0 || type > 3 ? 0 : type;
	int const houseColor[3] = {house != nullptr ? house->R : 0, house != nullptr ? house->G : 0,
		house != nullptr ? house->B : 0};
	for (int i = 0; i < 3; ++i) {
		ShadeColor[i] = colored ? keys->Color[i] : house != nullptr ? houseColor[i] : DefaultColor[type][i];
		// Cleared once a colour is given (Wave.Color= or the house's).
		ShadeIntensity[i] = intense ? keys->Intensity[i] : 0;
	}
	return true;
}

void Shade_Pixel(int amount, int & red, int & green, int & blue)
{
	int * const channels[3] = {&red, &green, &blue};
	for (int i = 0; i < 3; ++i) {
		long long const c = *channels[i];
		*channels[i] = Cut(c + static_cast<long long>(ShadeColor[i]) * amount / 256
			+ c * ShadeIntensity[i] * amount / 65536);
	}
}

bool Split_Candidate(BulletClass const * bullet, WeaponTypeClass const * weapon, TechnoClass const * techno,
	bool retargetSelf)
{
	if (bullet == nullptr || weapon == nullptr || techno == nullptr) {
		return false;
	}
	if (techno == bullet->Owner && !retargetSelf) {
		return false;
	}
	if (techno->IsInAir() && (weapon->Projectile == nullptr || !weapon->Projectile->AA)) {
		return false;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead;
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (warhead == nullptr || type == nullptr || Gamma1::Verse(warhead, type->Armor) == 0.0) {
		return false;
	}
	HouseClass const * const house = bullet->Owner != nullptr ? bullet->Owner->Owner : nullptr;
	if (house != nullptr && techno->Owner != nullptr && (house == techno->Owner || house->IsAlliedWith(techno->Owner))) {
		return warhead->AffectsAllies;
	}
	return true;
}

bool Tiberium_Anim(UnitClass * unit)
{
	if (!In_Series() || unit == nullptr || ExplosiveAnim == nullptr || !RulesClass::Instance->TiberiumExplosive
		|| (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0
		|| !(unit->Tiberium.GetTotalAmount() > 0.0f)) {
		return false;
	}
	return GameNew<AnimClass>(ExplosiveAnim, unit->Location, 0, 1, 0x600u, 0, false) != nullptr;
}

void Reset_Weapons()
{
	Weapons.clear();
	PendingBolt = nullptr;
	PendingSystem = nullptr;
	ExplosiveAnim = nullptr;
}

} // namespace Gamma11
} // namespace Library
