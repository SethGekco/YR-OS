// Library Gamma 12 (Ares 3.0): what the series changed for units:
// ClonedAs= (new/cloning, 0.2's cloning changed) and Operator='s list
// leaving an unoperated techno uncloaked (new/operator); gamma12.h.

#include "library/gamma12.h"

#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

std::unordered_map<TechnoTypeClass const *, std::string> Clones; // ClonedAs=, the name as given (trimmed)

std::string Trimmed(char const * text)
{
	std::string value(text);
	std::size_t const start = value.find_first_not_of(" \t");
	if (start == std::string::npos) {
		return std::string();
	}
	std::size_t const end = value.find_last_not_of(" \t");
	return value.substr(start, end - start + 1);
}

bool Is_None(std::string const & value)
{
	std::string upper = value;
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper.empty() || upper == "NONE" || upper == "<NONE>";
}

} // namespace

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Harvest_Keys(type, ini);
	Read_Base_Keys(type, ini);
	Read_Radial_Keys(type, ini);
	Read_Fix_Keys(type, ini);
	Read_Event_Keys(type, ini);
	Read_Action_Keys(type, ini);
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ClonedAs")) {
		return;
	}
	char value[0x40];
	ini->ReadString(type->ID, "ClonedAs", "", value, sizeof(value));
	std::string const name = Trimmed(value);
	if (Is_None(name)) {
		Clones.erase(type);
	} else {
		Clones[type] = name;
	}
}

TechnoTypeClass * Clone_Type(TechnoTypeClass * type)
{
	if (!In_Series() || type == nullptr || Clones.empty()) {
		return type;
	}
	auto const found = Clones.find(type);
	if (found == Clones.end()) {
		return type;
	}
	char const * const name = found->second.c_str();
	if (type->WhatAmI() == AbstractType::InfantryType) {
		int const index = InfantryTypeClass::FindIndex(name);
		return index != -1 ? InfantryTypeClass::Array.Items[index] : type;
	}
	if (type->WhatAmI() == AbstractType::UnitType) {
		int const index = UnitTypeClass::FindIndex(name);
		return index != -1 ? UnitTypeClass::Array.Items[index] : type;
	}
	return type;
}

int Shift_Queue(TechnoTypeClass const * type, bool shift)
{
	if (!In_Series() || !shift || type == nullptr || type->WhatAmI() == AbstractType::BuildingType) {
		return 1;
	}
	return 5;
}

bool Unoperated(TechnoClass const * techno)
{
	return In_Series() && Gamma1::Needs_Operator(techno) && !Gamma1::Operated(techno);
}

void Reset_Technos()
{
	Clones.clear();
}

} // namespace Gamma12
} // namespace Library
