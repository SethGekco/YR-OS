#include "library/gamma4.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "core/basicstructures.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma3.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 4, Ares 0.4: its keys on building and
// superweapon types, the release note, -LOG-CSF, and the rulesmd.ini
// defaults of the series before it; gamma4.h.

namespace Library {
namespace Gamma4 {

namespace {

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

// A sound key: `sound` when not given, -1 for a name that is no sound.
int Sound_Key(INIClass * ini, char const * section, char const * key, int sound)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) < 1) {
		return sound;
	}
	return VocClass::FindIndex(value);
}

struct BuildingKeys
{
	int GateDown = -2;       // GateDownSound= (-2 not given)
	int GateUp = -2;         // GateUpSound=
	bool KeepRadar = false;  // SpyEffect.KeepRadar=
};
std::unordered_map<std::string, BuildingKeys> Buildings; // by the type's ID, upper case

struct SuperKeys
{
	bool SelectGiven = false;
	std::string Select;  // EVA.SelectTarget= ("" for none)
	int Activation = -2; // SW.ActivationSound= (-2 not given)
};
std::unordered_map<std::string, SuperKeys> Supers; // by the type's ID, upper case

// [AircraftType] Crashable=no: the types' IDs, upper case.
std::set<std::string> NotCrashable;

// [Country] VeteranBuildings=: by the country's ID, the types' IDs, upper
// case.
std::unordered_map<std::string, std::vector<std::string>> VeteranBuildings;

// SpyEffect.KeepRadar=: by the spied house's index, the spies' houses'
// bits kept in its RadarVisibleTo.
std::map<int, unsigned> KeptRadar;

// The animation whose damage is being dealt (AnimClass's two calls).
AnimClass const * Damaging = nullptr;

bool LogCsf = false;
std::set<std::string> LoggedLabels; // upper case

// The six globals as the last read of rulesmd.ini left them.
struct FirstRead
{
	bool Taken = false;
	int BombAttach = -1;
	int BombTicking = -1;
	TypeList<int> LightningSounds;
	TypeList<AnimTypeClass *> Clouds;
	TypeList<AnimTypeClass *> Bolts;
	TypeList<AnimTypeClass *> Debris;
};
FirstRead & First()
{
	static FirstRead first;
	return first;
}

bool Is_Switch(char const * arg, char const * name)
{
	if (arg == nullptr) {
		return false;
	}
	std::size_t index = 0;
	for (; name[index] != '\0'; ++index) {
		char c = arg[index];
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
		if (c != name[index]) {
			return false;
		}
	}
	return arg[index] == '\0';
}

} // namespace

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	Read_Effect(type, ini); // AttachEffect.*
	char const * const section = type->ID;
	std::string const id = Upper(section);
	if (type->WhatAmI() == AbstractType::AircraftType) {
		// The type's own Crashable= (gamemd reads it for every techno type,
		// default no); Ares's default for aircraft is yes.
		char value[0x10];
		if (ini == CCINIClass::INI_Rules) {
			NotCrashable.erase(id);
		}
		if (ini->ReadString(section, "Crashable", "", value, sizeof(value)) > 0) {
			if (ini->ReadBool(section, "Crashable", true)) {
				NotCrashable.erase(id);
			} else {
				NotCrashable.insert(id);
			}
		}
		return;
	}
	if (type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	// Read afresh with the rules; a game mode's or a map's keys go on top.
	if (ini == CCINIClass::INI_Rules) {
		Buildings.erase(id);
	}
	BuildingKeys & keys = Buildings[id];
	keys.GateDown = Sound_Key(ini, section, "GateDownSound", keys.GateDown);
	keys.GateUp = Sound_Key(ini, section, "GateUpSound", keys.GateUp);
	keys.KeepRadar = ini->ReadBool(section, "SpyEffect.KeepRadar", keys.KeepRadar);
}

int Gate_Sound(TechnoTypeClass const * type, bool opening, int sound)
{
	if (!In_Series() || type == nullptr || Buildings.empty()) {
		return sound;
	}
	auto const found = Buildings.find(Upper(type->ID));
	if (found == Buildings.end()) {
		return sound;
	}
	int const own = opening ? found->second.GateDown : found->second.GateUp;
	return own != -2 ? own : sound;
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	std::string const id = Upper(section);
	if (ini == CCINIClass::INI_Rules) {
		Supers.erase(id);
	}
	SuperKeys & keys = Supers[id];
	char value[0x40];
	if (ini->ReadString(section, "EVA.SelectTarget", "", value, sizeof(value)) > 0) {
		keys.SelectGiven = true;
		keys.Select = Upper(value) == "NONE" ? "" : value;
	}
	keys.Activation = Sound_Key(ini, section, "SW.ActivationSound", keys.Activation);
}

char const * Select_Target_Line(SuperWeaponTypeClass const * type, char const * line)
{
	if (!In_Series() || type == nullptr || Supers.empty()) {
		return line;
	}
	auto const found = Supers.find(Upper(type->ID));
	if (found == Supers.end() || !found->second.SelectGiven) {
		return line;
	}
	return found->second.Select.empty() ? nullptr : found->second.Select.c_str();
}

int Delivery_Sound(char const * weapon)
{
	if (!In_Series() || weapon == nullptr || Supers.empty()) {
		return -1;
	}
	auto const found = Supers.find(Upper(weapon));
	return found != Supers.end() && found->second.Activation >= 0 ? found->second.Activation : -1;
}

void Delivered(char const * weapon, CellStruct const & cell)
{
	int const sound = Delivery_Sound(weapon);
	if (sound < 0) {
		return;
	}
	CoordStruct const where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	VocClass::PlayAt(sound, where, nullptr);
}

void Start_Up(int argc, char const * const * argv)
{
	LogCsf = false;
	if (!In_Series() || argv == nullptr) {
		return;
	}
	for (int i = 1; i < argc; ++i) {
		if (Is_Switch(argv[i], "-LOG-CSF")) {
			LogCsf = true;
		}
	}
}

bool Logs_Csf()
{
	return In_Series() && LogCsf;
}

void Note_Missing(char const * label)
{
	if (!Logs_Csf() || label == nullptr) {
		return;
	}
	// "Each label is written only once" (labels compare without case, as
	// the table's do).
	if (LoggedLabels.insert(Upper(label)).second) {
		Debug::Log("[CSFLoader] %s\n", label);
	}
}

WideChar const * Release_Note()
{
	if (!In_Series() || !StringTable::IsLoaded || StringTable::Labels == nullptr) {
		return nullptr;
	}
	// Found in the tables, else ares.mix's empty text (Gamma 1's strings).
	WideChar const * const text = StringTable::LoadString("TXT_RELEASE_NOTE", nullptr, nullptr, 0);
	return text != nullptr && text[0] != 0 ? text : nullptr;
}

void Draw_Release_Note(Surface * surface)
{
	if (surface == nullptr) {
		return;
	}
	WideChar const * const note = Release_Note();
	if (note == nullptr) {
		return;
	}
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	BitFont * const font = BitFont::Instance;
	int const line = font != nullptr && font->InternalPTR != nullptr ? font->InternalPTR->FontHeight : 16;
	// The lower left corner; above Gamma 3's FPS counter while that shows
	// (modelled: the page gives the corner only).
	int const rows = Gamma3::Fps_Shown() ? 2 : 1;
	Point2D const at{2, bounds.Height - rows * (line + 2)};
	RectangleStruct box;
	Drawing::GetTextDimensions(&box, note, at, 0, 1, 0);
	surface->FillRect(box, Drawing::RGB_To_Int(0, 0, 0));
	Point2D printed;
	Simple_Text_Print_Wide(&printed, note, surface, &bounds, &at, Drawing::RGB_To_Int(255, 0, 0), 0, 0, true);
}

void Rules_Read(RulesClass const * rules, CCINIClass const * ini)
{
	if (rules == nullptr || ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	FirstRead & first = First();
	first.Taken = true;
	first.BombAttach = rules->BombAttachSound;
	first.BombTicking = rules->BombTickingSound;
	first.LightningSounds = rules->LightningSounds;
	first.Clouds = rules->WeatherConClouds;
	first.Bolts = rules->WeatherConBolts;
	first.Debris = rules->MetallicDebris;
}

bool First_Read_Defaults()
{
	int const series = Gamma_Series();
	return series >= 1 && series < 4 && First().Taken;
}

int Bomb_Sound_Default(bool attach, int live)
{
	if (!First_Read_Defaults()) {
		return live;
	}
	return attach ? First().BombAttach : First().BombTicking;
}

TypeList<int> const & Lightning_Sounds_Default(TypeList<int> const & live)
{
	return First_Read_Defaults() ? First().LightningSounds : live;
}

TypeList<AnimTypeClass *> const & Lightning_Anims_Default(Anims which, TypeList<AnimTypeClass *> const & live)
{
	if (!First_Read_Defaults()) {
		return live;
	}
	switch (which) {
	case Anims::Clouds:
		return First().Clouds;
	case Anims::Bolts:
		return First().Bolts;
	case Anims::Debris:
		return First().Debris;
	}
	return live;
}

bool Explodes_In_Air(TechnoTypeClass const * type)
{
	return In_Series() && type != nullptr && !NotCrashable.empty() && NotCrashable.count(Upper(type->ID)) != 0;
}

void Read_Country(HouseTypeClass const * country, INIClass * ini)
{
	if (!In_Series() || country == nullptr || ini == nullptr) {
		return;
	}
	// Gamma 7 (Ares 0.A): [Country] Degrades.
	Gamma7::Read_Degrade_Country(country, ini);
	char const * const section = country->ID;
	std::string const id = Upper(section);
	if (ini == CCINIClass::INI_Rules) {
		VeteranBuildings.erase(id);
	}
	char value[0x200];
	if (ini->ReadString(section, "VeteranBuildings", "", value, sizeof(value)) < 1) {
		return;
	}
	std::vector<std::string> & list = VeteranBuildings[id];
	list.clear();
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ') {
			++piece;
		}
		std::string name = Upper(piece);
		while (!name.empty() && name.back() == ' ') {
			name.pop_back();
		}
		if (!name.empty()) {
			list.push_back(name);
		}
	}
}

bool Veteran_Building(HouseTypeClass const * country, TechnoTypeClass const * type)
{
	if (!In_Series() || country == nullptr || type == nullptr || VeteranBuildings.empty()
		|| type->WhatAmI() != AbstractType::BuildingType) {
		return false;
	}
	auto const found = VeteranBuildings.find(Upper(country->ID));
	if (found == VeteranBuildings.end()) {
		return false;
	}
	std::string const id = Upper(type->ID);
	for (std::string const & name : found->second) {
		if (name == id) {
			return true;
		}
	}
	return false;
}

void Radar_Spied(TechnoTypeClass const * type, HouseClass const * owner, unsigned spyBit)
{
	if (!In_Series() || type == nullptr || owner == nullptr || Buildings.empty()) {
		return;
	}
	auto const found = Buildings.find(Upper(type->ID));
	if (found != Buildings.end() && found->second.KeepRadar) {
		KeptRadar[owner->ArrayIndex] |= spyBit;
	}
}

unsigned Kept_Radar(HouseClass const * owner)
{
	if (!In_Series() || owner == nullptr || KeptRadar.empty()) {
		return 0;
	}
	auto const found = KeptRadar.find(owner->ArrayIndex);
	return found != KeptRadar.end() ? found->second : 0;
}

bool Cameo_Unaffordable(SuperClass const * super)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr || super->Owner == nullptr) {
		return false;
	}
	// Gamma 1's Money.Amount=, negative for a cost (Gamma 2 aborts the
	// launch then).
	int const amount = Gamma1::Money_Amount(super->Type);
	return amount < 0 && super->Owner->Available_Money() < -amount;
}

void Anim_Damage(AnimClass const * anim)
{
	Damaging = anim;
}

HouseClass * Anim_Damage_House()
{
	// From series 1: the 0.4 page says owned animations respected
	// AffectsEnemies= before it.
	if (Damaging == nullptr || Gamma_Series() < 1) {
		return nullptr;
	}
	return Damaging->Owner;
}

bool Spares_Ally(WarheadTypeClass const * warhead, ObjectClass const * attacker, HouseClass const * house,
	HouseClass const * victim)
{
	// Gamma 11 (Ares 2.0): AffectsOwner= for the house's own.
	if (!In_Series() || warhead == nullptr || Gamma11::Affects_House(warhead, house, victim) || attacker != nullptr
		|| house == nullptr
		|| victim == nullptr || Damaging == nullptr) {
		return false;
	}
	return house->IsAlliedWith(victim);
}

void Scenario_Cleared()
{
	KeptRadar.clear();
	Damaging = nullptr;
	Effects_Cleared();
}

void Reset_Keys()
{
	Buildings.clear();
	Supers.clear();
	NotCrashable.clear();
	VeteranBuildings.clear();
	KeptRadar.clear();
	Damaging = nullptr;
	LoggedLabels.clear();
	LogCsf = false;
	FirstRead & first = First();
	first.Taken = false;
	first.LightningSounds.Clear();
	first.Clouds.Clear();
	first.Bolts.Clear();
	first.Debris.Clear();
}

} // namespace Gamma4
} // namespace Library
