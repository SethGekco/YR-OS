#include "library/gamma1.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's "Additional ArmorTypes and
// Verses" and "Warhead Verses' Special Values" (the manual's [ArmorTypes],
// Versus.<armor>=, Versus.<armor>.ForceFire=, .Retaliate=,
// .PassiveAcquire=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// [ArmorTypes]: armor 11 is the first, and on.
struct Armor
{
	std::string Name; // upper case
	std::string Shown; // as the section gives it
	int Base = -1;    // the armor whose verses it takes, -1 for Value
	double Value = 1.0;
};
std::vector<Armor> Armors;

// The behaviours a warhead's keys give against one armor (-1 not given).
struct Behaviour
{
	signed char ForceFire = -1;
	signed char Retaliate = -1;
	signed char PassiveAcquire = -1;
};

struct WarheadKeys
{
	std::unordered_map<std::string, double> Versus;      // by armor name, upper case
	std::unordered_map<std::string, Behaviour> Behaviours;
	std::vector<double> Made;                            // armor 11's verse first
	unsigned MadeAt = 0;                                 // the Generation Made is of
};
std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;

// Bumped by every read: the warheads' verses are made again.
unsigned Generation = 1;

std::string Upper(char const * text, std::size_t length)
{
	std::string out(text, length);
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

std::string Trimmed(char const * text, bool upper = true)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::size_t length = std::strlen(text);
	while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\t')) {
		--length;
	}
	return upper ? Upper(text, length) : std::string(text, length);
}

// A percentage or a plain number, as a Verses piece is read; false for
// anything else (a name).
bool Number(std::string const & text, double * value)
{
	if (text.empty()) {
		return false;
	}
	char const first = text[0];
	if (!(first == '-' || first == '+' || first == '.' || (first >= '0' && first <= '9'))) {
		return false;
	}
	*value = WarheadTypeClass::ReadVerse(text.c_str());
	return true;
}

int Custom_Index(std::string const & upper)
{
	for (std::size_t index = 0; index < Armors.size(); ++index) {
		if (Armors[index].Name == upper) {
			return 11 + static_cast<int>(index);
		}
	}
	return -1;
}

char const * const Eleven[11] = {
	"NONE", "FLAK", "PLATE", "LIGHT", "MEDIUM", "HEAVY", "WOOD", "STEEL", "CONCRETE", "SPECIAL_1", "SPECIAL_2",
};

int Index_Of(std::string const & upper)
{
	for (int index = 0; index < 11; ++index) {
		if (upper == Eleven[index]) {
			return index;
		}
	}
	return Custom_Index(upper);
}

// The upper-case name behaviours are kept by, any of the armors.
char const * Key_Name(int armor)
{
	if (armor >= 0 && armor < 11) {
		return Eleven[armor];
	}
	std::size_t const index = static_cast<std::size_t>(armor - 11);
	return armor >= 11 && index < Armors.size() ? Armors[index].Name.c_str() : nullptr;
}

WarheadKeys & Keys_Of(WarheadTypeClass const * warhead)
{
	return Warheads[warhead];
}

// The warhead's verses against the custom armors, made again after a read.
std::vector<double> const & Made_Verses(WarheadTypeClass const * warhead)
{
	WarheadKeys & keys = Keys_Of(warhead);
	if (keys.MadeAt == Generation && keys.Made.size() == Armors.size()) {
		return keys.Made;
	}
	keys.Made.assign(Armors.size(), 1.0);
	for (std::size_t index = 0; index < Armors.size(); ++index) {
		Armor const & armor = Armors[index];
		auto const given = keys.Versus.find(armor.Name);
		if (given != keys.Versus.end()) {
			keys.Made[index] = given->second;
		} else if (armor.Base >= 0 && armor.Base < 11) {
			keys.Made[index] = warhead->Verses[armor.Base];
		} else if (armor.Base >= 11 && static_cast<std::size_t>(armor.Base - 11) < index) {
			keys.Made[index] = keys.Made[armor.Base - 11];
		} else {
			keys.Made[index] = armor.Value;
		}
	}
	keys.MadeAt = Generation;
	return keys.Made;
}

Behaviour const * Behaviour_Of(WarheadTypeClass const * warhead, int armor)
{
	auto const keys = Warheads.find(warhead);
	if (keys == Warheads.end() || keys->second.Behaviours.empty()) {
		return nullptr;
	}
	char const * const name = Key_Name(armor);
	if (name == nullptr) {
		return nullptr;
	}
	auto const found = keys->second.Behaviours.find(name);
	return found != keys->second.Behaviours.end() ? &found->second : nullptr;
}

} // namespace

void Read_Armor_Types(INIClass * ini)
{
	static char const Section[] = "ArmorTypes";
	if (ini == nullptr || ini->GetSection(Section) == nullptr) {
		return;
	}
	int const count = ini->GetKeyCount(Section);
	char value[0x80];
	for (int index = 0; index < count; ++index) {
		char const * const key = ini->GetKeyName(Section, index);
		if (key == nullptr) {
			continue;
		}
		std::string const name = Trimmed(key);
		int const at = Index_Of(name);
		if (name.empty() || (at >= 0 && at < 11)) {
			continue; // the eleven are not declared again
		}
		ini->ReadString(Section, key, "", value, sizeof(value));
		Armor armor;
		armor.Name = name;
		armor.Shown = Trimmed(key, false);
		std::string const base = Trimmed(value);
		double number = 1.0;
		if (Number(base, &number)) {
			armor.Value = number;
		} else {
			armor.Base = Index_Of(base); // unknown or itself: 100%
			if (armor.Base == Custom_Index(name)) {
				armor.Base = -1;
			}
		}
		int const known = Custom_Index(name);
		if (known != -1) {
			Armors[known - 11] = armor;
		} else {
			Armors.push_back(armor);
		}
	}
	++Generation;
}

void Read_Warhead_Versus(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	int const count = ini->GetKeyCount(section);
	char value[0x40];
	WarheadKeys & keys = Keys_Of(warhead);
	for (int index = 0; index < count; ++index) {
		char const * const key = ini->GetKeyName(section, index);
		if (key == nullptr || std::strlen(key) <= 7 || Upper(key, 7) != "VERSUS.") {
			continue;
		}
		std::string const rest = Upper(key + 7, std::strlen(key + 7));
		ini->ReadString(section, key, "", value, sizeof(value));
		static char const * const Flags[3] = {".FORCEFIRE", ".RETALIATE", ".PASSIVEACQUIRE"};
		bool flagged = false;
		for (int flag = 0; flag < 3; ++flag) {
			std::size_t const length = std::strlen(Flags[flag]);
			if (rest.size() > length && rest.compare(rest.size() - length, length, Flags[flag]) == 0) {
				std::string const armor = rest.substr(0, rest.size() - length);
				Behaviour & behaviour = keys.Behaviours[armor];
				signed char & answer = flag == 0 ? behaviour.ForceFire
					: flag == 1 ? behaviour.Retaliate : behaviour.PassiveAcquire;
				answer = ini->ReadBool(section, key, answer == 1) ? 1 : 0;
				flagged = true;
				break;
			}
		}
		if (flagged) {
			continue;
		}
		double number = 1.0;
		if (Number(Trimmed(value), &number)) {
			keys.Versus[rest] = number;
		}
	}
	++Generation;
}

int Armor_Index(char const * name)
{
	if (!In_Series() || name == nullptr) {
		return -1;
	}
	return Custom_Index(Trimmed(name));
}

char const * Armor_Name(int armor)
{
	if (!In_Series() || armor < 11) {
		return nullptr;
	}
	std::size_t const index = static_cast<std::size_t>(armor - 11);
	return index < Armors.size() ? Armors[index].Shown.c_str() : nullptr;
}

int Armor_Count()
{
	return In_Series() ? 11 + static_cast<int>(Armors.size()) : 11;
}

double Verse(WarheadTypeClass const * warhead, int armor)
{
	if (armor < 11) {
		return warhead->Verses[armor];
	}
	if (!In_Series()) {
		return 1.0;
	}
	std::vector<double> const & made = Made_Verses(warhead);
	std::size_t const index = static_cast<std::size_t>(armor - 11);
	return index < made.size() ? made[index] : 1.0;
}

bool Force_Fire(WarheadTypeClass const * warhead, int armor)
{
	Behaviour const * const keys = Behaviour_Of(warhead, armor);
	if (keys != nullptr && keys->ForceFire != -1) {
		return keys->ForceFire == 1;
	}
	return Verse(warhead, armor) != 0.0;
}

bool Retaliates(WarheadTypeClass const * warhead, int armor)
{
	Behaviour const * const keys = Behaviour_Of(warhead, armor);
	if (keys != nullptr && keys->Retaliate != -1) {
		return keys->Retaliate == 1;
	}
	return Verse(warhead, armor) > 0.01;
}

bool Acquires(WarheadTypeClass const * warhead, int armor)
{
	Behaviour const * const keys = Behaviour_Of(warhead, armor);
	if (keys != nullptr && keys->PassiveAcquire != -1) {
		return keys->PassiveAcquire == 1;
	}
	return Verse(warhead, armor) > 0.02;
}

void Reset_Armors()
{
	Armors.clear();
	Warheads.clear();
	++Generation;
}

} // namespace Gamma1
} // namespace Library
