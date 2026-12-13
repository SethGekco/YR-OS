#include "library/alpha5.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "core/basicstructures.h"
#include "drawing/drawing.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/beta1.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

// Not game functions: library Alpha 5 (alpha5.h).

namespace Library {
namespace Alpha5 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 5;
}

// A warhead's keys, by its ID.
struct WarheadKeys
{
	char ID[0x18 + 1] = "";
	AnimTypeClass * InfDeathAnim = nullptr;
	int ImmunityType = -1; // an index into [ImmunityTypes]
};

DynamicVectorClass<WarheadKeys *> Warheads;

// A weapon's bolt colours, by its ID.
struct WeaponKeys
{
	char ID[0x18 + 1] = "";
	bool CustomColor = false;
	bool Given[3] = {};
	ColorStruct Color[3] = {};
};

DynamicVectorClass<WeaponKeys *> Weapons;

// A bolt's colours (pixel values) for its lines, while it lasts.
struct BoltColors
{
	EBolt const * Bolt = nullptr;
	bool Given[3] = {};
	unsigned Color[3] = {};
};

DynamicVectorClass<BoltColors *> Bolts;

// An aircraft type's custom missile keys (in TechnoKeys).
struct MissileKeys
{
	bool Custom = false;
	bool AccelerationGiven = false;
	float Acceleration = 0.0f;
	bool AltitudeGiven = false;
	int Altitude = 0;
	bool BodyLengthGiven = false;
	int BodyLength = 0;
	bool DamageGiven = false;
	int Damage = 0;
	bool EliteDamageGiven = false;
	int EliteDamage = 0;
	WarheadTypeClass * Warhead = nullptr;
	WarheadTypeClass * EliteWarhead = nullptr;
	RocketStruct Rocket; // the values last given out
};

// A techno type's keys, by its ID.
struct TechnoKeys
{
	char ID[0x18 + 1] = "";
	bool DontSayUnitLost = false;
	// By rank (rookie, veteran, elite): the immunities, the bounty the
	// unit gets for a kill and its bounty when killed, each with whether
	// its key was given.
	DynamicVectorClass<int> Immune[3];
	bool ImmuneGiven[3] = {};
	bool GetsBounty[3] = {};
	bool GetsGiven[3] = {};
	int Bounty[3] = {};
	bool BountyGiven[3] = {};
	MissileKeys Missile;
};

// [ImmunityTypes], in the list's order.
DynamicVectorClass<char *> ImmunityNames;

// [CombatDamage]'s bounty keys.
double BountyCostMult[3] = {};
AnimTypeClass * BountyAnim = nullptr;

DynamicVectorClass<TechnoKeys *> Technos;

// [General] ScreenshotFileName=, empty when not given (room for a form
// longer than gamemd's 127-character name, which then names nothing).
char ScreenshotForm[0x200] = "";

template <class Keys>
Keys * Keys_Of(DynamicVectorClass<Keys *> const & list, char const * id)
{
	for (int index = 0; index < list.Count; ++index) {
		if (std::strcmp(list.Items[index]->ID, id) == 0) {
			return list.Items[index];
		}
	}
	return nullptr;
}

template <class Keys>
Keys * Made(DynamicVectorClass<Keys *> & list, char const * id)
{
	Keys * keys = Keys_Of(list, id);
	if (keys == nullptr) {
		keys = new Keys;
		std::strncpy(keys->ID, id, sizeof(keys->ID) - 1);
		list.AddItem(keys);
	}
	return keys;
}

template <class Keys>
void Forget(DynamicVectorClass<Keys *> & list)
{
	for (int index = 0; index < list.Count; ++index) {
		delete list.Items[index];
	}
	list.Clear();
}

int Immunity_Index(char const * name)
{
	for (int index = 0; index < ImmunityNames.Count; ++index) {
		if (Platform_Stricmp(ImmunityNames.Items[index], name) == 0) {
			return index;
		}
	}
	return -1;
}

void Forget_Immunity_Names()
{
	for (int index = 0; index < ImmunityNames.Count; ++index) {
		delete[] ImmunityNames.Items[index];
	}
	ImmunityNames.Clear();
}

// A name with its ends trimmed of blanks.
char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		--end;
	}
	*end = '\0';
	return text;
}

// 0 rookie, 1 veteran, 2 elite.
int Rank(TechnoClass const * techno)
{
	return techno->Veterancy.IsElite() ? 2 : techno->Veterancy.IsVeteran() ? 1 : 0;
}

TechnoKeys const * Keys_Of_Techno(TechnoClass * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	return type != nullptr ? Keys_Of(Technos, type->ID) : nullptr;
}

// Whether a type gets a bounty at a rank: the rank's own key, else
// GetsBounty's.
bool Gets_Bounty(TechnoKeys const * keys, int rank)
{
	if (keys->GetsGiven[rank]) {
		return keys->GetsBounty[rank];
	}
	return keys->GetsGiven[0] && keys->GetsBounty[0];
}

int Bolt_Index(EBolt const * bolt)
{
	for (int index = 0; index < Bolts.Count; ++index) {
		if (Bolts.Items[index]->Bolt == bolt) {
			return index;
		}
	}
	return -1;
}

void Forget_Bolts()
{
	for (int index = 0; index < Bolts.Count; ++index) {
		delete Bolts.Items[index];
	}
	Bolts.Clear();
}

// A custom missile's keys, null for another type.
MissileKeys * Missile_Of(AircraftTypeClass const * type)
{
	if (type == nullptr || !In_Series()) {
		return nullptr;
	}
	TechnoKeys * const keys = Keys_Of(Technos, type->ID);
	return keys != nullptr && keys->Missile.Custom ? &keys->Missile : nullptr;
}

// Whether a screenshot form has exactly one number: %d with flags and a
// width at most, %% for a percent sign, nothing else after a %.
bool Usable_Form(char const * form)
{
	int numbers = 0;
	for (char const * at = form; *at != '\0'; ++at) {
		if (*at != '%') {
			continue;
		}
		++at;
		if (*at == '%') {
			continue;
		}
		while (*at == '-' || *at == '+' || *at == ' ' || *at == '#' || *at == '0') {
			++at;
		}
		while (*at >= '0' && *at <= '9') {
			++at;
		}
		if (*at != 'd') {
			return false;
		}
		++numbers;
	}
	return numbers == 1;
}

} // namespace

bool Renamed()
{
	return In_Series();
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	char value[0x80];
	if (ini->ReadString(warhead->ID, "InfDeathAnim", "", value, sizeof(value)) != 0) {
		Made(Warheads, warhead->ID)->InfDeathAnim = AnimTypeClass::FindOrAllocate(value);
	}
	if (ini->ReadString(warhead->ID, "ImmunityType", "", value, sizeof(value)) != 0) {
		Made(Warheads, warhead->ID)->ImmunityType = Immunity_Index(Trim(value));
	}
}

AnimTypeClass * Inf_Death_Anim(WarheadTypeClass const * warhead, int death)
{
	if (warhead == nullptr || !In_Series() || death != warhead->InfDeath) {
		return nullptr;
	}
	WarheadKeys const * const keys = Keys_Of(Warheads, warhead->ID);
	return keys != nullptr ? keys->InfDeathAnim : nullptr;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x200];
	auto const has = [&](char const * key) {
		return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
	};
	if (has("DontSayUnitLost")) {
		TechnoKeys * const keys = Made(Technos, section);
		keys->DontSayUnitLost = ini->ReadBool(section, "DontSayUnitLost", keys->DontSayUnitLost);
	}
	static char const * const ImmuneKeys[3] = {"ImmuneTo", "VeteranImmuneTo", "EliteImmuneTo"};
	static char const * const GetsKeys[3] = {"GetsBounty", "VeteranGetsBounty", "EliteGetsBounty"};
	static char const * const BountyKeys[3] = {"Bounty", "VeteranBounty", "EliteBounty"};
	for (int rank = 0; rank < 3; ++rank) {
		if (has(ImmuneKeys[rank])) {
			TechnoKeys * const keys = Made(Technos, section);
			keys->ImmuneGiven[rank] = true;
			keys->Immune[rank].Clear();
			for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
				int const index = Immunity_Index(Trim(piece));
				if (index >= 0) {
					keys->Immune[rank].AddItem(index);
				}
			}
		}
		if (has(GetsKeys[rank])) {
			TechnoKeys * const keys = Made(Technos, section);
			keys->GetsGiven[rank] = true;
			keys->GetsBounty[rank] = ini->ReadBool(section, GetsKeys[rank], keys->GetsBounty[rank]);
		}
		if (has(BountyKeys[rank])) {
			TechnoKeys * const keys = Made(Technos, section);
			keys->BountyGiven[rank] = true;
			keys->Bounty[rank] = ini->ReadInteger(section, BountyKeys[rank], keys->Bounty[rank]);
		}
	}
	// Custom missiles (aircraft; read for any type, used for aircraft).
	auto const missile = [&]() -> MissileKeys & {
		return Made(Technos, section)->Missile;
	};
	if (has("IsCustomMissile")) {
		missile().Custom = ini->ReadBool(section, "IsCustomMissile", missile().Custom);
	}
	if (has("MissileAcceleration")) {
		missile().AccelerationGiven = true;
		missile().Acceleration = static_cast<float>(ini->ReadDouble(section, "MissileAcceleration", 0.0));
	}
	auto const number = [&](char const * key, bool MissileKeys::*given, int MissileKeys::*field) {
		if (has(key)) {
			missile().*given = true;
			missile().*field = ini->ReadInteger(section, key, missile().*field);
		}
	};
	number("MissileAltitude", &MissileKeys::AltitudeGiven, &MissileKeys::Altitude);
	number("MissileBodyLength", &MissileKeys::BodyLengthGiven, &MissileKeys::BodyLength);
	number("MissileDamage", &MissileKeys::DamageGiven, &MissileKeys::Damage);
	number("MissileEliteDamage", &MissileKeys::EliteDamageGiven, &MissileKeys::EliteDamage);
	if (has("MissileWarhead")) {
		missile().Warhead = WarheadTypeClass::FindOrAllocate(Trim(value));
	}
	if (has("MissileEliteWarhead")) {
		missile().EliteWarhead = WarheadTypeClass::FindOrAllocate(Trim(value));
	}
}

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	char const * const section = weapon->ID;
	char value[0x80];
	if (ini->ReadString(section, "IsCustomColor", "", value, sizeof(value)) != 0) {
		WeaponKeys * const keys = Made(Weapons, section);
		keys->CustomColor = ini->ReadBool(section, "IsCustomColor", keys->CustomColor);
	}
	static char const * const ColorKeys[3] = {"EBoltColor1", "EBoltColor2", "EBoltColor3"};
	for (int line = 0; line < 3; ++line) {
		if (ini->ReadString(section, ColorKeys[line], "", value, sizeof(value)) == 0) {
			continue;
		}
		// Three numbers as the rules' Read3Bytes takes them (missing ones 0).
		int red = 0;
		int green = 0;
		int blue = 0;
		std::sscanf(value, "%d,%d,%d", &red, &green, &blue);
		WeaponKeys * const keys = Made(Weapons, section);
		keys->Given[line] = true;
		keys->Color[line].R = static_cast<unsigned char>(red);
		keys->Color[line].G = static_cast<unsigned char>(green);
		keys->Color[line].B = static_cast<unsigned char>(blue);
	}
}

void Color_Bolt(EBolt const * bolt, WeaponTypeClass const * weapon)
{
	if (bolt == nullptr || weapon == nullptr) {
		return;
	}
	bool given[3] = {};
	ColorStruct shades[3] = {};
	if (Gamma1::In_Series()) {
		// Gamma 1 (Ares 0.1): Bolt.Color1= to Color3=.
		if (!Gamma1::Bolt_Keys(weapon, given, shades)) {
			return;
		}
	} else {
		if (!In_Series()) {
			return;
		}
		WeaponKeys const * const keys = Keys_Of(Weapons, weapon->ID);
		if (keys == nullptr || !keys->CustomColor || !(keys->Given[0] || keys->Given[1] || keys->Given[2])) {
			return;
		}
		for (int line = 0; line < 3; ++line) {
			given[line] = keys->Given[line];
			shades[line] = keys->Color[line];
		}
	}
	int index = Bolt_Index(bolt);
	if (index == -1) {
		Bolts.AddItem(new BoltColors);
		index = Bolts.Count - 1;
	}
	BoltColors & colors = *Bolts.Items[index];
	colors.Bolt = bolt;
	for (int line = 0; line < 3; ++line) {
		colors.Given[line] = given[line];
		ColorStruct const & color = shades[line];
		colors.Color[line] = Drawing::RGB_To_Int(color.R, color.G, color.B);
	}
}

bool Bolt_Color(EBolt const * bolt, int line, unsigned * color)
{
	if (Bolts.Count == 0 || line < 0 || line > 2) {
		return false;
	}
	int const index = Bolt_Index(bolt);
	if (index == -1 || !Bolts.Items[index]->Given[line]) {
		return false;
	}
	*color = Bolts.Items[index]->Color[line];
	return true;
}

void Forget_Bolt(EBolt const * bolt)
{
	int const index = Bolts.Count != 0 ? Bolt_Index(bolt) : -1;
	if (index != -1) {
		delete Bolts.Items[index];
		Bolts.RemoveItem(index);
	}
}

bool Cloakable_Any()
{
	return In_Series();
}

RocketStruct const * Custom_Rocket(AircraftTypeClass const * type)
{
	MissileKeys * const keys = Missile_Of(type);
	if (keys == nullptr) {
		return nullptr;
	}
	RulesClass const * const rules = RulesClass::Instance;
	keys->Rocket = type == rules->V3Rocket.Type ? rules->V3Rocket : type == rules->CMisl.Type ? rules->CMisl : rules->DMisl;
	if (keys->AccelerationGiven) {
		keys->Rocket.Acceleration = keys->Acceleration;
	}
	if (keys->AltitudeGiven) {
		keys->Rocket.Altitude = keys->Altitude;
	}
	if (keys->BodyLengthGiven) {
		keys->Rocket.BodyLength = keys->BodyLength;
	}
	if (keys->DamageGiven) {
		keys->Rocket.Damage = keys->Damage;
	}
	if (keys->EliteDamageGiven) {
		keys->Rocket.EliteDamage = keys->EliteDamage;
	}
	return &keys->Rocket;
}

WarheadTypeClass * Missile_Warhead(AircraftTypeClass const * type, bool elite)
{
	MissileKeys const * const keys = Missile_Of(type);
	if (keys == nullptr) {
		return nullptr;
	}
	if (elite && keys->EliteWarhead != nullptr) {
		return keys->EliteWarhead;
	}
	if (keys->Warhead != nullptr) {
		return keys->Warhead;
	}
	RulesClass const * const rules = RulesClass::Instance;
	if (type == rules->V3Rocket.Type) {
		return elite ? rules->V3EliteWarhead : rules->V3Warhead;
	}
	if (type == rules->CMisl.Type) {
		return elite ? rules->CMislEliteWarhead : rules->CMislWarhead;
	}
	return elite ? rules->DMislEliteWarhead : rules->DMislWarhead;
}

bool Immune(TechnoClass * techno, WarheadTypeClass const * warhead)
{
	if (techno == nullptr || warhead == nullptr || !In_Series()) {
		return false;
	}
	WarheadKeys const * const kind = Keys_Of(Warheads, warhead->ID);
	if (kind == nullptr || kind->ImmunityType < 0) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of_Techno(techno);
	if (keys == nullptr) {
		return false;
	}
	int rank = Rank(techno);
	while (rank > 0 && !keys->ImmuneGiven[rank]) {
		--rank;
	}
	DynamicVectorClass<int> const & list = keys->Immune[rank];
	for (int index = 0; index < list.Count; ++index) {
		if (list.Items[index] == kind->ImmunityType) {
			return true;
		}
	}
	return false;
}

void Give_Bounty(TechnoClass * victim, TechnoClass * destroyer, int cost)
{
	if (victim == nullptr || destroyer == nullptr || !In_Series()) {
		return;
	}
	HouseClass * const earner = destroyer->Owner;
	if (earner == nullptr || earner->IsAlliedWith(victim->Owner)) {
		return;
	}
	TechnoKeys const * const killer = Keys_Of_Techno(destroyer);
	if (killer == nullptr || !Gets_Bounty(killer, Rank(destroyer))) {
		return;
	}
	int const rank = Rank(victim);
	TechnoKeys const * const killed = Keys_Of_Techno(victim);
	int bounty = 0;
	if (killed != nullptr && killed->BountyGiven[rank]) {
		bounty = killed->Bounty[rank];
	} else {
		bounty = static_cast<int>(static_cast<double>(cost) * BountyCostMult[rank]);
	}
	if (bounty <= 0) {
		return;
	}
	earner->GiveMoney(bounty);
	if (BountyAnim != nullptr) {
		GameNew<AnimClass>(BountyAnim, destroyer->Location, 0, 1, 0x600u, 0, false);
	}
}

bool Dont_Say_Unit_Lost(TechnoTypeClass const * type)
{
	if (type == nullptr || !In_Series()) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of(Technos, type->ID);
	return keys != nullptr && keys->DontSayUnitLost;
}

void Read_General(CCINIClass * ini)
{
	char value[sizeof(ScreenshotForm)];
	if (ini->ReadString("General", "ScreenshotFileName", "", value, sizeof(value)) != 0) {
		std::strcpy(ScreenshotForm, value);
	}
	Read_Slider(ini);
	// [ImmunityTypes]: a section that is absent leaves the list; a name
	// listed twice counts once.
	char const * const immunities = "ImmunityTypes";
	if (ini->GetSection(immunities) != nullptr) {
		Forget_Immunity_Names();
		int const count = ini->GetKeyCount(immunities);
		for (int index = 0; index < count; ++index) {
			char const * const key = ini->GetKeyName(immunities, index);
			if (key == nullptr || ini->ReadString(immunities, key, "", value, sizeof(value)) == 0) {
				continue;
			}
			char const * const name = Trim(value);
			if (*name == '\0' || Immunity_Index(name) >= 0) {
				continue;
			}
			char * const copy = new char[std::strlen(name) + 1];
			std::strcpy(copy, name);
			ImmunityNames.AddItem(copy);
		}
	}
	static char const * const MultKeys[3] = {"BountyCostMult", "VeteranBountyCostMult", "EliteBountyCostMult"};
	for (int rank = 0; rank < 3; ++rank) {
		BountyCostMult[rank] = ini->ReadDouble("CombatDamage", MultKeys[rank], BountyCostMult[rank]);
	}
	if (ini->ReadString("CombatDamage", "BountyAnim", "", value, sizeof(value)) != 0) {
		BountyAnim = AnimTypeClass::FindOrAllocate(value);
	}
}

bool Screenshot_Name(char * name, int size, int number)
{
	// NPatch 1.00: "not work" (Changing_the_screenshot_file_names.htm).
	if (!In_Series() || Beta1::In_Series() || ScreenshotForm[0] == '\0' || !Usable_Form(ScreenshotForm)) {
		return false;
	}
	int const written = std::snprintf(name, static_cast<std::size_t>(size), ScreenshotForm, number);
	return written > 0 && written < size;
}

void Reset()
{
	Forget(Warheads);
	Forget(Technos);
	Forget(Weapons);
	Forget_Bolts();
	Forget_Immunity_Names();
	for (double & mult : BountyCostMult) {
		mult = 0.0;
	}
	BountyAnim = nullptr;
	ScreenshotForm[0] = '\0';
	Reset_Storms();
	Reset_Slider();
}

} // namespace Alpha5
} // namespace Library
