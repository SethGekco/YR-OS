// Library Gamma 7 (Ares 0.B): spy effects (new/buildings/spybehavior):
// [BuildingType] SpyEffect.SuperWeapon=, SpyEffect.SuperWeaponPermanent=,
// SpyEffect.StolenTechIndex= as a list, and SpyEffect.RevealProduction's
// money and observers; gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "platform/wprintf.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stricmp.h"
#include "text/stringtable.h"

#include <cstdarg>
#include <cstdlib>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

struct SpySuper
{
	std::string Name;       // SpyEffect.SuperWeapon=
	bool Permanent = false; // SpyEffect.SuperWeaponPermanent=
};

std::unordered_map<TechnoTypeClass const *, SpySuper> SpySupers;
std::unordered_map<TechnoTypeClass const *, std::vector<int>> StolenTechs; // SpyEffect.StolenTechIndex=

char const SourceFile[] = "gamma7spy.cpp";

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

void Format(WideChar (&out)[64], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 64, format, args);
	va_end(args);
}

} // namespace

void Read_Spy_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	char value[0x200];
	if (ini->Exists(section, "SpyEffect.SuperWeapon")) {
		ini->ReadString(section, "SpyEffect.SuperWeapon", "", value, sizeof(value));
		std::vector<std::string> const names = Entries(value);
		if (names.empty() || Game_stricmp(names[0].c_str(), "none") == 0) {
			SpySupers[type].Name.clear();
		} else {
			SpySupers[type].Name = names[0];
		}
	}
	if (ini->Exists(section, "SpyEffect.SuperWeaponPermanent")) {
		SpySupers[type].Permanent = ini->ReadBool(section, "SpyEffect.SuperWeaponPermanent", false);
	}
	if (ini->Exists(section, "SpyEffect.StolenTechIndex")) {
		ini->ReadString(section, "SpyEffect.StolenTechIndex", "", value, sizeof(value));
		std::vector<int> indexes;
		for (std::string const & entry : Entries(value)) {
			indexes.push_back(std::atoi(entry.c_str()));
		}
		StolenTechs[type] = indexes;
	}
}

bool Stolen_Techs(BuildingTypeClass const * type, std::vector<int> & indexes)
{
	if (!In_Series()) {
		return false;
	}
	auto const found = StolenTechs.find(type);
	if (found == StolenTechs.end()) {
		return false;
	}
	indexes = found->second;
	return true;
}

int Spy_Super_Index(BuildingTypeClass const * type)
{
	if (!In_Series()) {
		return -1;
	}
	auto const found = SpySupers.find(type);
	if (found == SpySupers.end() || found->second.Name.empty()) {
		return -1;
	}
	return SuperWeaponTypeClass::FindIndex(found->second.Name.c_str());
}

bool Spy_Super(BuildingClass const * building, HouseClass * spyHouse)
{
	if (building == nullptr || spyHouse == nullptr) {
		return false;
	}
	int const index = Spy_Super_Index(building->Type);
	if (index < 0 || index >= spyHouse->Supers.Count) {
		return false;
	}
	// As the map actions grant them: a one-time one charged, a permanent
	// one uncharged and never held.
	SuperClass * const super = spyHouse->Supers.Items[index];
	bool const permanent = SpySupers[building->Type].Permanent;
	super->Grant(!permanent, false, false);
	if (permanent) {
		super->CanHold = false;
	}
	if (HouseClass::CurrentPlayer == spyHouse) {
		TabClass::Instance.AddCameo(AbstractType::Special, index);
		TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(AbstractType::Special, index, 0));
	}
	return true;
}

unsigned Spied_Mask(BuildingClass const * building, HouseClass const * player)
{
	unsigned const mask = building->DisplayProductionTo;
	return In_Series() && player != nullptr && player == HouseClass::Observer ? ~0u : mask;
}

WideChar const * Money_Label(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->Type->Storage <= 0 || building->Type->Power > 0
		|| building->Owner == nullptr) {
		return nullptr;
	}
	static WideChar text[64];
	Format(text, StringTable::LoadString("TXT_MONEY_FORMAT_1", nullptr, SourceFile, 0),
		static_cast<int>(building->Owner->Available_Money()));
	return text;
}

void Reset_Spy()
{
	SpySupers.clear();
	StolenTechs.clear();
}

} // namespace Gamma7
} // namespace Library
