#include "library/gamma1.h"

#include "abstract/abstractclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma11.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "radbeam/radbeam.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "wave/waveclass.h"

#include <cstdio>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 1's weapon effects, "Radiation
// Beams", "Electric Bolts", "Wave Effects", "Wave Coloring", "Wave
// Direction" and "Wave Ambient Damage" (the manual's weapon keys);
// gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// The wave directions' keys, by the target's kind.
enum Against { Vehicles, Buildings, Infantry, Aircraft, Others, AgainstCount };

struct WeaponKeys
{
	bool BeamColored = false;
	ColorStruct BeamColor{};      // Beam.Color=
	bool BeamHouse = false;       // Beam.IsHouseColor=
	int BeamDuration = -1;        // Beam.Duration= (-1 none)
	bool BeamAmplified = false;
	double BeamAmplitude = 40.0;  // Beam.Amplitude=
	bool BoltGiven[3] = {};
	ColorStruct BoltColor[3] = {}; // Bolt.Color1=, Color2=, Color3=
	int Laser = 0;                // Wave.IsLaser= 1, Wave.IsBigLaser= 2
	bool WaveColored = false;
	ColorStruct WaveColor{};      // Wave.Color=
	bool WaveHouse = false;       // Wave.IsHouseColor=
	int Reverse[AgainstCount] = {-1, -1, -1, -1, -1}; // Wave.ReverseAgainst*= (-1 none)
};
std::unordered_map<std::string, WeaponKeys> Weapons; // by the weapon's ID, upper case

// The tint of the wave being drawn (Drawing_Wave), none for gamemd's.
bool Tinted = false;
ColorStruct Tint{};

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
	if (!In_Series() || weapon == nullptr) {
		return nullptr;
	}
	auto const found = Weapons.find(Upper(weapon->ID));
	return found != Weapons.end() ? &found->second : nullptr;
}

// An R,G,B key: whether given (three numbers), the colour then.
bool Read_Color(INIClass * ini, char const * section, char const * key, ColorStruct * color)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
		return false;
	}
	int r = 0;
	int g = 0;
	int b = 0;
	if (std::sscanf(value, "%d,%d,%d", &r, &g, &b) != 3) {
		Gamma3::Note_Bad_Triple(section, key, value);
		return false;
	}
	auto const clamp = [](int v) { return static_cast<unsigned char>(v < 0 ? 0 : v > 255 ? 255 : v); };
	*color = ColorStruct{clamp(r), clamp(g), clamp(b)};
	return true;
}

bool Has(INIClass * ini, char const * section, char const * key)
{
	char value[0x10];
	return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
}

// The house colour of whoever fired, black without one.
ColorStruct House_Color(HouseClass const * house)
{
	return house != nullptr ? house->Color : ColorStruct{0, 0, 0};
}

int Cut255(int value)
{
	return value > 0xFF ? 0xFF : value;
}

} // namespace

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	WeaponKeys & keys = Weapons[Upper(section)];
	ColorStruct color{};
	if (Read_Color(ini, section, "Beam.Color", &color)) {
		keys.BeamColored = true;
		keys.BeamColor = color;
	}
	keys.BeamHouse = ini->ReadBool(section, "Beam.IsHouseColor", keys.BeamHouse);
	keys.BeamDuration = ini->ReadInteger(section, "Beam.Duration", keys.BeamDuration);
	if (Has(ini, section, "Beam.Amplitude")) {
		keys.BeamAmplified = true;
		keys.BeamAmplitude = ini->ReadDouble(section, "Beam.Amplitude", keys.BeamAmplitude);
	}
	static char const * const bolts[3] = {"Bolt.Color1", "Bolt.Color2", "Bolt.Color3"};
	for (int i = 0; i < 3; ++i) {
		if (Read_Color(ini, section, bolts[i], &color)) {
			keys.BoltGiven[i] = true;
			keys.BoltColor[i] = color;
		}
	}
	if (Has(ini, section, "Wave.IsLaser") || Has(ini, section, "Wave.IsBigLaser")) {
		bool const big = ini->ReadBool(section, "Wave.IsBigLaser", keys.Laser == 2);
		bool const laser = ini->ReadBool(section, "Wave.IsLaser", keys.Laser == 1);
		keys.Laser = big ? 2 : laser ? 1 : 0;
	}
	// Gamma 11 (Ares 2.0) reads Wave.Color= its own way.
	if (Gamma_Series() < 11 && Read_Color(ini, section, "Wave.Color", &color)) {
		keys.WaveColored = true;
		keys.WaveColor = color;
	}
	keys.WaveHouse = ini->ReadBool(section, "Wave.IsHouseColor", keys.WaveHouse);
	static char const * const against[AgainstCount] = {"Wave.ReverseAgainstVehicles",
		"Wave.ReverseAgainstBuildings", "Wave.ReverseAgainstInfantry", "Wave.ReverseAgainstAircraft",
		"Wave.ReverseAgainstOthers"};
	for (int i = 0; i < AgainstCount; ++i) {
		if (Has(ini, section, against[i])) {
			keys.Reverse[i] = ini->ReadBool(section, against[i], false) ? 1 : 0;
		}
	}
	Read_Bomb_Keys(weapon, ini);
}

void Style_Beam(RadBeam * beam, WeaponTypeClass const * weapon, HouseClass const * house)
{
	WeaponKeys const * const keys = Keys_Of(weapon);
	if (beam == nullptr || keys == nullptr) {
		return;
	}
	if (keys->BeamHouse) {
		beam->SetColor(House_Color(house));
	} else if (keys->BeamColored) {
		beam->SetColor(keys->BeamColor);
	}
	if (keys->BeamDuration >= 0) {
		beam->SetPeriod(keys->BeamDuration);
	}
	if (keys->BeamAmplified) {
		beam->SetAmplitude(keys->BeamAmplitude);
	}
}

bool Bolt_Keys(WeaponTypeClass const * weapon, bool given[3], ColorStruct color[3])
{
	WeaponKeys const * const keys = Keys_Of(weapon);
	if (keys == nullptr || !(keys->BoltGiven[0] || keys->BoltGiven[1] || keys->BoltGiven[2])) {
		return false;
	}
	// By line: 0 the first side line (Color1), 1 the middle (Color3), 2
	// the second side line (Color2).
	static int const key[3] = {0, 2, 1};
	for (int line = 0; line < 3; ++line) {
		given[line] = keys->BoltGiven[key[line]];
		color[line] = keys->BoltColor[key[line]];
	}
	return true;
}

int Laser_Wave(WeaponTypeClass const * weapon)
{
	WeaponKeys const * const keys = Keys_Of(weapon);
	return keys != nullptr ? keys->Laser : 0;
}

bool Wave_Reversed(WeaponTypeClass const * weapon, AbstractClass const * target)
{
	if (!In_Series() || weapon == nullptr) {
		return false;
	}
	Against kind = Others;
	if (target != nullptr) {
		switch (target->WhatAmI()) {
		case AbstractType::Unit:
			kind = Vehicles;
			break;
		case AbstractType::Building:
			kind = Buildings;
			break;
		case AbstractType::Infantry:
			kind = Infantry;
			break;
		case AbstractType::Aircraft:
			kind = Aircraft;
			break;
		default:
			break;
		}
	}
	WeaponKeys const * const keys = Keys_Of(weapon);
	int reverse = keys != nullptr ? keys->Reverse[kind] : -1;
	bool const magnetic = weapon->IsMagBeam;
	if (reverse == -1) {
		reverse = magnetic && kind == Vehicles ? 1 : 0;
	}
	// gamemd's direction is the reversed one for a magnetic beam, the
	// other for the rest: the defaults keep it where the manual's do.
	return magnetic ? reverse == 0 : reverse == 1;
}

bool Drawing_Wave(WaveClass const * wave)
{
	Tinted = false;
	if (wave == nullptr || wave->Owner == nullptr || !In_Series()) {
		return false;
	}
	WeaponTypeClass const * const weapon = wave->Owner->GetWeapon(Wave_Weapon(wave))->WeaponType;
	WeaponKeys const * const keys = Keys_Of(weapon);
	if (Gamma_Series() >= 11) {
		// Gamma 11 (Ares 2.0): Wave.Color= added, Wave.Intensity=
		// multiplied.
		ColorStruct const house = House_Color(wave->Owner->Owner);
		Tinted = Gamma11::Wave_Shade(wave, weapon, keys != nullptr && keys->WaveHouse ? &house : nullptr);
		return Tinted;
	}
	if (keys == nullptr || !(keys->WaveHouse || keys->WaveColored)) {
		return false;
	}
	Tint = keys->WaveHouse ? House_Color(wave->Owner->Owner) : keys->WaveColor;
	Tinted = true;
	return true;
}

ColorStruct const * Wave_Tint()
{
	return Tinted ? &Tint : nullptr;
}

void Tint_Ripple(int raise, int & red, int & green, int & blue)
{
	if (Gamma_Series() >= 11) {
		Gamma11::Shade_Pixel(raise, red, green, blue);
		return;
	}
	red = Cut255(red + ((red * raise * Tint.R / 64) >> 8));
	green = Cut255(green + ((green * raise * Tint.G / 64) >> 8));
	blue = Cut255(blue + ((blue * raise * Tint.B / 64) >> 8));
}

void Tint_Laser(int laser, int & red, int & green, int & blue)
{
	if (Gamma_Series() >= 11) {
		Gamma11::Shade_Pixel(laser, red, green, blue);
		return;
	}
	red = Cut255(((laser * Tint.R) >> 8) + red);
	green = Cut255(((laser * Tint.G) >> 8) + green);
	blue = Cut255(((laser * Tint.B) >> 8) + blue);
}

bool Wave_Damages(WaveClass const * wave)
{
	if (!In_Series() || wave == nullptr || wave->Owner == nullptr) {
		return false;
	}
	WeaponTypeClass const * const weapon = wave->Owner->GetWeapon(Wave_Weapon(wave))->WeaponType;
	return weapon != nullptr && weapon->Warhead != nullptr && weapon->AmbientDamage != 0;
}

void Reset_Waves()
{
	Weapons.clear();
	Tinted = false;
}

} // namespace Gamma1
} // namespace Library
