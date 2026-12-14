// Library Gamma 7 (Ares 0.A): Trivial Structure Damage
// (new/buildings/trivialstructuredamage): [General] Degrade.Enabled,
// Degrade.Percentage, Degrade.AmountNormal, Degrade.AmountConsumer;
// [BuildingType] Degrade.Percentage, Degrade.Amount; [Country] and the
// map's [House] Degrades; gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

struct BuildingDegrade
{
	bool HasPercentage = false;
	double Percentage = 0.0;
	bool HasAmount = false;
	int Amount = 0;
};

bool Enabled = false;          // [General] Degrade.Enabled
bool Has_Percentage = false;   // [General] Degrade.Percentage given (else ConditionYellow)
double Percentage = 0.0;
int Amount_Normal = 0;         // [General] Degrade.AmountNormal
int Amount_Consumer = 1;       // [General] Degrade.AmountConsumer
std::unordered_map<std::string, BuildingDegrade> Buildings; // building type IDs, upper case
std::unordered_map<int, bool> Countries;                    // country index: [Country] Degrades
std::unordered_map<int, bool> Map_Houses;                   // country index: the map's [House] Degrades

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

bool Present(INIClass * ini, char const * section, char const * key)
{
	char value[0x20];
	return ini->ReadString(section, key, "", value, sizeof value) > 0;
}

double Global_Percentage()
{
	return Has_Percentage ? Percentage : RulesClass::Instance->ConditionYellow;
}

} // namespace

void Read_Degrade_General(CCINIClass * ini)
{
	if (ini == nullptr) {
		return;
	}
	Enabled = ini->ReadBool("General", "Degrade.Enabled", Enabled);
	if (Present(ini, "General", "Degrade.Percentage")) {
		Has_Percentage = true;
		Percentage = ini->ReadDouble("General", "Degrade.Percentage", 0.0);
	}
	Amount_Normal = ini->ReadInteger("General", "Degrade.AmountNormal", Amount_Normal);
	Amount_Consumer = ini->ReadInteger("General", "Degrade.AmountConsumer", Amount_Consumer);
}

void Read_Degrade_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	bool const percentage = Present(ini, type->ID, "Degrade.Percentage");
	bool const amount = Present(ini, type->ID, "Degrade.Amount");
	if (!percentage && !amount) {
		return;
	}
	BuildingDegrade & keys = Buildings[Upper(type->ID)];
	if (percentage) {
		keys.HasPercentage = true;
		keys.Percentage = ini->ReadDouble(type->ID, "Degrade.Percentage", 0.0);
	}
	if (amount) {
		keys.HasAmount = true;
		keys.Amount = ini->ReadInteger(type->ID, "Degrade.Amount", 0);
	}
}

void Read_Degrade_Country(HouseTypeClass const * country, INIClass * ini)
{
	if (country == nullptr || ini == nullptr || !Present(ini, country->ID, "Degrades")) {
		return;
	}
	Countries[country->ArrayIndex] = ini->ReadBool(country->ID, "Degrades", true);
}

void Read_Map_Degrades(INIClass * map)
{
	Map_Houses.clear();
	if (map == nullptr) {
		return;
	}
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country != nullptr && Present(map, country->ID, "Degrades")) {
			Map_Houses[i] = map->ReadBool(country->ID, "Degrades", true);
		}
	}
}

bool Degrades(HouseClass const * house)
{
	if (!In_Series() || house == nullptr || house->Type == nullptr) {
		return false;
	}
	int const country = house->Type->ArrayIndex;
	if (SessionClass::Instance.GameMode == 0) { // a mission: the map's house first
		auto const mapped = Map_Houses.find(country);
		if (mapped != Map_Houses.end()) {
			return mapped->second;
		}
	}
	auto const found = Countries.find(country);
	return found != Countries.end() ? found->second : !house->Type->MultiplayPassive;
}

int Degrade_Amount(BuildingTypeClass const * type)
{
	auto const found = Buildings.find(Upper(type->ID));
	if (found != Buildings.end() && found->second.HasAmount) {
		return found->second.Amount;
	}
	return type->Power - type->Drain < 0 ? Amount_Consumer : Amount_Normal;
}

double Degrade_Percentage(BuildingTypeClass const * type)
{
	auto const found = Buildings.find(Upper(type->ID));
	if (found != Buildings.end() && found->second.HasPercentage) {
		return found->second.Percentage;
	}
	return Global_Percentage();
}

void Degrade_Update(HouseClass * house)
{
	if (!In_Series() || !Enabled || house == nullptr) {
		return;
	}
	CDTimerClass & timer = house->DamageDelayTimer; // gamemd starts it and never reads it
	if (timer.GetTimeLeft() > 0) {
		return;
	}
	timer.StartTime = Unsorted::CurrentFrame;
	timer.TimeLeft = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->DamageDelay, 900.0));
	if (!Degrades(house) || !(house->GetPowerPercentage() < 1.0)) {
		return;
	}
	for (int i = BuildingClass::Array.Count - 1; i >= 0; --i) {
		BuildingClass * const building = BuildingClass::Array.Items[i];
		if (building == nullptr || building->Owner != house || !building->IsAlive || building->InLimbo
			|| building->Health <= 0 || building->Type == nullptr) {
			continue;
		}
		int damage = Degrade_Amount(building->Type);
		if (damage <= 0 || !(building->GetHealthPercentage() > Degrade_Percentage(building->Type))) {
			continue;
		}
		building->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, false, false, nullptr);
	}
}

void Reset_Degrade()
{
	Enabled = false;
	Has_Percentage = false;
	Percentage = 0.0;
	Amount_Normal = 0;
	Amount_Consumer = 1;
	Buildings.clear();
	Countries.clear();
	Map_Houses.clear();
}

} // namespace Gamma7
} // namespace Library
