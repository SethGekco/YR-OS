// Library Gamma 7 (Ares 0.B): [General] Prerequisite<X>Alternate= for
// every generic prerequisite group (new/prerequisites); gamma7.h.

#include "library/gamma7.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "unittype/unittypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>
#include <utility>

namespace Library {
namespace Gamma7 {

namespace {

// A group's alternates: the names, and once asked, the types they name
// (0 infantry, 1 vehicle, 2 aircraft; building types are not taken).
struct Alternate
{
	std::vector<std::string> Names;
	bool Resolved = false;
	std::vector<std::pair<int, int>> Types;
};

std::unordered_map<std::string, Alternate> Alternates; // by the group's name, upper case

std::string Upper(char const * text)
{
	std::string upper = text != nullptr ? text : "";
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

std::vector<std::string> Entries(char const * value)
{
	std::vector<std::string> entries;
	std::string entry;
	for (char const * at = value;; ++at) {
		if (*at == ',' || *at == '\0') {
			std::size_t const start = entry.find_first_not_of(" \t");
			if (start != std::string::npos) {
				entries.push_back(entry.substr(start, entry.find_last_not_of(" \t") - start + 1));
			}
			entry.clear();
			if (*at == '\0') {
				break;
			}
		} else {
			entry += *at;
		}
	}
	return entries;
}

void Resolve(Alternate & alternate)
{
	if (alternate.Resolved) {
		return;
	}
	alternate.Types.clear();
	for (std::string const & name : alternate.Names) {
		int index = InfantryTypeClass::FindIndex(name.c_str());
		if (index != -1) {
			alternate.Types.emplace_back(0, index);
			continue;
		}
		index = UnitTypeClass::FindIndex(name.c_str());
		if (index != -1) {
			alternate.Types.emplace_back(1, index);
			continue;
		}
		index = AircraftTypeClass::FindIndex(name.c_str());
		if (index != -1) {
			alternate.Types.emplace_back(2, index);
		}
	}
	alternate.Resolved = true;
}

} // namespace

void Read_Alternates(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Alternates.clear(); // read afresh with the rules; a map's go on top
	}
	char const * const section = "General";
	int const count = ini->GetKeyCount(section);
	std::string const head = "PREREQUISITE";
	std::string const tail = "ALTERNATE";
	char value[0x800];
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName(section, i);
		std::string const name = Upper(key);
		if (name.size() <= head.size() + tail.size() || name.compare(0, head.size(), head) != 0
			|| name.compare(name.size() - tail.size(), tail.size(), tail) != 0) {
			continue;
		}
		ini->ReadString(section, key, "", value, sizeof(value));
		Alternate & alternate = Alternates[name.substr(head.size(), name.size() - head.size() - tail.size())];
		alternate.Names = Entries(value);
		alternate.Resolved = false;
	}
}

bool Has_Alternates()
{
	return In_Series() && !Alternates.empty();
}

bool Alternate_Met(HouseClass const * house, char const * group)
{
	if (!Has_Alternates() || house == nullptr) {
		return false;
	}
	auto const found = Alternates.find(Upper(group));
	if (found == Alternates.end()) {
		return false;
	}
	Resolve(found->second);
	// The counters' reads are not const.
	HouseClass * const counted = const_cast<HouseClass *>(house);
	for (std::pair<int, int> const & type : found->second.Types) {
		CounterClass & counter = type.first == 0 ? counted->ActiveInfantryTypes
			: type.first == 1 ? counted->ActiveUnitTypes : counted->ActiveAircraftTypes;
		if (counter.GetItemCount(type.second) > 0) {
			return true;
		}
	}
	return false;
}

void Reset_Alternates()
{
	Alternates.clear();
}

} // namespace Gamma7
} // namespace Library
