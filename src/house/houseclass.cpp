#include "house/houseclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha8.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "saveload/classids.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <new>

HouseClass * HouseClass::CurrentPlayer = nullptr;
// gamemd 0x4E6CE0 HouseClass::Array initializer (?)
// gamemd 0x4E6D20 HouseClass::Array exit routine (?)
DynamicVectorClass<HouseClass *> HouseClass::Array;
HouseClass ** & HouseClass::ArrayItems = HouseClass::Array.Items;
int & HouseClass::ArrayCount = HouseClass::Array.Count;

// gamemd 0x4F50F0 HouseClass::BuildChoices initializer (?)
// gamemd 0x4F5130 HouseClass::BuildChoices exit routine (?)
DynamicVectorClass<HouseClass::BuildChoiceClass *> HouseClass::BuildChoices;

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
	TiberiumClass const * tiberium = TiberiumClass::Array.Items[tiberiumIndex];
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
	// Modelling: the executable writes the timer's clock word (+0x04) from
	// an uninitialized stack slot (garbage C++ cannot reproduce); nothing
	// reads it (the clock object carries no data), so it is left alone.
	TeamDelayTimer.StartTime = Unsorted::CurrentFrame;
	TeamDelayTimer.TimeLeft = rules.TeamDelays.Items[difficulty] + ArrayIndex * 175;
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
		// The executable copies PlainName into a 20-byte stack buffer first
		// (one byte short of the field) and compares that: a name of 20
		// characters puts its terminator on the low byte of the return
		// address (an overrun C++ cannot reproduce; the comparison is the
		// same). Modelling: the name is compared in place.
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
		if (!(best < node.AngerLevel)) {
			continue;
		}
		bool defeated = false;
		if constexpr (Fixes::Enabled) {
			// FIX HouseAngerNullNode: the executable reads Defeated (+0x1F5)
			// of a node's house before it tests the pointer for null (a read
			// through null: a fault); this counts a null node as not
			// defeated.
			defeated = candidate != nullptr && candidate->Defeated;
		} else {
			defeated = candidate->Defeated; // +0x1F5, before the null test
		}
		// LIBRARY Gamma12 "MultiplayPassive=yes Houses Anger Players" (Ares
		// 3.0): never the favourite enemy.
		if (!defeated && (candidate == nullptr || !IsAlliedWith(candidate))
			&& (Library::Points ? !Library::Gamma12::Passive_House(candidate) : true)) {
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
	// Modelling: the timer's clock word comes from an uninitialized stack
	// slot in the executable (garbage C++ cannot reproduce, read by
	// nothing); it is left alone.
	PowerBlackoutTimer.StartTime = Unsorted::CurrentFrame;
	PowerBlackoutTimer.TimeLeft = duration;
}

// gamemd 0x50BCD0 HouseClass::CreateRadarOutage(int)
void HouseClass::CreateRadarOutage(int duration)
{
	RecheckRadar = true;
	// Modelling: the clock word is an uninitialized stack slot, as in
	// CreatePowerOutage; left alone.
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

// The four entries below it are the same function reached through the
// interface vtables at +0x04, +0x24, +0x28 and +0x2C (`this` moved back,
// then a jump: the compiler's thunks here).
// gamemd 0x4F6830 HouseClass::QueryInterface(REFIID, void **)
// gamemd 0x510A20 HouseClass::QueryInterface(REFIID, void **)
// gamemd 0x510A50 HouseClass::QueryInterface(REFIID, void **)
// gamemd 0x510A80 HouseClass::QueryInterface(REFIID, void **)
// gamemd 0x510AD0 HouseClass::QueryInterface(REFIID, void **)
long OPENYR_SYSTEM_CALL HouseClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	// The ids at 0x7F7C90, 0x7EA768, 0x7E9B00, 0x7F7CD0, 0x7F7C70 and
	// 0x7F7C80.
	static ClassID const IUnknownId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IHouseId{0x941582E0u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	static ClassID const IConnectionPointContainerId{0xB196B284u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};
	static ClassID const IPersistId{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IPersistStreamId{0x00000109u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	// All six are compared, in this order, each as four dwords: the
	// object, then the interfaces at +0x24, +0x28 and +0x2C (null for a
	// null `this`, which no caller has: the conversions' test), then the
	// object twice more.
	if (Platform_SameId(interfaceId, IUnknownId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IHouseId)) {
		*out = static_cast<IHouse *>(this);
	}
	if (Platform_SameId(interfaceId, ClassIds::IPublicHouse)) {
		*out = static_cast<IPublicHouse *>(this);
	}
	if (Platform_SameId(interfaceId, IConnectionPointContainerId)) {
		*out = static_cast<COM::IConnectionPointContainer *>(this);
	}
	if (Platform_SameId(interfaceId, IPersistId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IPersistStreamId)) {
		*out = this;
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // slot 1, through the vtable
	return 0; // S_OK
}

// The same for AddRef and Release.
// gamemd 0x50E340 HouseClass::AddRef()
// gamemd 0x510A30 HouseClass::AddRef()
// gamemd 0x510A60 HouseClass::AddRef()
// gamemd 0x510A90 HouseClass::AddRef()
// gamemd 0x510AE0 HouseClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL HouseClass::AddRef()
{
	return 1;
}

// gamemd 0x50E350 HouseClass::Release()
// gamemd 0x510A40 HouseClass::Release()
// gamemd 0x510A70 HouseClass::Release()
// gamemd 0x510AA0 HouseClass::Release()
// gamemd 0x510AF0 HouseClass::Release()
unsigned long OPENYR_SYSTEM_CALL HouseClass::Release()
{
	return 1;
}

// gamemd 0x504730 HouseClass::Size() const
int HouseClass::Size() const
{
	return 0x160B8;
}

// gamemd 0x50BDF0 HouseClass::GetCountryCostMultiplier(TechnoTypeClass const *) const (?)
double HouseClass::GetCountryCostMultiplier(TechnoTypeClass const * type) const
{
	// The country's float is loaded onto the x87 stack (widened exactly).
	switch (type->WhatAmI()) {
	case AbstractType::AircraftType:
		return static_cast<double>(Type->CostAircraftMult);
	case AbstractType::InfantryType:
		return static_cast<double>(Type->CostInfantryMult);
	case AbstractType::UnitType:
		return static_cast<double>(Type->CostUnitsMult);
	case AbstractType::BuildingType:
		if (static_cast<BuildingTypeClass const *>(type)->BuildCat == 5) { // Combat
			return static_cast<double>(Type->CostDefensesMult);
		}
		return static_cast<double>(Type->CostBuildingsMult);
	default:
		return 1.0;
	}
}

// gamemd 0x50BEB0 HouseClass::GetFactoryPlantCostMultiplier(TechnoTypeClass const *) const (?)
double HouseClass::GetFactoryPlantCostMultiplier(TechnoTypeClass const * type) const
{
	switch (type->WhatAmI()) {
	case AbstractType::AircraftType:
		return static_cast<double>(CostAircraftMult);
	case AbstractType::InfantryType:
		return static_cast<double>(CostInfantryMult);
	case AbstractType::UnitType:
		// LIBRARY Beta4 fix 71 (NPatch Extended): none for an Organic one.
		return Library::Points && Library::Beta4::Plant_Skips(type) ? 1.0 : static_cast<double>(CostUnitsMult);
	case AbstractType::BuildingType:
		if (static_cast<BuildingTypeClass const *>(type)->BuildCat == 5) {
			return static_cast<double>(CostDefensesMult);
		}
		return static_cast<double>(CostBuildingsMult);
	default:
		return 1.0;
	}
}

// gamemd 0x50C050 HouseClass::GetCountrySpeedMultiplier(TechnoTypeClass const *) const (?)
// (from the disassembly: the pseudocode keeps the float loads but not
// the 1.0 at 0x7E2AC8 the other kinds answer)
double HouseClass::GetCountrySpeedMultiplier(TechnoTypeClass const * type) const
{
	switch (type->WhatAmI()) {
	case AbstractType::AircraftType:
		return static_cast<double>(Type->SpeedAircraftMult);
	case AbstractType::InfantryType:
		return static_cast<double>(Type->SpeedInfantryMult);
	case AbstractType::UnitType:
		return static_cast<double>(Type->SpeedUnitsMult);
	default:
		// Buildings have no speed multiplier either.
		return 1.0;
	}
}

// gamemd 0x50C0A0 HouseClass::GetCountryBuildTimeMultiplier(TechnoTypeClass const *) const (?)
double HouseClass::GetCountryBuildTimeMultiplier(TechnoTypeClass const * type) const
{
	switch (type->WhatAmI()) {
	case AbstractType::AircraftType:
		return static_cast<double>(Type->BuildtimeAircraftMult);
	case AbstractType::InfantryType:
		return static_cast<double>(Type->BuildtimeInfantryMult);
	case AbstractType::UnitType:
		return static_cast<double>(Type->BuildtimeUnitsMult);
	case AbstractType::BuildingType:
		if (static_cast<BuildingTypeClass const *>(type)->BuildCat == 5) {
			return static_cast<double>(Type->BuildtimeDefensesMult);
		}
		return static_cast<double>(Type->BuildtimeBuildingsMult);
	default:
		return 1.0;
	}
}

// gamemd 0x50D9C0 HouseClass::HasInfantrySelfHeal() const (?)
bool HouseClass::HasInfantrySelfHeal() const
{
	return InfantrySelfHeal > 0;
}

// gamemd 0x50D9D0 HouseClass::HasUnitsSelfHeal() const (?)
bool HouseClass::HasUnitsSelfHeal() const
{
	return UnitsSelfHeal > 0;
}

// gamemd 0x50DA80 HouseClass::GetEdge() const (?)
int HouseClass::GetEdge() const
{
	int const edge = Edge;
	if (edge < 0 || edge > 3) {
		return 0;
	}
	return edge;
}

// gamemd 0x50DAC0 HouseClass::GetOppositeEdge() const (?)
int HouseClass::GetOppositeEdge() const
{
	// North and south, east and west swap; anything else answers north.
	switch (Edge) {
	case 0:
		return 2;
	case 1:
		return 3;
	case 3:
		return 1;
	default:
		return 0;
	}
}

// gamemd 0x50DAA0 HouseClass::GetStartingEdge() const (?)
int HouseClass::GetStartingEdge() const
{
	int const edge = StartingEdge;
	if (edge < 0 || edge > 3) {
		return 0;
	}
	return edge;
}

// gamemd 0x50DEF0 HouseClass::GetBaseCenter(CellStruct *) const
CellStruct * HouseClass::GetBaseCenter(CellStruct * result) const
{
	// "Unset" is the zero CellStruct at 0xA8EF98 (static initializer
	// 0x4F50A0), compared word by word.
	if (BaseCenter.X == 0 && BaseCenter.Y == 0) {
		*result = BaseSpawnCell;
	} else {
		*result = BaseCenter;
	}
	return result;
}

// gamemd 0x50DF30 HouseClass::GetBaseCenterCoords(CoordStruct *) const (?)
CoordStruct * HouseClass::GetBaseCenterCoords(CoordStruct * result) const
{
	CellStruct center;
	GetBaseCenter(&center);
	if (center.X == 0 && center.Y == 0) {
		// The zero CoordStruct at 0xA8EFF8 (static initializer 0x4F50B0).
		*result = CoordStruct{0, 0, 0};
		return result;
	}
	// The cell's position through its GetCoords slot (CellClass's entry,
	// 0x486840: the centre of the cell at its floor height).
	CellClass const * cell = MapClass::Instance.GetCellAt(center);
	CoordStruct coords;
	*result = *cell->GetCoords(&coords);
	return result;
}

#include "mission/missioncontrolclass.h"

// gamemd 0x50C920 HouseClass::SendUnitsToBase() (?)
void HouseClass::SendUnitsToBase()
{
	int const count = TechnoClass::Array.Count; // 0xA8EC88, read once
	// GetBaseCenter, inlined: BaseCenter unless it is the zero cell
	// (0xA8EF98), then the spawn cell.
	CellStruct const center = (BaseCenter.X == 0 && BaseCenter.Y == 0) ? BaseSpawnCell : BaseCenter; // +0x5494, +0x5490
	// A free 4 x 4 place near it: speed type 0, any zone, movement zone 0,
	// bridges allowed, no cell preferred (0x56DC20).
	CellStruct const noPreference{0, 0};
	CellStruct found{0, 0};
	MapClass::Instance.NearByLocation(found, center, 0, -1, static_cast<MovementZone>(0), false, 4, 4, false, false,
		false, true, noPreference, false, false);
	if (found.X == 0 && found.Y == 0) {
		return;
	}
	// One cell in on each axis (two short increments).
	CellStruct const target{static_cast<short>(found.X + 1), static_cast<short>(found.Y + 1)};
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C, re-read each time
		if (techno == nullptr || techno->Owner != this) { // +0x21C
			continue;
		}
		// WhatAmI is asked twice (slot 11).
		if (techno->WhatAmI() == AbstractType::Building || techno->WhatAmI() == AbstractType::Aircraft) {
			continue;
		}
		// GetTechnoType is asked anew for each read (slot 33).
		if (techno->GetTechnoType()->DeploysInto != nullptr // +0x404
			&& techno->GetTechnoType()->DeploysInto->ConstructionYard) { // +0x16B9
			continue;
		}
		// The centre is worked out again (the same inlined GetBaseCenter);
		// with both cells zero nobody is sent.
		CellStruct const again = (BaseCenter.X == 0 && BaseCenter.Y == 0) ? BaseSpawnCell : BaseCenter;
		if (again.X == 0 && again.Y == 0) {
			continue;
		}
		techno->SetDestination(MapClass::Instance.GetCellAt(target), true); // slot 288; 0x5657A0
		techno->SetArchiveTarget(nullptr);                                  // 0x70C610
		techno->QueueMission(Mission::Move, false);                         // slot 122
	}
}

// gamemd 0x50E000 HouseClass::SetBaseSpawnCell(CellStruct) (?)
void HouseClass::SetBaseSpawnCell(CellStruct cell)
{
	BaseSpawnCell = cell;
}

// gamemd 0x50DFE0 HouseClass::SetBaseCenter(CellStruct) (?)
void HouseClass::SetBaseCenter(CellStruct cell)
{
	BaseCenter = cell;
}

// gamemd 0x50DFF0 HouseClass::ClearBaseCenter() (?)
void HouseClass::ClearBaseCenter()
{
	BaseCenter = CellStruct{0, 0}; // the zero cell at 0xA8EF98
}

// gamemd 0x50DA00 HouseClass::SetPreferredTargetCell(CellStruct) (?)
void HouseClass::SetPreferredTargetCell(CellStruct cell)
{
	PreferredTargetCell = cell;
}

// gamemd 0x50DA10 HouseClass::ClearPreferredTargetCell() (?)
void HouseClass::ClearPreferredTargetCell()
{
	PreferredTargetCell = CellStruct{0, 0};
}

// gamemd 0x50DA20 HouseClass::SetPreferredDefensiveCell(CellStruct) (?)
void HouseClass::SetPreferredDefensiveCell(CellStruct cell)
{
	PreferredDefensiveCell = cell;
	PreferredDefensiveCellStartTime = Unsorted::CurrentFrame;
}

// gamemd 0x50DA50 HouseClass::ClearPreferredDefensiveCell() (?)
void HouseClass::ClearPreferredDefensiveCell()
{
	PreferredDefensiveCellStartTime = -100;
	PreferredDefensiveCell = CellStruct{0, 0};
	PreferredDefensiveCell2 = CellStruct{0, 0};
}

// gamemd 0x4FC980 HouseClass::MarkGameOver() (?)
bool HouseClass::MarkGameOver()
{
	if (!IsWinner && !IsGameOver && !IsLoser) {
		IsGameOver = true;
		// Modelling: the timer's clock word (+0x29C) is stored from an
		// uninitialized stack slot in the executable (garbage C++ cannot
		// reproduce, read by nothing); it is left alone.
		BorrowedTime.StartTime = Unsorted::CurrentFrame;
		BorrowedTime.TimeLeft = 0;
	}
	return IsGameOver;
}

// gamemd 0x5090A0 HouseClass::FindFreePlanningPath() (?)
int HouseClass::FindFreePlanningPath()
{
	for (int index = 0; index < 12; ++index) {
		WaypointPathClass * path = PlanningPaths[index]; // +0x210
		if (path == nullptr) {
			// operator new (0x40 bytes) and the default constructor; the
			// path is not stored (it stays in WaypointPathClass::Array).
			path = new (std::nothrow) WaypointPathClass();
			if constexpr (Fixes::Enabled) {
				// FIX HouseFreePathAllocNull: the executable reads the count
				// of a path whose allocation failed through null (a fault);
				// this counts it as a path without waypoints.
				if (path == nullptr) {
					return index;
				}
			}
		}
		if (path->Waypoints.Count == 0) { // +0x38
			return index;
		}
	}
	return -1;
}

// gamemd 0x504740 HouseClass::EnsurePlanningPathExists(int)
void HouseClass::EnsurePlanningPathExists(int index)
{
	if (PlanningPaths[index] == nullptr) {
		// A failed allocation leaves the slot null.
		PlanningPaths[index] = new (std::nothrow) WaypointPathClass(index);
	}
}

// gamemd 0x5023B0 HouseClass::GetPlanningWaypointAt(CellStruct*)
WaypointClass * HouseClass::GetPlanningWaypointAt(CellStruct const * cell)
{
	for (int pathIndex = 0; pathIndex < 12; ++pathIndex) {
		if (PlanningPaths[pathIndex] == nullptr) {
			PlanningPaths[pathIndex] = new (std::nothrow) WaypointPathClass(pathIndex);
		}
		WaypointPathClass * path = PlanningPaths[pathIndex];
		if constexpr (Fixes::Enabled) {
			// FIX HouseWaypointAtAllocNull: the executable reads the path's
			// count through null when its allocation failed (a fault);
			// this takes such a path as one without waypoints.
			if (path == nullptr) {
				continue;
			}
		}
		for (int index = 0; index < path->Waypoints.Count; ++index) {
			WaypointClass * waypoint = path->GetWaypoint(index);
			// Leptons to cells, divided by 256 toward zero, compared as
			// shorts.
			int const x = waypoint->X;
			int const y = waypoint->Y;
			if (static_cast<short>((x + ((x >> 31) & 0xFF)) >> 8) == cell->X
				&& static_cast<short>((y + ((y >> 31) & 0xFF)) >> 8) == cell->Y) {
				return waypoint;
			}
		}
	}
	return nullptr;
}

// gamemd 0x502460 HouseClass::GetPlanningWaypointProperties(WaypointClass*, int&, BYTE&)
bool HouseClass::GetPlanningWaypointProperties(WaypointClass const * waypoint, int & pathIndex, unsigned char & waypointIndex)
{
	for (int path = 0; path < 12; ++path) {
		if (PlanningPaths[path] == nullptr) {
			PlanningPaths[path] = new (std::nothrow) WaypointPathClass(path);
		}
		WaypointPathClass * planning = PlanningPaths[path];
		if constexpr (Fixes::Enabled) {
			// FIX HouseWaypointPropertiesAllocNull: the executable reads the
			// path's count through null when its allocation failed (a
			// fault); this takes such a path as one without waypoints.
			if (planning == nullptr) {
				continue;
			}
		}
		for (int index = 0; index < planning->Waypoints.Count; ++index) {
			if (planning->GetWaypoint(index) == waypoint) {
				pathIndex = path;
				waypointIndex = static_cast<unsigned char>(index);
				return true;
			}
		}
	}
	pathIndex = -1;
	waypointIndex = 0;
	return false;
}

// gamemd 0x502290 HouseClass::SelectedPathWaypointExistsAt(WaypointClass const *) (?)
bool HouseClass::SelectedPathWaypointExistsAt(WaypointClass const * waypoint)
{
	int const pathIndex = SelectedPathIndex;
	if (PlanningPaths[pathIndex] == nullptr) {
		PlanningPaths[pathIndex] = new (std::nothrow) WaypointPathClass(pathIndex);
	}
	WaypointPathClass * path = PlanningPaths[pathIndex];
	if constexpr (Fixes::Enabled) {
		// FIX HouseSelectedPathAllocNull: the executable asks a path whose
		// allocation failed through null (a fault); this answers false.
		if (path == nullptr) {
			return false;
		}
	}
	return path->WaypointExistsAt(waypoint);
}

// gamemd 0x5090F0 HouseClass::SelectedPathHasRoom() const (?)
bool HouseClass::SelectedPathHasRoom() const
{
	int const pathIndex = SelectedPathIndex;
	if (pathIndex < 0 || pathIndex > 11) {
		return false;
	}
	WaypointPathClass const * path = PlanningPaths[pathIndex];
	if constexpr (Fixes::Enabled) {
		// FIX HousePathRoomNoPath: the executable reads the selected path's
		// waypoints unchecked, through null when the path was never made;
		// this answers false then.
		if (path == nullptr) {
			return false;
		}
	}
	return path->Waypoints.Count < RulesClass::Instance->MaxWaypointPathLength
		&& path->CurrentWaypointIndex == -1;
}

// gamemd 0x505360 HouseClass::AllPrerequisitesAvailable(TechnoTypeClass const*, DynamicVectorClass<BuildingTypeClass*> const&, int) const
bool HouseClass::AllPrerequisitesAvailable(TechnoTypeClass const * item, DynamicVectorClass<BuildingTypeClass *> const & buildings, int count) const
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 NegativePrerequisite= and AlternatePrerequisite=
		// (1.10): the AI's check of its buildings.
		int const own = Library::Alpha8::Ai_Prerequisites(item, buildings, count);
		if (own != -1) {
			return own == 1;
		}
	}
	RulesClass const & rules = *RulesClass::Instance;
	for (int i = 0; i < item->Prerequisite.Count; ++i) {
		int const prerequisite = item->Prerequisite.Items[i];
		if (prerequisite < 0) {
			// A generic prerequisite: any building of the rules' list for
			// that kind will do.
			DynamicVectorClass<BuildingTypeClass *> const * list = nullptr;
			switch (prerequisite) {
			case -6: list = &rules.BuildRefinery; break;
			case -5: list = &rules.BuildTech; break;
			case -4: list = &rules.BuildRadar; break;
			case -3: list = &rules.BuildBarracks; break;
			case -2: list = &rules.BuildWeapons; break;
			case -1: list = &rules.BuildPower; break;
			default: break; // no list
			}
			if constexpr (Fixes::Enabled) {
				// FIX HousePrerequisiteUnknownGeneric: for a code under -6
				// the executable reads the count of a null list (a fault);
				// this takes the prerequisite as never satisfied.
				if (list == nullptr) {
					return false;
				}
			}
			bool found = false;
			for (int k = 0; k < list->Count && !found; ++k) {
				BuildingTypeClass * const candidate = list->Items[k]; // the list's GetItem slot
				for (int j = 0; j < count; ++j) {
					if (buildings.Items[j] == candidate) {
						found = true;
						break;
					}
				}
			}
			if (!found) {
				return false;
			}
		} else {
			if (count < 1) {
				return false;
			}
			BuildingTypeClass * const wanted = BuildingTypeClass::ArrayItems[prerequisite];
			bool found = false;
			for (int j = 0; j < count; ++j) {
				if (buildings.Items[j] == wanted) {
					found = true;
					break;
				}
			}
			if (!found) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x5005B0 HouseClass::FlagFactoryKind(AbstractType, bool, BuildCat) (?)
void HouseClass::FlagFactoryKind(AbstractType type, bool naval, int buildCat)
{
	switch (static_cast<int>(type)) {
	case 0xF:  // Infantry
	case 0x10: // InfantryType
		InfantryType_53D1 = 1;
		// No break in the original (0x5005CC): infantry goes on to flag
		// the vehicles (or, naval, the ships) too.
		[[fallthrough]];
	case 1:    // Unit
	case 0x28: // UnitType
		if (naval) {
			ShipType_53D3 = 1;
		} else {
			VehicleType_53D2 = 1;
		}
		break;
	case 2:    // Aircraft
	case 3:    // AircraftType
		AircraftType_53D0 = 1;
		break;
	case 6:    // Building
	case 7:    // BuildingType
		if (buildCat == 5) { // Combat
			DefenseType_53D8 = 1;
		} else {
			BuildingType_53D4 = 1;
		}
		break;
	default:
		break;
	}
}

// gamemd 0x500700 HouseClass::IsFactoryKindFlagged(AbstractType, bool, BuildCat) const (?)
bool HouseClass::IsFactoryKindFlagged(AbstractType type, bool naval, int buildCat) const
{
	switch (static_cast<int>(type)) {
	case 1:
	case 0x28:
		return (naval ? ShipType_53D3 : VehicleType_53D2) != 0;
	case 2:
	case 3:
		return AircraftType_53D0 != 0;
	case 6:
	case 7:
		return (buildCat == 5 ? DefenseType_53D8 : BuildingType_53D4) != 0;
	case 0xF:
	case 0x10:
		return InfantryType_53D1 != 0;
	default:
		return false;
	}
}

// gamemd 0x5007A0 HouseClass::SetFactoryKindFlag(AbstractType, bool, BuildCat, bool) (?)
void HouseClass::SetFactoryKindFlag(AbstractType type, bool naval, int buildCat, bool value)
{
	unsigned char const flag = value ? 1 : 0;
	switch (static_cast<int>(type)) {
	case 0xF:
	case 0x10:
		InfantryType_53D1 = flag;
		// No break in the original (0x5007BE), as in FlagFactoryKind.
		[[fallthrough]];
	case 1:
	case 0x28:
		if (naval) {
			ShipType_53D3 = flag;
		} else {
			VehicleType_53D2 = flag;
		}
		break;
	case 2:
	case 3:
		AircraftType_53D0 = flag;
		break;
	case 6:
	case 7:
		if (buildCat == 5) {
			DefenseType_53D8 = flag;
		} else {
			BuildingType_53D4 = flag;
		}
		break;
	default:
		break;
	}
}

// gamemd 0x500910 HouseClass::GetFactoryCount(AbstractType, bool) const (?)
int HouseClass::GetFactoryCount(AbstractType type, bool naval) const
{
	switch (static_cast<int>(type)) {
	case 1:
	case 0x28:
		return naval ? NumShipyards : NumWarFactories;
	case 2:
	case 3:
		return NumAirpads;
	case 6:
	case 7:
		return NumConYards;
	case 0xF:
	case 0x10:
		return NumBarracks;
	default:
		return 0;
	}
}

// gamemd 0x4FBD80 HouseClass::GetProducingType(AbstractType) const (?)
TechnoTypeClass * HouseClass::GetProducingType(AbstractType type) const
{
	// Each kind's array is indexed without a bounds check.
	switch (static_cast<int>(type)) {
	case 1:
	case 0x28:
		if (ProducingUnitTypeIndex != -1) {
			return UnitTypeClass::Array.Items[ProducingUnitTypeIndex];
		}
		break;
	case 2:
	case 3:
		if (ProducingAircraftTypeIndex != -1) {
			return AircraftTypeClass::Array.Items[ProducingAircraftTypeIndex];
		}
		break;
	case 6:
	case 7:
		if (ProducingBuildingTypeIndex != -1) {
			return BuildingTypeClass::ArrayItems[ProducingBuildingTypeIndex];
		}
		break;
	case 0xF:
	case 0x10:
		if (ProducingInfantryTypeIndex != -1) {
			return InfantryTypeClass::Array.Items[ProducingInfantryTypeIndex];
		}
		break;
	default:
		break;
	}
	return nullptr;
}

// gamemd 0x4FCE00 HouseClass::SetColorSchemeAndCredits(int, int, int) (?)
void HouseClass::SetColorSchemeAndCredits(int colorSchemeIndex, int, int credits)
{
	StartingCredits = credits;
	Balance = credits;
	Type->ColorSchemeIndex = colorSchemeIndex; // +0xC0 of the country
	ColorSchemeIndex = colorSchemeIndex;
}

// gamemd 0x4FA2E0 HouseClass::AdjustThreatPosed(int, int) (?)
void HouseClass::AdjustThreatPosed(int index, int delta)
{
	// The 3x3 block around the index (the tables at 0x8243C8 and
	// 0x8243EC): the full amount at the centre, half along the sides, a
	// quarter at the corners. The array is 130 wide (0x82).
	static int const Offsets[9] = {-131, -130, -129, -1, 0, 1, 129, 130, 131};
	static int const Shifts[9] = {2, 1, 2, 1, 0, 1, 2, 1, 2};
	bool const positive = delta >= 0;
	int const magnitude = positive ? delta : -delta;
	int * const flat = reinterpret_cast<int *>(&ThreatPosedEstimates[0][0]);
	int const total = 130 * 130;
	for (int k = 0; k < 9; ++k) {
		int const amount = magnitude >> Shifts[k];
		int const at = Offsets[k] + index;
		if constexpr (Fixes::Enabled) {
			// FIX HouseThreatPosedBound: the executable adjusts the block's
			// cells unchecked, past the array's ends (on the house's fields
			// before or after it) for an index at its edge; this passes
			// them over.
			if (at < 0 || at >= total) {
				continue;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9, Type 1): the same guard.
			if (Library::Gamma7::Threat_Cell_Skipped(at, total)) {
				continue;
			}
		}
		int & estimate = flat[at];
		if (positive) {
			estimate += amount;
		} else {
			estimate -= amount;
		}
		if (estimate < 0) {
			estimate = 0;
		}
	}
}

// gamemd 0x4F9700 HouseClass::GiveWeed(int, int) (?)
void HouseClass::GiveWeed(int count, int tiberiumIndex)
{
	// The capacity is loaded as a float (fild / fstp dword) and the weed
	// held compared with it before each unit is added.
	while (count > 0) {
		float const capacity = static_cast<float>(RulesClass::Instance->WeedCapacity);
		if (!(OwnedWeed.GetTotalAmount() < capacity)) {
			break;
		}
		OwnedWeed.AddAmount(1.0f, tiberiumIndex);
		--count;
	}
}

// gamemd 0x50D560 HouseClass::AddStartingUnit(TechnoTypeClass *, CellStruct) (?)
void HouseClass::AddStartingUnit(TechnoTypeClass * type, CellStruct cell)
{
	StartingTechnoStruct * entry = new (std::nothrow) StartingTechnoStruct;
	if constexpr (Fixes::Enabled) {
		// FIX HouseStartingUnitAllocNull: the executable writes the entry
		// through the result of operator new without a check (through null
		// when the allocation failed: a fault); this skips the entry.
		if (entry == nullptr) {
			return;
		}
	}
	entry->Cell = cell;
	entry->Unit = type;
	StartingUnits.AddItem(entry); // inlined in the original
}

// gamemd 0x50D5D0 HouseClass::ClearStartingUnits() (?)
void HouseClass::ClearStartingUnits()
{
	for (int index = StartingUnits.Count - 1; index >= 0; --index) {
		delete StartingUnits.Items[index];
	}
	StartingUnits.Clear(); // through the vtable (slot 3)
}

// gamemd 0x504860 HouseClass::PreferScout(HouseClass *) (?)
void HouseClass::PreferScout(HouseClass * house)
{
	for (int index = 0; index < ScoutNodes.Count; ++index) {
		if (ScoutNodes.Items[index].House == house) {
			ScoutNodes.Items[index].IsPreferred = true;
		}
	}
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"

// gamemd 0x4F9970 HouseClass::UpdateAllSilos(int, int)
// (from the disassembly; the pseudocode drops the x87 arithmetic)
void HouseClass::UpdateAllSilos(int prevStorage, int prevTotalStorage)
{
	// Each level is the fraction times 5 plus one half, truncated, in the
	// x87's chop mode.
	int before = 0;
	if (prevTotalStorage != 0) {
		before = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(
			FPU::Chop_Divide(static_cast<double>(prevStorage), static_cast<double>(prevTotalStorage)), 5.0), 0.5));
	}
	int after = 0;
	if (TotalStorage != 0) {
		after = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(
			FPU::Chop_Divide(static_cast<double>(OwnedTiberium.GetTotalAmount()), static_cast<double>(TotalStorage)), 5.0), 0.5));
	}
	if (before != after) {
		int const count = Buildings.Count;
		for (int i = 0; i < count; ++i) {
			BuildingClass * const building = Buildings.Items[i];
			if (building != nullptr && !building->InLimbo && building->Type->SiloDamage) {
				building->Mark(MarkType::Change); // slot 73
			}
		}
	}
}

// The counter a factory building of `object`'s kind is counted in, or null
// (the switch 0x4FF980 and 0x4FFA50 share, written once).
static int * FactoryCounter(HouseClass * house, ObjectClass * object)
{
	TechnoTypeClass const * type = object->GetTechnoType();
	bool const naval = type != nullptr && type->Naval;
	switch (static_cast<int>(static_cast<BuildingClass *>(object)->Type->Factory)) {
	case 1:    // Unit
	case 0x28: // UnitType
		return naval ? &house->NumShipyards : &house->NumWarFactories;
	case 2: // Aircraft
	case 3: // AircraftType
		return &house->NumAirpads;
	case 6: // Building
	case 7: // BuildingType
		return &house->NumConYards;
	case 0xF:  // Infantry
	case 0x10: // InfantryType
		return &house->NumBarracks;
	default:
		return nullptr;
	}
}

// gamemd 0x4FF980 HouseClass::RemoveFactoryCount(ObjectClass *) (?)
void HouseClass::RemoveFactoryCount(ObjectClass * object)
{
	if (object->WhatAmI() != AbstractType::Building) {
		return;
	}
	if (int * counter = FactoryCounter(this, object)) {
		--*counter;
	}
}

// gamemd 0x4FFA50 HouseClass::AddFactoryCount(ObjectClass *) (?)
void HouseClass::AddFactoryCount(ObjectClass * object)
{
	if (object->WhatAmI() != AbstractType::Building) {
		return;
	}
	if (int * counter = FactoryCounter(this, object)) {
		++*counter;
	}
}

// gamemd 0x4FB920 HouseClass::SDDTORAllAndTriggers()
void HouseClass::SDDTORAllAndTriggers()
{
	// Both loops re-read Items and Count every turn and step back after a
	// deletion: the destructors of the executable take the object out of
	// its array. One that did not would be found again at the same index
	// (and freed twice there).
	for (int index = 0; index < TechnoClass::Array.Count; ++index) {
		TechnoClass * techno = TechnoClass::Array.Items[index];
		if (techno->Owner == this) { // read before the null test, as in the original
			delete techno;
			--index;
		}
	}
	for (int index = 0; index < TriggerClass::Array.Count; ++index) {
		TriggerClass * trigger = TriggerClass::Array.Items[index];
		if (trigger->Type->House == Type) {
			delete trigger;
			--index;
		}
	}
	delete this; // the scalar deleting destructor, slot 8 (+0x20)
}

// gamemd 0x5046F0 HouseClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL HouseClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7EA940.. are D9D4A910, 11D187C6, A00007B7,
	// D1AFDD24.
	*id = ClassIds::House;
	return 0;
}

// gamemd 0x50D610 HouseClass::RecordStartingForces() (?)
void HouseClass::RecordStartingForces()
{
	// The count is read once; entries are made exactly as AddStartingUnit
	// makes them (the allocation and the vector's AddItem are inlined in
	// the original).
	for (int index = TechnoClass::Array.Count - 1; index >= 0; --index) {
		TechnoClass * techno = TechnoClass::Array.Items[index];
		if (techno->Owner != this) {
			continue;
		}
		CellStruct cell;
		techno->GetMapCoords(&cell);
		AddStartingUnit(techno->GetTechnoType(), cell);
	}
}

// gamemd 0x4F6990 HouseClass::Available_Money() const
// The stored ore's value (an integer already) times the country's
// IncomeMult, a float, plus Balance, truncated toward zero. Type is read
// unchecked, as in the original.
long OPENYR_SYSTEM_CALL HouseClass::Available_Money() const
{
	double const value = FPU::Chop_Multiply(static_cast<double>(OwnedTiberium.GetTotalValue()),
		static_cast<double>(Type->IncomeMult));
	return FPU::Ftol(FPU::Chop_Add(value, static_cast<double>(Balance)));
}

// gamemd 0x5013A0 HouseClass::Fire_Sale()
long OPENYR_SYSTEM_CALL HouseClass::Fire_Sale()
{
	if (OwnedBuildings <= 0) {
		return 1; // S_FALSE
	}
	// The count is read once (+0x54): a sale that shortened the list
	// leaves the executable reading the words past its new end (the stale
	// pointers its removal left behind).
	int const count = Buildings.Count;
	for (int index = 0; index < count; ++index) {
		if constexpr (Fixes::Enabled) {
			// FIX HouseFireSaleLiveCount: the executable walks the list to
			// the count it read before the first sale, past the live count
			// when a sale shortened the list; this stops at the live count.
			if (index >= Buildings.Count) {
				break;
			}
		}
		BuildingClass * building = Buildings.Items[index];
		if (building != nullptr && !building->InLimbo && building->Health > 0) {
			building->Sell(1);
		}
	}
	return 0; // S_OK
}

// gamemd 0x5095D0 HouseClass::CountTeamsOfType(TeamTypeClass *) const (?)
int HouseClass::CountTeamsOfType(TeamTypeClass const * type) const
{
	int count = 0;
	for (int index = TeamClass::ArrayCount - 1; index >= 0; --index) {
		TeamClass const * team = TeamClass::ArrayItems[index];
		if (team != nullptr && team->Owner == this && team->Type == type) {
			++count;
		}
	}
	return count;
}

// gamemd 0x505310 HouseClass::FirstOwnedFromArray(DynamicVectorClass<BuildingTypeClass *> const &) const (?)
BuildingTypeClass * HouseClass::FirstOwnedFromArray(DynamicVectorClass<BuildingTypeClass *> const & types) const
{
	// shl by cl: only the low five bits of the index count, so "not
	// found" (-1) tests bit 31 and "<random>" (-2) bit 30.
	int const country = HouseTypeClass::FindIndexOfName(Type->ParentCountry);
	unsigned const mask = 1u << (static_cast<unsigned>(country) & 31u);
	for (int index = 0; index < types.Count; ++index) {
		BuildingTypeClass * type = types.Items[index];
		if ((type->OwnerFlags & mask) != 0) {
			return type;
		}
	}
	return nullptr;
}

// gamemd 0x5051E0 HouseClass::FirstBuildableFromArray(DynamicVectorClass<BuildingTypeClass *> const &) const
BuildingTypeClass * HouseClass::FirstBuildableFromArray(DynamicVectorClass<BuildingTypeClass *> const & types) const
{
	// shl by cl, as in FirstOwnedFromArray: only the low five bits of an
	// index count.
	int const country = HouseTypeClass::FindIndexOfName(Type->ParentCountry);
	unsigned const parentBit = 1u << (static_cast<unsigned>(country) & 31u);
	for (int index = 0; index < types.Count; ++index) {
		BuildingTypeClass * const type = types.Items[index];
		if ((type->OwnerFlags & parentBit) == 0) {
			continue;
		}
		unsigned const ownBit = 1u << (static_cast<unsigned>(Type->ArrayIndex) & 31u);
		if (type->RequiredHouses != 0xFFFFFFFFu && (type->RequiredHouses & ownBit) == 0) {
			continue;
		}
		if (type->ForbiddenHouses != 0xFFFFFFFFu && (type->ForbiddenHouses & ownBit) != 0) {
			continue;
		}
		if (type->AIBasePlanningSide != -1 && type->AIBasePlanningSide != Type->SideIndex) {
			continue;
		}
		// LIBRARY Gamma6 (Ares 0.8): campaigns keep their super weapons.
		if ((Library::Points ? Library::Gamma6::Super_Weapons_Allowed() : Unsorted::SWAllowed)) {
			return type;
		}
		if (type->SuperWeapon == -1) {
			return type;
		}
		RulesClass const * const rules = RulesClass::Instance;
		for (int tech = 0; tech < rules->BuildTech.Count; ++tech) {
			if (rules->BuildTech.Items[tech] == type) {
				return type;
			}
		}
		// The house's super of that type, unchecked as in the original.
		if (!Supers.Items[type->SuperWeapon]->Type->DisableableFromShell) {
			return type;
		}
	}
	return nullptr;
}

#include "factory/factoryclass.h"
#include "mission/missioncontrolclass.h"
#include "unit/unitclass.h"

// gamemd 0x4F7870 HouseClass::CanBuild(TechnoTypeClass const *, bool, bool)
CanBuildResult HouseClass::CanBuild(TechnoTypeClass const * type, bool buildLimitOnly, bool allowIfInProduction)
{
	if (!buildLimitOnly) {
		if (type->Unbuildable) {
			return CanBuildResult::Unbuildable;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): Prerequisite.RequiredTheaters= and
			// Prerequisite.Negative=, which PrerequisiteOverride does not
			// lift.
			if (!Library::Gamma1::Theater_And_Negative(this, type)) {
				return CanBuildResult::Unbuildable;
			}
		}

		// Both lists are walked on copies, as in the original (0x4779E0).
		DynamicVectorClass<int> const overrides(type->PrerequisiteOverride);
		bool overridden = false;
		for (int i = 0; i < overrides.Count; ++i) {
			if (ActiveBuildingTypes.GetItemCount(overrides.Items[i]) > 0) {
				overridden = true;
				break;
			}
		}
		if (!overridden) {
			for (int i = 0; i < SecretLabs.Count; ++i) {
				if (SecretLabs.Items[i]->GetSecretProduction() == type) {
					overridden = true;
					break;
				}
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 ReverseEngineersVictims (Ares 0.2): a type the
			// house reverse-engineered, as a secret lab's product.
			if (!overridden) {
				overridden = Library::Gamma2::Reverse_Engineered(this, type);
			}
		}

		if (!overridden) {
			if (type->TechLevel == -1) {
				return CanBuildResult::Unbuildable;
			}
			DynamicVectorClass<int> const prerequisites(type->Prerequisite);
			int const techLevel = TechLevel;

			if (type->RequiresStolenAlliedTech && !Side0TechInfiltrated) {
				return CanBuildResult::Unbuildable;
			}
			if (type->RequiresStolenSovietTech && !Side1TechInfiltrated) {
				return CanBuildResult::Unbuildable;
			}
			if (type->RequiresStolenThirdTech && !Side2TechInfiltrated) {
				return CanBuildResult::Unbuildable;
			}
			if constexpr (Library::Points) {
				// LIBRARY Alpha8 RequiresTheater= and RequiresStolenTech=
				// (1.10), for every house.
				if (!Library::Alpha8::Theater_And_Stolen_Tech(this, type)) {
					return CanBuildResult::Unbuildable;
				}
				// LIBRARY Gamma1 (Ares 0.1): Prerequisite.StolenTechs=.
				if (!Library::Gamma1::Stolen_Techs_Met(this, type)) {
					return CanBuildResult::Unbuildable;
				}
			}

			// shl by cl: only the low five bits of the country's index
			// count, so the 33rd country shares the first one's bit. The
			// country is read in each check, after its mask is found set
			// (0x4F79F3, 0x4F7A82).
			auto const ownBit = [this] { return 1u << (static_cast<unsigned>(Type->ArrayIndex) & 31u); };
			unsigned const required = type->RequiredHouses;
			if (required != 0xFFFFFFFFu && (required & ownBit()) == 0) {
				// The four ...AltOwner masks let another country's
				// bit through for one kind of object each.
				bool const alternate =
					((required & InfantryAltOwner) != 0 && type->WhatAmI() == AbstractType::InfantryType)
					|| ((required & UnitAltOwner) != 0 && type->WhatAmI() == AbstractType::UnitType)
					|| ((required & AircraftAltOwner) != 0 && type->WhatAmI() == AbstractType::AircraftType)
					|| ((required & BuildingAltOwner) != 0 && type->WhatAmI() == AbstractType::BuildingType);
				if (!alternate) {
					return CanBuildResult::Unbuildable;
				}
			}
			if (type->ForbiddenHouses != 0xFFFFFFFFu && (type->ForbiddenHouses & ownBit()) != 0) {
				return CanBuildResult::Unbuildable;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 FactoryOwners= and FactoryOwners.Forbidden=
				// (Ares 0.6): a factory first owned by the right country, or
				// its plans.
				if (!Library::Gamma6::Factory_Owners_Met(this, type)) {
					return CanBuildResult::Unbuildable;
				}
			}

			// With superweapons switched off, a building that grants one
			// which the option may disable is not offered, unless it is
			// one of the rules' BuildTech.
			// LIBRARY Gamma6 (Ares 0.8): campaigns keep their super weapons.
			if (!(Library::Points ? Library::Gamma6::Super_Weapons_Allowed() : Unsorted::SWAllowed) && type->WhatAmI() == AbstractType::BuildingType) {
				int const super = static_cast<BuildingTypeClass const *>(type)->SuperWeapon;
				if (super != -1) {
					RulesClass const * const rules = RulesClass::Instance;
					bool tech = false;
					for (int i = 0; i < rules->BuildTech.Count; ++i) {
						if (rules->BuildTech.Items[i] == type) {
							tech = true;
							break;
						}
					}
					// The house's super of that type, unchecked as in the
					// original.
					if (!tech && Supers.Items[super]->Type->DisableableFromShell) {
						return CanBuildResult::Unbuildable;
					}
				}
			}

			if (type->TechLevel > techLevel) {
				return CanBuildResult::Unbuildable;
			}

			// IsControlledByHuman (0x50B730), inlined. A house no human
			// controls is done here: neither the prerequisites nor the
			// BuildLimit below are looked at for it.
			bool human = IsHumanPlayer;
			if (SessionClass::Instance.GameMode == 0) { // a campaign game
				human = IsHumanPlayer || IsInPlayerControl;
			}
			if (!human) {
				return CanBuildResult::Buildable;
			}

			if constexpr (Library::Points) {
				// LIBRARY Alpha8 NegativePrerequisite= and
				// AlternatePrerequisite= (1.10): none of the negative list
				// active; the alternate list, all met, stands in for the
				// Prerequisite= list below (the BuildLimit still asked:
				// CanBuild's own buildLimitOnly part).
				if (Library::Alpha8::Negative_Prerequisite(this, type)) {
					return CanBuildResult::Unbuildable;
				}
				if (Library::Alpha8::Alternate_Prerequisite(this, type)) {
					return CanBuild(type, true, allowIfInProduction);
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): Prerequisite.List#= and
				// [GenericPrerequisites]; -1 leaves it to the loop below.
				int const listed = Library::Gamma1::Prerequisite_Lists(this, type);
				if (listed == 0) {
					return CanBuildResult::Unbuildable;
				}
				if (listed == 1) {
					return CanBuild(type, true, allowIfInProduction);
				}
			}
			for (int i = 0; i < prerequisites.Count; ++i) {
				int const prerequisite = prerequisites.Items[i];
				// The rules pointer is read again after every count, as
				// in the original.
				TypeList<int> RulesClass::* list = nullptr;
				switch (prerequisite) {
				case -1: list = &RulesClass::PrerequisitePower; break;
				case -2: list = &RulesClass::PrerequisiteFactory; break;
				case -3: list = &RulesClass::PrerequisiteBarracks; break;
				case -4: list = &RulesClass::PrerequisiteRadar; break;
				case -5: list = &RulesClass::PrerequisiteTech; break;
				case -6: list = &RulesClass::PrerequisiteProc; break;
				default: break;
				}
				if (list != nullptr) {
					// A generic prerequisite: an active building of any
					// type in the rules' list.
					bool found = false;
					for (int k = 0; k < (RulesClass::Instance->*list).Count; ++k) {
						if (ActiveBuildingTypes.GetItemCount((RulesClass::Instance->*list).Items[k]) > 0) {
							found = true;
							break;
						}
					}
					if constexpr (Library::Points) {
						// LIBRARY Gamma1 (Ares 0.1): an upgrade of the list
						// in place.
						if (!found) {
							found = Library::Gamma1::Upgrade_Listed(this, RulesClass::Instance->*list);
						}
					}
					if (prerequisite == -6) {
						// The refinery: an active vehicle of the alternate
						// type will do as well. It is counted even when a
						// building was found.
						UnitTypeClass * const alternate = RulesClass::Instance->PrerequisiteProcAlternate;
						if (alternate != nullptr && ActiveUnitTypes.GetItemCount(alternate->ArrayIndex) > 0) {
							found = true;
						}
					}
					if (!found) {
						return CanBuildResult::Unbuildable;
					}
					continue;
				}
				if constexpr (Fixes::Enabled) {
					// FIX HousePrerequisiteBelowArray: the executable reads
					// BuildingTypeClass::Array before its start for a code
					// under -6 (a word that is no type); this takes such a
					// prerequisite as never met.
					if (prerequisite < 0) {
						return CanBuildResult::Unbuildable;
					}
				}
				// Unchecked above, as in the original.
				BuildingTypeClass * const wanted = BuildingTypeClass::ArrayItems[prerequisite];
				if (wanted->PowersUpBuilding[0] == '\0') {
					// Exactly zero fails (the generic lists test for more
					// than zero).
					if (ActiveBuildingTypes.GetItemCount(prerequisite) == 0) {
						return CanBuildResult::Unbuildable;
					}
					continue;
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 (Ares 0.1): every building is asked.
					if (Library::Gamma1::In_Series()) {
						if (!Library::Gamma1::Has_Upgrade(this, wanted)) {
							return CanBuildResult::Unbuildable;
						}
						continue;
					}
				}
				// An upgrade. Quirk: only one building is asked, the last
				// of the house's buildings that is placed, powered and
				// not being sold; an upgrade sitting on any other building
				// does not count.
				BuildingClass * host = nullptr;
				for (int k = Buildings.Count - 1; k >= 0; --k) {
					BuildingClass * const building = Buildings.Items[k];
					if (building->InLimbo || !building->HasPower
						|| building->GetCurrentMission() == Mission::Selling // slot 97
						|| building->QueuedMission == Mission::Selling) {
						continue;
					}
					host = building;
					break;
				}
				if (host == nullptr) {
					return CanBuildResult::Unbuildable;
				}
				bool carried = false;
				for (int k = 0; k < 3; ++k) {
					if (host->Upgrades[k] == wanted) {
						carried = true;
						break;
					}
				}
				if (!carried) {
					return CanBuildResult::Unbuildable;
				}
			}
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Delta4 BuildLimitGroup.*= (Phobos 0.4): the group's
		// limit reached stops it, before its own BuildLimit=.
		if (Library::Delta4::Group_Limit_Reached(this, type, allowIfInProduction)) {
			return CanBuildResult::TemporarilyUnbuildable;
		}
	}

	// The BuildLimit. Whether one of the house's factories is making the
	// type right now (the body is repeated per kind in the original).
	auto const inProduction = [this, type]() {
		for (int i = 0; i < FactoryClass::Array.Count; ++i) {
			FactoryClass * const factory = FactoryClass::Array.Items[i];
			if (factory->Owner == this && factory->GetObject() != nullptr
				&& factory->GetObject()->GetTechnoType() == type) { // slot 33
				// The original answers by the factory pointer itself,
				// which is never null here.
				return CanBuildResult::Buildable;
			}
		}
		return CanBuildResult::TemporarilyUnbuildable;
	};
	// |limit| as cdq / xor / sub computes it: the lowest int stays itself.
	auto const magnitude = [](int limit) {
		return limit < 0 ? static_cast<int>(0u - static_cast<unsigned>(limit)) : limit;
	};

	CounterClass * produced = nullptr;
	CounterClass * owned = nullptr;
	switch (type->WhatAmI()) { // slot 11
	case AbstractType::AircraftType:
		produced = &FactoryProducedAircraftTypes;
		owned = &OwnedAircraftTypes;
		break;
	case AbstractType::BuildingType:
		produced = &FactoryProducedBuildingTypes;
		owned = &OwnedBuildingTypes;
		break;
	case AbstractType::UnitType:
		produced = &FactoryProducedUnitTypes;
		owned = &OwnedUnitTypes;
		break;
	case AbstractType::InfantryType: {
		if (type->BuildLimit <= 0
			&& FactoryProducedInfantryTypes.GetItemCount(type->GetArrayIndex()) >= magnitude(type->BuildLimit)) {
			return CanBuildResult::Unbuildable;
		}
		int count = OwnedInfantryTypes.GetItemCount(type->GetArrayIndex());
		if (static_cast<InfantryTypeClass const *>(type)->VehicleThief) {
			// A hijacker lives on inside the vehicle it took.
			for (int i = 0; i < UnitClass::Array.Count; ++i) {
				UnitClass const * const unit = UnitClass::Array.Items[i];
				if (unit->Owner == this && unit->HijackerInfantryType == type->GetArrayIndex()) {
					++count;
				}
			}
		}
		int const limit = type->BuildLimit;
		if (limit <= 0 || count < limit) {
			return CanBuildResult::Buildable;
		}
		// Over the limit (hijackers can take it there) nothing in
		// production helps.
		if (!allowIfInProduction || count != limit) {
			return CanBuildResult::TemporarilyUnbuildable;
		}
		return inProduction();
	}
	default:
		return CanBuildResult::Buildable;
	}

	int const limit = type->BuildLimit;
	if (limit <= 0) {
		// A limit of zero or below counts what the factories produced,
		// for good.
		if (produced->GetItemCount(type->GetArrayIndex()) >= magnitude(limit)) {
			return CanBuildResult::Unbuildable;
		}
		return CanBuildResult::Buildable;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): what it deploys or undeploys into
		// counts too.
		if (owned->GetItemCount(type->GetArrayIndex()) + Library::Gamma1::Deployed_Count(this, type) < type->BuildLimit) {
			return CanBuildResult::Buildable;
		}
	} else {
		if (owned->GetItemCount(type->GetArrayIndex()) < type->BuildLimit) {
			return CanBuildResult::Buildable;
		}
	}
	if (!allowIfInProduction) {
		return CanBuildResult::TemporarilyUnbuildable;
	}
	return inProduction();
}

// gamemd 0x50BF60 HouseClass::CalculateCostMultipliers()
void HouseClass::CalculateCostMultipliers()
{
	CostInfantryMult = 1.0f;
	CostUnitsMult = 1.0f;
	CostAircraftMult = 1.0f;
	CostBuildingsMult = 1.0f;
	CostDefensesMult = 1.0f;
	// fld bonus; fmul mult; fstp mult: each product is stored as a float
	// before the next plant multiplies it. The count and the plant's type
	// are read again for every field.
	for (int index = 0; index < FactoryPlants.Count; ++index) {
		BuildingClass const * const plant = FactoryPlants.Items[index];
		CostInfantryMult = FPU::Chop_To_Float(FPU::Chop_Multiply(plant->Type->InfantryCostBonus, CostInfantryMult));
		CostUnitsMult = FPU::Chop_To_Float(FPU::Chop_Multiply(plant->Type->UnitsCostBonus, CostUnitsMult));
		CostAircraftMult = FPU::Chop_To_Float(FPU::Chop_Multiply(plant->Type->AircraftCostBonus, CostAircraftMult));
		CostBuildingsMult = FPU::Chop_To_Float(FPU::Chop_Multiply(plant->Type->BuildingsCostBonus, CostBuildingsMult));
		CostDefensesMult = FPU::Chop_To_Float(FPU::Chop_Multiply(plant->Type->DefensesCostBonus, CostDefensesMult));
	}
}

// gamemd 0x4F9790 HouseClass::TakeMoney(int)
void HouseClass::TakeMoney(int amount)
{
	float const oldTotal = OwnedTiberium.GetTotalAmount();
	int const oldStorage = TotalStorage;
	int spent;
	if (amount <= Balance) {
		// Also every amount below zero: the balance grows and the spent
		// count shrinks.
		Balance -= amount;
		spent = amount;
	} else {
		int remaining = amount - Balance;
		spent = Balance;
		Balance = 0;
		// The "> 0" tests are x87 compares: false for a NaN total.
		if (remaining > 0 && OwnedTiberium.GetTotalAmount() > 0.0f) {
			// The count is read once, the items anew for every building.
			int const count = Buildings.Count;
			for (int index = 0; index < count; ++index) {
				BuildingClass * const building = Buildings.Items[index];
				if (building != nullptr && building->Tiberium.GetTotalAmount() > 0.0f) {
					do {
						if (remaining <= 0) {
							break;
						}
						// A total above 0 needs a kind above 0, so the
						// answer is never -1 here (the executable does not
						// check it).
						int const slot = building->Tiberium.FirstUsedSlot();
						while (building->Tiberium.GetAmount(slot) > 0.0f) {
							// One unit, or what is left of it; the house's
							// own count loses the same.
							float const removed = building->Tiberium.RemoveAmount(1.0f, slot);
							OwnedTiberium.RemoveAmount(removed, slot);
							int const value = FPU::Ftol(FPU::Chop_Multiply(
								FPU::Chop_Multiply(static_cast<double>(TiberiumClass::Array.Items[slot]->Value),
								                   static_cast<double>(Type->IncomeMult)),
								static_cast<double>(removed)));
							remaining -= value;
							spent += value;
							if (remaining < 0) {
								// Paid too much: the change goes back
								// into the balance and off the spent
								// count.
								Balance -= remaining;
								spent += remaining;
								remaining = 0;
								break;
							}
							if (remaining <= 0) {
								break;
							}
						}
					} while (building->Tiberium.GetTotalAmount() > 0.0f);
				}
				if (remaining == 0) {
					break;
				}
			}
		}
	}
	UpdateAllSilos(FPU::Ftol(static_cast<double>(oldTotal)), oldStorage);
	CreditsSpent += spent;
}

// gamemd 0x502D60 HouseClass::ComputeCRC(CRCEngine &) const
void HouseClass::ComputeCRC(CRCEngine & crc) const
{
	// CDTimerClass::GetTimeLeft inlined three times: the frames left,
	// none once the started timer has run its course.
	auto const timeLeft = [](CDTimerClass const & timer) {
		int left = timer.TimeLeft;
		if (timer.StartTime != -1) {
			int const elapsed = Unsorted::CurrentFrame - timer.StartTime;
			left = elapsed < left ? left - elapsed : 0;
		}
		return left;
	};
	AbstractClass::ComputeCRC(crc);
	crc(AIDifficulty);
	crc(Type->ArrayIndex);
	crc(FirepowerMultiplier);
	crc(GroundspeedMultiplier);
	crc(AirspeedMultiplier);
	crc(ArmorMultiplier);
	crc(ROFMultiplier);
	crc(CostMultiplier);
	crc(BuildTimeMultiplier);
	crc(RepairDelay);
	crc(BuildDelay);
	crc(IsHumanPlayer);
	crc(Production);
	crc(AutocreateAllowed);
	crc(AITriggersActive);
	crc(Defeated);
	crc(IQLevel2);
	crc(AIMode);
	crc(AllowWinBlocks);
	crc(timeLeft(RepairTimer));
	crc(timeLeft(AlertTimer));
	crc(timeLeft(BorrowedTime));
	crc(OwnedUnits);
	crc(OwnedBuildings);
	crc(OwnedInfantry);
	crc(OwnedAircraft);
	crc(Balance);
	crc(TotalStorage);
	crc(NumAirpads);
	crc(NumBarracks);
	crc(NumWarFactories);
	// The shipyards come before the construction yards here, against
	// the order of the fields.
	crc(NumShipyards);
	crc(NumConYards);
	crc(NumOrePurifiers);
	crc(PowerOutput);
	crc(PowerDrain);
	crc(MapIsClear);
	crc(WhoLastHurtMe);
	crc(EnemyHouseIndex);
	Base.ComputeCRC(crc); // BaseClass slot 2
}

// gamemd 0x510E10 HouseClass::GetPlayerAtName(int, char *, int) (?)
void HouseClass::GetPlayerAtName(int houseNumber, char * buffer, int size)
{
	if (size < 16) {
		if (size < 1) {
			return;
		}
		*buffer = '\0';
	}
	char const * name = ""; // 0x889F64
	switch (houseNumber) {
	case 4475: name = "<Player @ A>"; break;
	case 4476: name = "<Player @ B>"; break;
	case 4477: name = "<Player @ C>"; break;
	case 4478: name = "<Player @ D>"; break;
	case 4479: name = "<Player @ E>"; break;
	case 4480: name = "<Player @ F>"; break;
	case 4481: name = "<Player @ G>"; break;
	case 4482: name = "<Player @ H>"; break;
	default: break;
	}
	std::size_t const length = std::strlen(name);
	if constexpr (Fixes::Enabled) {
		// FIX HousePlayerAtNameBound: the executable copies the name and
		// its terminator whatever `size` says (13 bytes into a buffer that
		// may hold 1 to 12: an unbounded copy); this writes only what fits,
		// closed with a terminator.
		std::size_t const room = static_cast<std::size_t>(size);
		if (length + 1 > room) {
			std::memcpy(buffer, name, room - 1);
			buffer[room - 1] = '\0';
			return;
		}
	}
	std::memcpy(buffer, name, length + 1); // the in-line strcpy
}

// gamemd 0x509400 HouseClass::AdjustThreats()
void HouseClass::AdjustThreats()
{
	// 0x4204 dwords, the whole 130 x 130 array. TechnoClass::Array's Count
	// is read once, before the walk.
	std::memset(ThreatPosedEstimates, 0, sizeof(ThreatPosedEstimates));
	for (int index = TechnoClass::Array.Count - 1; index >= 0; --index) {
		TechnoClass * const techno = TechnoClass::Array.Items[index];
		if (techno->InLimbo || !techno->IsAlive) {
			continue;
		}
		int const threat = techno->GetThreatValue(); // slot 176
		if (threat <= 0) {
			continue;
		}
		// The kind is asked up to three times (slot 11).
		AbstractType const kind = techno->WhatAmI();
		int at;
		if (kind == AbstractType::Infantry || kind == AbstractType::Unit || kind == AbstractType::Aircraft) {
			FootClass const * const foot = static_cast<FootClass const *>(techno);
			// Compared with the zero cell at 0xA8EF98: a foot that has not
			// stood on a cell yet.
			if (foot->LastMapCoords.X == 0 && foot->LastMapCoords.Y == 0) {
				continue;
			}
			at = MapClass::GetThreatPosedIndex(foot->LastMapCoords);
			HouseClass const * const owner = techno->Owner;
			if (owner == this) {
				continue;
			}
			// IsControlledByHuman (0x50B730) and IsAlliedWith (0x4F9A50),
			// both inlined in the original.
			if (IsControlledByHuman() && IsAlliedWith(owner)) {
				continue;
			}
		} else {
			at = MapClass::GetThreatPosedIndex(techno->GetCell()->MapCoords); // slot 111
		}
		// AdjustThreatPosed (0x4FA2E0) inlined for a positive amount; as
		// there, the block's cells are added to unchecked, past the array's
		// ends for a cell at its edge (FIX HouseThreatPosedBound, see
		// AdjustThreatPosed).
		AdjustThreatPosed(at, threat);
	}
}

// gamemd 0x50D440 HouseClass::RespawnStartingForces()
void HouseClass::RespawnStartingForces()
{
	for (int index = StartingUnits.Count - 1; index >= 0; --index) {
		StartingTechnoStruct const * const entry = StartingUnits.Items[index];
		TechnoTypeClass * const type = entry->Unit;
		TechnoClass * techno = nullptr;
		switch (type->WhatAmI()) { // slot 11
		case AbstractType::AircraftType:
		case AbstractType::BuildingType:
		case AbstractType::UnitType:
		case AbstractType::InfantryType: {
			// Slot 35, with this house as the owner; kept only when the
			// object is a techno (AbstractFlags bit 0).
			ObjectClass * const object = type->CreateObject(this);
			if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
				techno = static_cast<TechnoClass *>(object);
			}
			break;
		}
		default:
			break;
		}
		CoordStruct coords;
		MapClass::Instance.GetCellAt(entry->Cell)->GetCoords(&coords); // slot 18
		if constexpr (Fixes::Enabled) {
			// FIX HouseRespawnNoTechno: the executable calls ForceCreate
			// through null for an entry of another kind or one its type
			// made nothing of; this passes the entry over.
			if (techno == nullptr) {
				continue;
			}
		}
		if (!techno->ForceCreate(coords, 0)) { // slot 292
			techno->UnInit(); // slot 62
		}
	}
}

// gamemd 0x4F69D0 HouseClass::Available_Storage() const
// The ore held is a float sum, truncated toward zero before the
// subtraction.
long OPENYR_SYSTEM_CALL HouseClass::Available_Storage() const
{
	return TotalStorage - FPU::Ftol(static_cast<double>(OwnedTiberium.GetTotalAmount()));
}

// gamemd 0x510860 BasePlanningCellContainer::AddCapacity(int)
bool BasePlanningCellContainer::AddCapacity(int additionalCapacity)
{
	if (additionalCapacity < 0) {
		return false;
	}
	BasePlanningCell * items = new (std::nothrow) BasePlanningCell[static_cast<std::size_t>(Capacity + additionalCapacity)];
	if (items == nullptr) {
		return false;
	}
	for (int index = 0; index < Count; ++index) {
		items[index] = Items[index];
	}
	delete[] Items;
	Items = items;
	Capacity += additionalCapacity;
	Unknown_10 = 0;
	return true;
}

// gamemd 0x5108F0 BasePlanningCellContainer::Comparator(const void *, const void *)
int BasePlanningCellContainer::Comparator(void const * left, void const * right)
{
	int const a = static_cast<BasePlanningCell const *>(left)->Weight;
	int const b = static_cast<BasePlanningCell const *>(right)->Weight;
	if (a == b) {
		return 0;
	}
	return a > b ? 1 : -1;
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to HouseClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
class BuildingClass;
class BuildingTypeClass;
class SuperClass;
class TagClass;
class TeamTypeClass;
// gamemd 0x5105A0 VectorClass<BuildingTypeClass const *>::VectorClass(int, BuildingTypeClass const * *)
template VectorClass<BuildingTypeClass const *>::VectorClass(int, BuildingTypeClass const * *);
// gamemd 0x50E950 VectorClass<BuildingTypeClass const *>::SetCapacity(int, BuildingTypeClass const * *)
template bool VectorClass<BuildingTypeClass const *>::SetCapacity(int, BuildingTypeClass const * *);
// gamemd 0x50EA00 VectorClass<BuildingTypeClass const *>::Clear()
template void VectorClass<BuildingTypeClass const *>::Clear();
// gamemd 0x50EA90 DynamicVectorClass<BuildingTypeClass const *>::SetCapacity(int, BuildingTypeClass const * *)
template bool DynamicVectorClass<BuildingTypeClass const *>::SetCapacity(int, BuildingTypeClass const * *);
// gamemd 0x50E4A0 DynamicVectorClass<BuildingTypeClass const *>::Clear()
template void DynamicVectorClass<BuildingTypeClass const *>::Clear();
// gamemd 0x50EB40 DynamicVectorClass<BuildingTypeClass const *>::FindItemIndex(BuildingTypeClass const * const &) const
template int DynamicVectorClass<BuildingTypeClass const *>::FindItemIndex(BuildingTypeClass const * const &) const;
// gamemd 0x510690 VectorClass<StartingTechnoStruct *>::VectorClass(int, StartingTechnoStruct * *)
template VectorClass<StartingTechnoStruct *>::VectorClass(int, StartingTechnoStruct * *);
// gamemd 0x50EC60 VectorClass<StartingTechnoStruct *>::SetCapacity(int, StartingTechnoStruct * *)
template bool VectorClass<StartingTechnoStruct *>::SetCapacity(int, StartingTechnoStruct * *);
// gamemd 0x50ED10 VectorClass<StartingTechnoStruct *>::Clear()
template void VectorClass<StartingTechnoStruct *>::Clear();
// gamemd 0x50EDA0 DynamicVectorClass<StartingTechnoStruct *>::SetCapacity(int, StartingTechnoStruct * *)
template bool DynamicVectorClass<StartingTechnoStruct *>::SetCapacity(int, StartingTechnoStruct * *);
// gamemd 0x50E500 DynamicVectorClass<StartingTechnoStruct *>::Clear()
template void DynamicVectorClass<StartingTechnoStruct *>::Clear();
// gamemd 0x50EE50 DynamicVectorClass<StartingTechnoStruct *>::FindItemIndex(StartingTechnoStruct * const &) const
template int DynamicVectorClass<StartingTechnoStruct *>::FindItemIndex(StartingTechnoStruct * const &) const;
// gamemd 0x50F520 VectorClass<HouseClass::BuildChoiceClass *>::SetCapacity(int, HouseClass::BuildChoiceClass * *)
template bool VectorClass<HouseClass::BuildChoiceClass *>::SetCapacity(int, HouseClass::BuildChoiceClass * *);
// gamemd 0x50F5D0 VectorClass<HouseClass::BuildChoiceClass *>::Clear()
template void VectorClass<HouseClass::BuildChoiceClass *>::Clear();
// gamemd 0x50F660 DynamicVectorClass<HouseClass::BuildChoiceClass *>::SetCapacity(int, HouseClass::BuildChoiceClass * *)
template bool DynamicVectorClass<HouseClass::BuildChoiceClass *>::SetCapacity(int, HouseClass::BuildChoiceClass * *);
// gamemd 0x50E640 DynamicVectorClass<HouseClass::BuildChoiceClass *>::Clear()
template void DynamicVectorClass<HouseClass::BuildChoiceClass *>::Clear();
// gamemd 0x50F710 DynamicVectorClass<HouseClass::BuildChoiceClass *>::FindItemIndex(HouseClass::BuildChoiceClass * const &) const
template int DynamicVectorClass<HouseClass::BuildChoiceClass *>::FindItemIndex(HouseClass::BuildChoiceClass * const &) const;
// gamemd 0x50F780 VectorClass<TeamTypeClass const *>::SetCapacity(int, TeamTypeClass const * *)
template bool VectorClass<TeamTypeClass const *>::SetCapacity(int, TeamTypeClass const * *);
// gamemd 0x50F830 VectorClass<TeamTypeClass const *>::Clear()
template void VectorClass<TeamTypeClass const *>::Clear();
// gamemd 0x50F8C0 DynamicVectorClass<TeamTypeClass const *>::SetCapacity(int, TeamTypeClass const * *)
template bool DynamicVectorClass<TeamTypeClass const *>::SetCapacity(int, TeamTypeClass const * *);
// gamemd 0x50E6A0 DynamicVectorClass<TeamTypeClass const *>::Clear()
template void DynamicVectorClass<TeamTypeClass const *>::Clear();
// gamemd 0x50F970 DynamicVectorClass<TeamTypeClass const *>::FindItemIndex(TeamTypeClass const * const &) const
template int DynamicVectorClass<TeamTypeClass const *>::FindItemIndex(TeamTypeClass const * const &) const;
// gamemd 0x50EFD0 VectorClass<AngerStruct>::Clear()
template void VectorClass<AngerStruct>::Clear();
// gamemd 0x50E560 DynamicVectorClass<AngerStruct>::Clear()
template void DynamicVectorClass<AngerStruct>::Clear();
// gamemd 0x50F300 VectorClass<ScoutStruct>::Clear()
template void VectorClass<ScoutStruct>::Clear();
// gamemd 0x50E5D0 DynamicVectorClass<ScoutStruct>::Clear()
template void DynamicVectorClass<ScoutStruct>::Clear();
// gamemd 0x50FA90 VectorClass<bool>::Clear()
template void VectorClass<bool>::Clear();
// gamemd 0x50E700 DynamicVectorClass<bool>::Clear()
template void DynamicVectorClass<bool>::Clear();
// The rest of the bool vectors' functions (wave 22a): the templates'
// bodies with one-byte elements.
// gamemd 0x50F9A0 VectorClass<bool>::operator==(VectorClass<bool> const &) const
template bool VectorClass<bool>::operator==(VectorClass<bool> const &) const;
// gamemd 0x50F9E0 VectorClass<bool>::SetCapacity(int, bool *)
template bool VectorClass<bool>::SetCapacity(int, bool *);
// gamemd 0x50FB20 DynamicVectorClass<bool>::SetCapacity(int, bool *)
template bool DynamicVectorClass<bool>::SetCapacity(int, bool *);
// gamemd 0x50FAC0 VectorClass<bool>::FindItemIndex(bool const &) const
template int VectorClass<bool>::FindItemIndex(bool const &) const;
// gamemd 0x50FBD0 DynamicVectorClass<bool>::FindItemIndex(bool const &) const
template int DynamicVectorClass<bool>::FindItemIndex(bool const &) const;
// gamemd 0x50FB00 VectorClass<bool>::GetItemIndex(bool const *) const
// gamemd 0x50E730 VectorClass<bool>::GetItemIndex(bool const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<bool>::GetItemIndex(bool const *) const;
// gamemd 0x50E750 VectorClass<bool>::GetItem(int) const
template bool VectorClass<bool>::GetItem(int) const;
// gamemd 0x50E830 DynamicVectorClass<TeamTypeClass const *>::DynamicVectorClass(DynamicVectorClass<TeamTypeClass const *> const &) (as 0x4779E0)
template DynamicVectorClass<TeamTypeClass const *>::DynamicVectorClass(DynamicVectorClass<TeamTypeClass const *> const &);
// gamemd 0x510550 VectorClass<BuildingClass *>::VectorClass(int, BuildingClass * *)
template VectorClass<BuildingClass *>::VectorClass(int, BuildingClass * *);
// gamemd 0x510500 VectorClass<SuperClass *>::VectorClass(int, SuperClass * *)
template VectorClass<SuperClass *>::VectorClass(int, SuperClass * *);
// gamemd 0x510640 VectorClass<TagClass *>::VectorClass(int, TagClass * *)
template VectorClass<TagClass *>::VectorClass(int, TagClass * *);

#include "infantry/infantryclass.h"
#include "scenario/scenarioclass.h"

// gamemd 0x4FF700 HouseClass::AddTracking(TechnoClass*)
void HouseClass::AddTracking(TechnoClass * techno)
{
	techno->CountedAsOwned = true; // +0x3CC
	if (techno->GetTechnoType()->Insignificant || techno->GetTechnoType()->DontScore) { // +0x232, +0xC9F
		return;
	}
	switch (techno->WhatAmI()) {
	case AbstractType::Unit: {
		++OwnedUnits; // +0x2E8
		int const index = techno->GetTechnoType()->GetArrayIndex();
		OwnedUnitTypes.Increment(index);    // +0x5514
		BuiltUnitTypes.IncrementUnitCount(index);   // +0x1338
		if (techno->GetTechnoType()->Naval && techno->GetTechnoType()->Passengers == 0) { // +0xCCE, +0x5E0
			++OwnedNavy; // +0x2EC
		}
		break;
	}
	case AbstractType::Aircraft: {
		++OwnedAircraft; // +0x2F8
		int const index = techno->GetTechnoType()->GetArrayIndex();
		OwnedAircraftTypes.Increment(index);    // +0x553C
		BuiltAircraftTypes.IncrementUnitCount(index);   // +0x328
		break;
	}
	case AbstractType::Building: {
		// The building's own Type field (+0x520), not the slot.
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(techno)->Type;
		if (!techno->IsStrange() // slot 32
			&& (type->UndeploysInto == nullptr || !type->UndeploysInto->ResourceGatherer)) { // +0x408, +0x5EC
			++OwnedBuildings; // +0x2F0
		} else {
			++OwnedUnits; // +0x2E8
		}
		int const index = techno->GetTechnoType()->GetArrayIndex();
		OwnedBuildingTypes.Increment(index);    // +0x5500
		BuiltBuildingTypes.IncrementUnitCount(index);   // +0x1B40
		break;
	}
	case AbstractType::Infantry: {
		int const index = techno->GetTechnoType()->GetArrayIndex();
		if (!techno->CountedAsOwnedSpecial && !techno->Absorbed) { // +0x438, +0x439
			++OwnedInfantry; // +0x2F4
			techno->CountedAsOwnedSpecial = true;
		}
		OwnedInfantryTypes.Increment(index);    // +0x5528
		BuiltInfantryTypes.IncrementUnitCount(index);   // +0xB30
		break;
	}
	default:
		break;
	}
}

// gamemd 0x501A20 HouseClass::RedrawSelectedPowerPlants() (?)
void HouseClass::RedrawSelectedPowerPlants()
{
	// The count is read once (0xA8ECC8); the items each time.
	int const count = ObjectClass::CurrentObjects.Count;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (object == nullptr || object->WhatAmI() != AbstractType::Building) {
			continue;
		}
		BuildingClass * const building = static_cast<BuildingClass *>(object);
		if (building->IsOwnedByCurrentPlayer || building->Type->Power <= 0) { // +0x41A; type +0xEE0
			continue;
		}
		if constexpr (Fixes::Enabled) {
			// FIX HouseRedrawPlantsNoPlayer: the executable reads the
			// player's house (0xA83D4C) unchecked, through null without
			// one (a fault); this passes the building over then.
			if (CurrentPlayer == nullptr) {
				continue;
			}
		}
		if ((building->DisplayProductionTo & (1u << (CurrentPlayer->Type->ArrayIndex & 0x1F))) != 0) { // +0x210
			building->Mark(MarkType::Change); // slot 73
		}
	}
}

// gamemd 0x5018C0 HouseClass::AdjustPowerDrain(int) (?)
void HouseClass::AdjustPowerDrain(int delta)
{
	bool const wasLow = PowerOutput < PowerDrain; // +0x53A4, +0x53A8
	PowerDrain += delta;
	RedrawSelectedPowerPlants();
	bool const isLow = PowerOutput < PowerDrain;
	if (Unsorted::ScenarioInit == 0 && wasLow != isLow) { // 0xA8E7AC
		// The executable asks itself for IConnectionPointContainer
		// (0x7F7CD0), walks its connection points for the one whose
		// interface id is the 16 bytes at 0x7E9550, and calls every sink
		// connected there: slot 4 when the house is now low on power,
		// slot 3 when it no longer is. No connection point exists in this
		// model (see the header), so no sink is ever connected.
	}
}

// gamemd 0x502A80 HouseClass::RegisterGain(TechnoClass*, bool)
void HouseClass::RegisterGain(TechnoClass * techno, bool /*ownerChange*/)
{
	if (techno->GetTechnoType()->ResourceGatherer) { // +0x5EC
		++CountResourceGatherers; // +0x158
	}
	if (techno->GetTechnoType()->ResourceDestination) { // +0x5ED
		++CountResourceDestinations; // +0x15C
	}
	switch (techno->WhatAmI()) {
	case AbstractType::Unit:
		if (!techno->GetTechnoType()->ConsideredAircraft && techno->GetTechnoType()->Spawns == nullptr) { // +0xD96, +0xD58
			TotalOwnedVehicleCost += techno->GetTechnoType()->GetActualCost(this); // +0x160AC
		} else {
			TotalOwnedAircraftCost += techno->GetTechnoType()->GetActualCost(this); // +0x160B0
		}
		// Vehicles count whatever DontScore says.
		ActiveUnitTypes.Increment(techno->GetTechnoType()->GetArrayIndex()); // +0x5564
		break;
	case AbstractType::Aircraft:
		TotalOwnedAircraftCost += techno->GetTechnoType()->GetActualCost(this);
		if (!techno->GetTechnoType()->DontScore) { // +0xC9F
			ActiveAircraftTypes.Increment(techno->GetTechnoType()->GetArrayIndex()); // +0x558C
		}
		break;
	case AbstractType::Building: {
		if (!techno->GetTechnoType()->DontScore) {
			ActiveBuildingTypes.Increment(techno->GetTechnoType()->GetArrayIndex()); // +0x5550
		}
		// The kind is asked a second time, and the pointer tested, before
		// the building's own fields are read.
		if (techno != nullptr && techno->WhatAmI() == AbstractType::Building) {
			BuildingClass * const building = static_cast<BuildingClass *>(techno);
			if (building->Type->WeaponsFactory && !building->Type->Naval) { // +0x16BD, +0xCCE
				++CountWarfactories; // +0x160
			}
			AdjustPowerDrain(building->GetPowerDrain());
			TotalStorage += building->Type->Storage; // +0x310; type +0x800
			StorageClass sum;
			OwnedTiberium.Add(&sum, &techno->Tiberium); // +0x2FC; techno +0x33C
		}
		break;
	}
	case AbstractType::Infantry:
		if (!techno->GetTechnoType()->ConsideredAircraft) {
			TotalOwnedInfantryCost += techno->GetTechnoType()->GetActualCost(this); // +0x160A8
		} else {
			TotalOwnedAircraftCost += techno->GetTechnoType()->GetActualCost(this);
		}
		if (!static_cast<InfantryClass *>(techno)->Technician && !techno->GetTechnoType()->DontScore) { // +0x6D9
			ActiveInfantryTypes.Increment(techno->GetTechnoType()->GetArrayIndex()); // +0x5578
		}
		break;
	default:
		break;
	}
}

// gamemd 0x510ED0 HouseClass::FindByPlayerAt(int)
HouseClass * HouseClass::FindByPlayerAt(int playerAt)
{
	// Eight equality tests in turn, 0x117B to 0x1182.
	if (playerAt < 0x117B || playerAt > 0x1182) {
		return nullptr;
	}
	int const position = playerAt - 0x117B;
	if constexpr (Fixes::Enabled) {
		// FIX HouseByPlayerAtNoScenario: the executable reads the
		// scenario (0xA8B230) unchecked, through null without one (a
		// fault); this answers no house then.
		if (ScenarioClass::Instance == nullptr) {
			return nullptr;
		}
	}
	int const index = ScenarioClass::Instance->GetHouseIndex(position); // 0x68C030
	if (index >= 0 && index < ArrayCount) { // 0xA80238
		return ArrayItems[index]; // 0xA8022C
	}
	return nullptr;
}

#include "side/sideclass.h"

// gamemd 0x501540 HouseClass::CanAlly(HouseClass*)
bool HouseClass::CanAlly(HouseClass const * other) const
{
	if (other != nullptr) {
		if (other == this) {
			return false;
		}
		// IsAlliedWith inlined: the same index, or its bit (five bits of
		// the index) in Allies.
		int const index = other->ArrayIndex; // +0x30
		if (index == ArrayIndex || (index != -1 && (Allies & (1u << (index & 0x1F))) != 0)) { // +0x5788
			return false;
		}
	}
	// The Civilian side's index, then `other`'s country's side (+0xBC),
	// read for a null `other` too (the string at 0x818164).
	int const civilian = SideClass::FindIndex("Civilian");
	bool civil = false;
	if constexpr (Fixes::Enabled) {
		// FIX HouseCanAllyNullHouse: the executable reads a null other's
		// country through null (a fault); this skips the Civilian test for
		// a null house.
		civil = other != nullptr && other->Type->SideIndex == civilian;
	} else {
		civil = other->Type->SideIndex == civilian;
	}
	if (civil && SessionClass::Instance.GameMode != 0) { // 0xA8B238: not the campaign
		return false;
	}
	if (Unsorted::ScenarioInit != 0) { // 0xA8E7AC
		return true;
	}
	if (Defeated) { // +0x1F5
		return false;
	}
	int active = 0;
	int allied = 0;
	for (int i = 0; i < ArrayCount; ++i) { // 0xA80238
		HouseClass const * const house = ArrayItems[i];
		if (!house->Defeated && !house->Type->MultiplayPassive) { // country +0x1A6
			++active;
			int const index = house->ArrayIndex;
			if (house == this || index == ArrayIndex || (index != -1 && (Allies & (1u << (index & 0x1F))) != 0)) {
				++allied;
			}
		}
	}
	return active != allied + 1;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AngerStruct: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x510130 VectorClass<AngerStruct>::~VectorClass() (deleting)
// gamemd 0x510180 DynamicVectorClass<AngerStruct>::~DynamicVectorClass() (deleting)
template VectorClass<AngerStruct>::~VectorClass();
// gamemd 0x50F050 VectorClass<AngerStruct>::GetItemIndex(AngerStruct const *) const
// gamemd 0x50E590 VectorClass<AngerStruct>::GetItemIndex(AngerStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AngerStruct>::GetItemIndex(AngerStruct const *) const;

// The vector functions the executable holds for HouseClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFFD0 VectorClass<HouseClass *>::~VectorClass() (deleting)
// gamemd 0x4F0020 DynamicVectorClass<HouseClass *>::~DynamicVectorClass() (deleting)
template VectorClass<HouseClass *>::~VectorClass();
// gamemd 0x4EBBE0 VectorClass<HouseClass *>::operator==(VectorClass<HouseClass *> const &) const
template bool VectorClass<HouseClass *>::operator==(VectorClass<HouseClass *> const &) const;
// gamemd 0x4EBC20 VectorClass<HouseClass *>::SetCapacity(int, HouseClass * *)
template bool VectorClass<HouseClass *>::SetCapacity(int, HouseClass * *);
// gamemd 0x4EBD60 DynamicVectorClass<HouseClass *>::SetCapacity(int, HouseClass * *)
template bool DynamicVectorClass<HouseClass *>::SetCapacity(int, HouseClass * *);
// gamemd 0x4EBCD0 VectorClass<HouseClass *>::Clear()
template void VectorClass<HouseClass *>::Clear();
// gamemd 0x4E8900 DynamicVectorClass<HouseClass *>::Clear()
template void DynamicVectorClass<HouseClass *>::Clear();
// gamemd 0x4EBD00 VectorClass<HouseClass *>::FindItemIndex(HouseClass * const &) const
template int VectorClass<HouseClass *>::FindItemIndex(HouseClass * const &) const;
// gamemd 0x4EBE10 DynamicVectorClass<HouseClass *>::FindItemIndex(HouseClass * const &) const
template int DynamicVectorClass<HouseClass *>::FindItemIndex(HouseClass * const &) const;
// gamemd 0x4EBD40 VectorClass<HouseClass *>::GetItemIndex(HouseClass * const *) const
// gamemd 0x4E8930 VectorClass<HouseClass *>::GetItemIndex(HouseClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<HouseClass *>::GetItemIndex(HouseClass * const *) const;
// gamemd 0x4E8950 VectorClass<HouseClass *>::GetItem(int) const
template HouseClass * VectorClass<HouseClass *>::GetItem(int) const;

// The vector functions the executable holds for HouseClass::BuildChoiceClass
// *: each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x510270 VectorClass<HouseClass::BuildChoiceClass *>::~VectorClass() (deleting)
// gamemd 0x5102C0 DynamicVectorClass<HouseClass::BuildChoiceClass *>::~DynamicVectorClass() (deleting)
template VectorClass<HouseClass::BuildChoiceClass *>::~VectorClass();
// gamemd 0x50F4E0 VectorClass<HouseClass::BuildChoiceClass *>::operator==(VectorClass<HouseClass::BuildChoiceClass *> const &) const
template bool VectorClass<HouseClass::BuildChoiceClass *>::operator==(VectorClass<HouseClass::BuildChoiceClass *> const &) const;
// gamemd 0x50F600 VectorClass<HouseClass::BuildChoiceClass *>::FindItemIndex(HouseClass::BuildChoiceClass * const &) const
template int VectorClass<HouseClass::BuildChoiceClass *>::FindItemIndex(HouseClass::BuildChoiceClass * const &) const;
// gamemd 0x50F640 VectorClass<HouseClass::BuildChoiceClass *>::GetItemIndex(HouseClass::BuildChoiceClass * const *) const
// gamemd 0x50E670 VectorClass<HouseClass::BuildChoiceClass *>::GetItemIndex(HouseClass::BuildChoiceClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<HouseClass::BuildChoiceClass *>::GetItemIndex(HouseClass::BuildChoiceClass * const *) const;
// gamemd 0x50E690 VectorClass<HouseClass::BuildChoiceClass *>::GetItem(int) const
template HouseClass::BuildChoiceClass * VectorClass<HouseClass::BuildChoiceClass *>::GetItem(int) const;

// The vector functions the executable holds for ScoutStruct: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5101D0 VectorClass<ScoutStruct>::~VectorClass() (deleting)
// gamemd 0x510220 DynamicVectorClass<ScoutStruct>::~DynamicVectorClass() (deleting)
template VectorClass<ScoutStruct>::~VectorClass();
// gamemd 0x50F380 VectorClass<ScoutStruct>::GetItemIndex(ScoutStruct const *) const
// gamemd 0x50E600 VectorClass<ScoutStruct>::GetItemIndex(ScoutStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ScoutStruct>::GetItemIndex(ScoutStruct const *) const;

// The vector functions the executable holds for StartingTechnoStruct *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x510090 VectorClass<StartingTechnoStruct *>::~VectorClass() (deleting)
// gamemd 0x5100E0 DynamicVectorClass<StartingTechnoStruct *>::~DynamicVectorClass() (deleting)
template VectorClass<StartingTechnoStruct *>::~VectorClass();
// gamemd 0x50EC20 VectorClass<StartingTechnoStruct *>::operator==(VectorClass<StartingTechnoStruct *> const &) const
template bool VectorClass<StartingTechnoStruct *>::operator==(VectorClass<StartingTechnoStruct *> const &) const;
// gamemd 0x50ED40 VectorClass<StartingTechnoStruct *>::FindItemIndex(StartingTechnoStruct * const &) const
template int VectorClass<StartingTechnoStruct *>::FindItemIndex(StartingTechnoStruct * const &) const;
// gamemd 0x50ED80 VectorClass<StartingTechnoStruct *>::GetItemIndex(StartingTechnoStruct * const *) const
// gamemd 0x50E530 VectorClass<StartingTechnoStruct *>::GetItemIndex(StartingTechnoStruct * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<StartingTechnoStruct *>::GetItemIndex(StartingTechnoStruct * const *) const;
// gamemd 0x50E550 VectorClass<StartingTechnoStruct *>::GetItem(int) const
template StartingTechnoStruct * VectorClass<StartingTechnoStruct *>::GetItem(int) const;

#include "audio/vocclass.h"
#include "temporal/temporalclass.h"

// gamemd 0x50C8C0 HouseClass::Cheer()
void HouseClass::Cheer()
{
	int const count = TechnoClass::Array.Count; // 0xA8EC88, read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno != nullptr && techno->Owner == this) { // +0x21C
			techno->Cheer(false); // slot 226
		}
	}
	VocClass::PlayGlobal(RulesClass::Instance->CheerSound, 0x2000, 1.0f, nullptr); // rules +0x1C8; 0x750920
}

namespace {

// What the three DestroyAll functions share; `wanted` picks the objects.
template<class Wanted>
void DestroyOwned(HouseClass * house, Wanted wanted)
{
	TechnoClass * last = nullptr;
	int i = 0;
	while (i < TechnoClass::Array.Count) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->GetOriginalOwner() == house && wanted(techno) && techno != last) { // 0x70F820
			int damage = techno->Health; // +0x6C
			if (techno->TemporalTargetingMe != nullptr) { // +0x278
				techno->TemporalTargetingMe->JustLetGo(); // 0x71AD40
			}
			techno->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91; rules +0xFA8
			last = techno;
		} else {
			++i;
		}
	}
}

} // namespace

// gamemd 0x4FC790 HouseClass::DestroyAllBuildings()
void HouseClass::DestroyAllBuildings()
{
	DestroyOwned(this, [](TechnoClass * techno) {
		return techno->WhatAmI() == AbstractType::Building && !techno->InLimbo; // +0x81
	});
}

// gamemd 0x4FC820 HouseClass::DestroyAllNonBuildingsNonNaval()
void HouseClass::DestroyAllNonBuildingsNonNaval()
{
	DestroyOwned(this, [](TechnoClass * techno) {
		return techno->WhatAmI() != AbstractType::Building && !techno->InLimbo
			&& !techno->GetTechnoType()->Naval; // slot 33; +0xCCE
	});
}

// gamemd 0x4FC8D0 HouseClass::DestroyAllNonBuildingsNaval()
void HouseClass::DestroyAllNonBuildingsNaval()
{
	DestroyOwned(this, [](TechnoClass * techno) {
		return techno->WhatAmI() != AbstractType::Building && !techno->InLimbo
			&& techno->GetTechnoType()->Naval;
	});
}

// gamemd 0x50D320 HouseClass::RespawnStartingBuildings()
void HouseClass::RespawnStartingBuildings()
{
	for (int i = StartingUnits.Count - 1; i >= 0; --i) { // +0x17C
		StartingTechnoStruct * const entry = StartingUnits.Items[i]; // +0x170
		TechnoTypeClass * const type = entry->Unit;
		if (type->WhatAmI() != AbstractType::BuildingType) { // 7
			continue;
		}
		BuildingClass * const standing = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(entry->Cell)->GetBuilding()); // 0x47C520
		if (standing != nullptr && standing->Type == type && standing->Owner == this) { // +0x520, +0x21C
			// The one that stands is healed by its full strength.
			int damage = -standing->Type->Strength; // +0xA0
			standing->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, false, false, nullptr); // slot 91
			continue;
		}
		ObjectClass * const made = type->CreateObject(this); // type slot 35
		BuildingClass * const building = made != nullptr && made->WhatAmI() == AbstractType::Building
			? static_cast<BuildingClass *>(made) : nullptr;
		CoordStruct where;
		MapClass::Instance.GetCellAt(entry->Cell)->GetCoords(&where); // slot 18
		if constexpr (Fixes::Enabled) {
			// FIX HouseRespawnBuildingNone: the executable calls through
			// the null pointer when nothing (or something that is no
			// building) was made (a fault); this skips the entry then.
			if (building == nullptr) {
				continue;
			}
		}
		if (!building->ForceCreate(where, 0)) { // slot 292
			building->UnInit(); // slot 62
		}
	}
}

#include "sidebar/sidebarclass.h"

// gamemd 0x50AF10 HouseClass::UpdateSuperWeaponsUnavailable() (?)
// (from the disassembly; the pseudocode loses the arguments of the
// sidebar calls)
void HouseClass::UpdateSuperWeaponsUnavailable()
{
	if (!Game::IsActive) { // 0xA8E9A0
		return;
	}
	bool const isPlayer = HouseClass::CurrentPlayer == this; // 0xA83D4C
	for (int index = 0; index < Supers.Count; ++index) { // +0x264
		SuperClass * const super = Supers.Items[index]; // +0x258
		if (!super->IsPresent) { // +0x6D
			continue;
		}
		// A weapon that may be held and is not a present one-time one;
		// any present weapon of a defeated house.
		bool const holdable = super->CanHold && (!super->IsOneTime || !super->IsPresent); // +0x60, +0x6E
		if (!holdable && !Defeated) { // +0x1F5
			continue;
		}
		bool powered = false;
		bool available = false;
		if (!Defeated) {
			for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50
				BuildingClass * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
				if (building->InLimbo || !building->IsAlive) { // +0x81, +0x90
					// LIBRARY Delta3 LimboDelivery (Phobos 0.3): a delivered
					// building counts.
					if (!(Library::Points && Library::Delta3::Limbo_Delivered(building))) {
						continue;
					}
				}
				// The owner's id first, then this house's (the interface slot
				// at +0x04, +0x10).
				int const ownerId = building->Owner->Fetch_ID(); // +0x21C
				if (ownerId != Fetch_ID()) {
					continue;
				}
				for (BuildingTypeClass const * const upgrade : building->Upgrades) { // +0x5EC
					if (upgrade != nullptr && (upgrade->SuperWeapon == index || upgrade->SuperWeapon2 == index)) { // +0x16F0, +0x16F4
						available = true;
						if (!powered) {
							// LIBRARY Beta6 (NPSE 2.0): unpowered while EMPed (both).
							powered = Library::Points ? Library::Beta4::Super_Powered(building) : building->HasPower; // +0x660
						}
					}
				}
				if (building->FirstActiveSWIdx() == index || building->SecondActiveSWIdx() == index) { // 0x457630, 0x457690
					available = true;
					if (powered) {
						break;
					}
					powered = Library::Points ? Library::Beta4::Super_Powered(building) : building->HasPower;
				}
				if (powered && available) {
					break;
				}
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9): SuperWeapons= lists, an upgrade's
			// AuxBuilding= and the SW.* availability keys.
			if (!Defeated) {
				available = Library::Gamma7::Super_Given(this, index, available, &powered);
			}
		}
		SuperWeaponTypeClass * const type = Supers.Items[index]->Type; // +0x28
		// LIBRARY Gamma6 (Ares 0.8): campaigns keep their super weapons.
		if (type->DisableableFromShell && !(Library::Points ? Library::Gamma6::Super_Weapons_Allowed() : Unsorted::SWAllowed)) { // +0xE7; 0xA8B263
			available = false;
		}
		int const output = PowerOutput; // +0x53A4
		int const drain = PowerDrain;   // +0x53A8
		if (output < drain && drain != 0
			&& (output == 0 || FPU::Chop_Divide(static_cast<double>(output), static_cast<double>(drain)) < 1.0)) { // 0x7E1718
			powered = false;
		}
		int const tab = SidebarClass::GetObjectTabIdx(AbstractType::Super, type->GetArrayIndex(), 0); // slot 16; 0x6ABC60
		bool changed;
		if (available && !Defeated) {
			if (!powered) {
				changed = Supers.Items[index]->IsPowered() && Supers.Items[index]->SetOnHold(true); // 0x6CC2A0, 0x6CB4D0
			} else {
				changed = Supers.Items[index]->SetOnHold(false);
			}
		} else {
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 SW.VirtualCharge= (Ares 3.0): the charge
				// goes on.
				Library::Gamma12::Losing(Supers.Items[index]);
			}
			changed = Supers.Items[index]->Lose() && HouseClass::CurrentPlayer != nullptr; // 0x6CB7B0
		}
		if (!changed) {
			continue;
		}
		if (isPlayer) {
			if (Unsorted::CurrentSWType == index) { // 0x8809A0
				Unsorted::CurrentSWType = -1;
			}
			TabClass::Instance.RepaintSidebar(tab); // 0x87F7E8; 0x6A60A0
		}
		RecheckTechTree = true; // +0x1FC
	}
}
