#include "house/houseclass.h"

#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "types/tiberiumclass.h"

#include <cstring>

HouseClass * HouseClass::CurrentPlayer = nullptr;
HouseClass ** HouseClass::ArrayItems = nullptr;
int HouseClass::ArrayCount = 0;

// gamemd 0x50B6F0 HouseClass::IsControlledByCurrentPlayer() const
bool HouseClass::IsControlledByCurrentPlayer() const
{
	if (SessionClass::Instance.GameMode != 0) { // not a campaign game
		return this == CurrentPlayer;
	}
	return IsHumanPlayer || IsInPlayerControl;
}

// gamemd 0x50B730 HouseClass::IsControlledByHuman() const
bool HouseClass::IsControlledByHuman() const
{
	if (SessionClass::Instance.GameMode == 0) { // a campaign game
		return IsHumanPlayer || IsInPlayerControl;
	}
	return IsHumanPlayer;
}

// gamemd 0x4F9A50 HouseClass::IsAlliedWith(HouseClass const *) const
bool HouseClass::IsAlliedWith(HouseClass const * house) const
{
	if (house == nullptr) {
		return false;
	}
	if (house == this) {
		return true;
	}
	int const index = house->ArrayIndex;
	if (index == ArrayIndex) {
		return true;
	}
	if (index == -1) {
		return false;
	}
	// The shift count is masked to five bits (x86 shl), so an index of 32
	// or more tests the bit of index mod 32.
	return (Allies & (1u << (index & 0x1F))) != 0;
}

// gamemd 0x4F9A90 HouseClass::IsAlliedWith(ObjectClass const *) const
bool HouseClass::IsAlliedWith(ObjectClass const * object) const
{
	if (object == nullptr) {
		return false;
	}
	HouseClass const * owner = object->GetOwningHouse();
	if (owner == nullptr) {
		return false;
	}
	if (owner == this) {
		return true;
	}
	int const index = owner->ArrayIndex;
	if (index == ArrayIndex) {
		return true;
	}
	if (index == -1) {
		return false;
	}
	return (Allies & (1u << (index & 0x1F))) != 0;
}

// gamemd 0x502D30 HouseClass::FindByCountryIndex(int)
HouseClass * HouseClass::FindByCountryIndex(int countryIndex)
{
	for (int i = 0; i < ArrayCount; ++i) {
		HouseClass * house = ArrayItems[i];
		if (house->Type->ArrayIndex == countryIndex) {
			return house;
		}
	}
	return nullptr;
}

// gamemd 0x510F60 HouseClass::Index_IsMP(int)
bool HouseClass::Index_IsMP(int index)
{
	return index >= 0x117B && index <= 0x1182;
}

// gamemd 0x4F9A10 HouseClass::IsAlliedWith(int) const
bool HouseClass::IsAlliedWith(int houseIndex) const
{
	if (houseIndex == ArrayIndex) {
		return true;
	}
	if (houseIndex == -1) {
		return false;
	}
	// The shift count is masked to five bits (x86 shl).
	return (Allies & (1u << (houseIndex & 0x1F))) != 0;
}

// gamemd 0x4F9950 HouseClass::GiveMoney(int)
void HouseClass::GiveMoney(int amount)
{
	Balance += amount;
}

// gamemd 0x4F9610 HouseClass::GiveTiberium(float, int)
float HouseClass::GiveTiberium(float amount, int tiberiumIndex)
{
	// amount * 5 (the float at 0x7EAA00), plus the score, truncated.
	PointTotal = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(amount, 5.0), static_cast<double>(PointTotal)));
	// Value * IncomeMult * amount, plus the balance, truncated.
	TiberiumClass const * tiberium = TiberiumClass::ArrayItems[tiberiumIndex];
	double credits = FPU::Chop_Multiply(static_cast<double>(tiberium->Value), static_cast<double>(Type->IncomeMult));
	credits = FPU::Chop_Multiply(credits, static_cast<double>(amount));
	Balance = FPU::Ftol(FPU::Chop_Add(credits, static_cast<double>(Balance)));
	return amount;
}

// gamemd 0x4FCE30 HouseClass::GetPowerPercentage() const
double HouseClass::GetPowerPercentage() const
{
	int const output = PowerOutput;
	int const drain = PowerDrain;
	if (output < drain && drain != 0) {
		if (output != 0) {
			return FPU::Chop_Divide(static_cast<double>(output), static_cast<double>(drain));
		}
		return 0.0;
	}
	return 1.0;
}

// gamemd 0x4F9AF0 HouseClass::CanOverpower(TechnoClass*) const
bool HouseClass::CanOverpower(ObjectClass const * techno) const
{
	// AbstractFlags bit 1: the thing is an ObjectClass.
	if (techno == nullptr || (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) == 0) {
		return false;
	}
	HouseClass const * owner = techno->GetOwningHouse();
	if (owner == nullptr) {
		return false;
	}
	if (owner == this) {
		return true;
	}
	int const index = owner->ArrayIndex;
	if (index == ArrayIndex) {
		return true;
	}
	if (index == -1) {
		return false;
	}
	return (Allies & (1u << (index & 0x1F))) != 0;
}

// gamemd 0x4F6EC0 HouseClass::AssignHandicap(int)
int HouseClass::AssignHandicap(int difficulty)
{
	int const previous = AIDifficulty;
	AIDifficulty = difficulty;
	RulesClass const & rules = *RulesClass::Instance;
	DifficultyStruct const & bias = rules.Difficulties[difficulty];
	if (SessionClass::Instance.GameMode == 0) { // a campaign game: the country's multipliers do not apply
		FirepowerMultiplier = bias.FirepowerBias;
		GroundspeedMultiplier = FPU::Chop_Multiply(bias.GroundspeedBias, rules.GameSpeedBias);
		AirspeedMultiplier = FPU::Chop_Multiply(bias.AirspeedBias, rules.GameSpeedBias);
		ArmorMultiplier = bias.ArmorBias;
		ROFMultiplier = bias.ROFBias;
		CostMultiplier = bias.CostBias;
		RepairDelay = bias.RepairDelay;
		BuildDelay = bias.BuildDelay;
		BuildTimeMultiplier = FPU::Chop_Multiply(bias.BuildTimeBias, rules.GameSpeedBias);
	} else {
		HouseTypeClass const & country = *Type;
		FirepowerMultiplier = FPU::Chop_Multiply(bias.FirepowerBias, country.FirepowerMult);
		GroundspeedMultiplier = FPU::Chop_Multiply(FPU::Chop_Multiply(bias.GroundspeedBias, rules.GameSpeedBias), country.GroundspeedMult);
		AirspeedMultiplier = FPU::Chop_Multiply(FPU::Chop_Multiply(bias.AirspeedBias, rules.GameSpeedBias), country.AirspeedMult);
		ArmorMultiplier = FPU::Chop_Multiply(bias.ArmorBias, country.ArmorMult);
		ROFMultiplier = FPU::Chop_Multiply(bias.ROFBias, country.ROFMult);
		CostMultiplier = FPU::Chop_Multiply(bias.CostBias, country.CostMult);
		RepairDelay = bias.RepairDelay;
		BuildDelay = bias.BuildDelay;
		BuildTimeMultiplier = FPU::Chop_Multiply(FPU::Chop_Multiply(bias.BuildTimeBias, rules.GameSpeedBias), country.BuildtimeMult);
	}
	// The timer's middle word is written from an uninitialized stack slot
	// in the original; it is left alone here.
	TeamDelayTimer.StartTime = Unsorted::CurrentFrame;
	TeamDelayTimer.TimeLeft = rules.AIHateDelays.Items[difficulty] + ArrayIndex * 175;
	return previous;
}

// gamemd 0x500510 HouseClass::GetPrimaryFactory(AbstractType, bool, BuildCat)
FactoryClass * HouseClass::GetPrimaryFactory(AbstractType type, bool naval, int buildCat) const
{
	switch (static_cast<int>(type)) {
	case 1:    // Unit
	case 0x28: // UnitType
		return naval ? Primary_ForShips : Primary_ForVehicles;
	case 2:    // Aircraft
	case 3:    // AircraftType
		return Primary_ForAircraft;
	case 6:    // Building
	case 7:    // BuildingType
		return buildCat == 5 ? Primary_ForDefenses : Primary_ForBuildings; // BuildCat::Combat
	case 0xF:  // Infantry
	case 0x10: // InfantryType
		return Primary_ForInfantry;
	default:
		return nullptr;
	}
}

// gamemd 0x500850 HouseClass::SetPrimaryFactory(FactoryClass*, AbstractType, bool, BuildCat)
void HouseClass::SetPrimaryFactory(FactoryClass * factory, AbstractType type, bool naval, int buildCat)
{
	switch (static_cast<int>(type)) {
	case 1:
	case 0x28:
		if (naval) {
			Primary_ForShips = factory;
		} else {
			Primary_ForVehicles = factory;
		}
		break;
	case 2:
	case 3:
		Primary_ForAircraft = factory;
		break;
	case 6:
	case 7:
		if (buildCat == 5) {
			Primary_ForDefenses = factory;
		} else {
			Primary_ForBuildings = factory;
		}
		break;
	case 0xF:
	case 0x10:
		Primary_ForInfantry = factory;
		break;
	default:
		break;
	}
}

// gamemd 0x50C170 HouseClass::FindIndexByName(const char*)
int HouseClass::FindIndexByName(char const * name)
{
	for (int index = 0; index < ArrayCount; ++index) {
		// The original copies PlainName into a 20-byte stack buffer first
		// (one byte short of the field) and compares that.
		if (std::strcmp(ArrayItems[index]->PlainName, name) == 0) {
			return index;
		}
	}
	return -1;
}

// gamemd 0x504790 HouseClass::UpdateAngerNodes(int, HouseClass*)
void HouseClass::UpdateAngerNodes(int scoreAdd, HouseClass * house)
{
	for (int index = 0; index < AngerNodes.Count; ++index) {
		if (AngerNodes.Items[index].House == house) {
			AngerNodes.Items[index].AngerLevel += scoreAdd;
		}
	}
	int best = 0;
	HouseClass * enemy = nullptr;
	for (int index = 0; index < AngerNodes.Count; ++index) {
		AngerStruct const & node = AngerNodes.Items[index];
		HouseClass * candidate = node.House;
		// The original reads Defeated before testing the pointer for null
		// (a null node would fault); a null node counts as not defeated.
		if (best < node.AngerLevel && (candidate == nullptr || !candidate->Defeated)
			&& (candidate == nullptr || !IsAlliedWith(candidate))) {
			best = node.AngerLevel;
			enemy = candidate;
		}
	}
	EnemyHouseIndex = enemy != nullptr ? enemy->ArrayIndex : -1;
}

// gamemd 0x50BC90 HouseClass::CreatePowerOutage(int)
void HouseClass::CreatePowerOutage(int duration)
{
	RecheckPower = true;
	// The timer's middle word comes from an uninitialized stack slot in the
	// original; left alone here.
	PowerBlackoutTimer.StartTime = Unsorted::CurrentFrame;
	PowerBlackoutTimer.TimeLeft = duration;
}

// gamemd 0x50BCD0 HouseClass::CreateRadarOutage(int)
void HouseClass::CreateRadarOutage(int duration)
{
	RecheckRadar = true;
	RadarBlackoutTimer.StartTime = Unsorted::CurrentFrame;
	RadarBlackoutTimer.TimeLeft = duration;
}

// gamemd 0x509130 HouseClass::AcquiredThreatNode()
void HouseClass::AcquiredThreatNode()
{
	HasThreatNode = true;
}

// gamemd 0x50D9E0 HouseClass::GetInfSelfHealStep()
int HouseClass::GetInfSelfHealStep() const
{
	return RulesClass::Instance->SelfHealInfantryAmount * InfantrySelfHeal;
}

// gamemd 0x50D9F0 HouseClass::GetUnitSelfHealStep()
int HouseClass::GetUnitSelfHealStep() const
{
	return RulesClass::Instance->SelfHealUnitAmount * UnitsSelfHeal;
}

// gamemd 0x50E1B0 HouseClass::GainedPoweredCenter(TechnoTypeClass*)
bool HouseClass::GainedPoweredCenter(TechnoTypeClass *) const
{
	return PoweredUnitCenters > 0;
}

// gamemd 0x4F9750 HouseClass::GetWeedStoragePercentage()
double HouseClass::GetWeedStoragePercentage() const
{
	// The total is summed twice in the original (once for the test, once
	// for the quotient); the x87 compare against 0.0f.
	if (OwnedWeed.GetTotalAmount() == 0.0f) {
		return 0.0;
	}
	return FPU::Chop_Divide(static_cast<double>(OwnedWeed.GetTotalAmount()), static_cast<double>(RulesClass::Instance->WeedCapacity));
}

// gamemd 0x53A130 HouseClass::IonSensitivesShouldBeOffline()
bool HouseClass::IonSensitivesShouldBeOffline() const
{
	return false;
}

// gamemd 0x510FB0 HouseClass::GetPlayerAtFromString(const char*)
int HouseClass::GetPlayerAtFromString(char const * name)
{
	static char const * const Names[8] = {
		"<Player @ A>", "<Player @ B>", "<Player @ C>", "<Player @ D>",
		"<Player @ E>", "<Player @ F>", "<Player @ G>", "<Player @ H>",
	};
	// Eight strcmp's in turn (the strings at 0x825070 down to 0x825000).
	for (int slot = 0; slot < 8; ++slot) {
		if (std::strcmp(name, Names[slot]) == 0) {
			return 0x117B + slot;
		}
	}
	return -1;
}

#include "buildingtype/buildingtypeclass.h"

// gamemd 0x50BD30 HouseClass::GetArmorMultiplier(TechnoTypeClass*)
double HouseClass::GetArmorMultiplier(TechnoTypeClass const * type) const
{
	// The kind comes from the type's WhatAmI slot; the country's float is
	// loaded onto the x87 stack (widened exactly).
	switch (type->WhatAmI()) {
	case AbstractType::AircraftType:
		return static_cast<double>(Type->ArmorAircraftMult);
	case AbstractType::InfantryType:
		return static_cast<double>(Type->ArmorInfantryMult);
	case AbstractType::UnitType:
		return static_cast<double>(Type->ArmorUnitsMult);
	case AbstractType::BuildingType:
		if (static_cast<BuildingTypeClass const *>(type)->BuildCat == 5) { // Combat
			return static_cast<double>(Type->ArmorDefensesMult);
		}
		return static_cast<double>(Type->ArmorBuildingsMult);
	default:
		return 1.0;
	}
}
