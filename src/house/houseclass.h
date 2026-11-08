#pragma once

#include "abstract/abstractclass.h"
#include "runtime/storageclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "session/sessionclass.h"

class FactoryClass;
class HouseClass;
class HouseTypeClass;
class ObjectClass;
class TechnoTypeClass;

// One entry of HouseClass::AngerNodes (YRpp AngerStruct): how much a house
// resents another.
struct AngerStruct
{
	HouseClass * House;  // +0x00
	int AngerLevel;      // +0x04
};

// Equality for DynamicVectorClass<AngerStruct>::FindItemIndex (YRpp defines
// it as a member); both fields must match.
inline bool operator==(AngerStruct const & left, AngerStruct const & right)
{
	return left.House == right.House && left.AngerLevel == right.AngerLevel;
}

// A player (YRpp HouseClass): an AbstractClass (0x24 bytes) followed by the
// house state. Only the fields the converted functions touch are declared,
// with their original offsets. The vtable (0x7EA8A0) has AbstractClass's
// 24 slots; the kind and the array index are written from it (MERGE: the
// other slots).
class HouseClass : public AbstractClass
{
public:
	// 0x50E360: mov eax, 0xD.
	AbstractType WhatAmI() const override { return AbstractType::House; }

	// Slot 16 (+0x40). 0x50E370 is vtable-only: mov eax, [ecx+0x30].
	int GetArrayIndex() const override { return ArrayIndex; }

	int ArrayIndex = -1;                 // +0x30   index in HouseClass::Array
	HouseTypeClass * Type = nullptr;     // +0x34
	int InfantrySelfHeal = 0;            // +0x164  hospitals owned (steps of self-healing)
	int UnitsSelfHeal = 0;               // +0x168  the same for vehicles
	int AIDifficulty = 0;                // +0x184  YRpp AIDifficulty: 0 hard, 1 normal, 2 easy
	double FirepowerMultiplier = 1.0;    // +0x188
	double GroundspeedMultiplier = 1.0;  // +0x190
	double AirspeedMultiplier = 1.0;     // +0x198
	double ArmorMultiplier = 1.0;        // +0x1A0
	double ROFMultiplier = 1.0;          // +0x1A8
	double CostMultiplier = 1.0;         // +0x1B0
	double BuildTimeMultiplier = 1.0;    // +0x1B8
	double RepairDelay = 0.0;            // +0x1C0
	double BuildDelay = 0.0;             // +0x1C8
	bool IsHumanPlayer = false;          // +0x1EC  controlled by a human (any computer)
	bool IsInPlayerControl = false;      // +0x1ED  controlled by the player at this computer
	bool Defeated = false;               // +0x1F5
	bool HasThreatNode = false;          // +0x1FB
	CDTimerClass PowerBlackoutTimer;     // +0x2A4
	CDTimerClass RadarBlackoutTimer;     // +0x2B0
	int PoweredUnitCenters = 0;          // +0x2D8
	int Balance = 0;                     // +0x30C  credits
	StorageClass OwnedWeed{};            // +0x314
	int PowerOutput = 0;                 // +0x53A4
	int PowerDrain = 0;                  // +0x53A8
	FactoryClass * Primary_ForAircraft = nullptr;   // +0x53AC
	FactoryClass * Primary_ForInfantry = nullptr;   // +0x53B0
	FactoryClass * Primary_ForVehicles = nullptr;   // +0x53B4
	FactoryClass * Primary_ForShips = nullptr;      // +0x53B8
	FactoryClass * Primary_ForBuildings = nullptr;  // +0x53BC
	FactoryClass * Primary_ForDefenses = nullptr;   // +0x53CC
	int PointTotal = 0;                  // +0x54E8  (?) the running score; the offset is GiveTiberium's, the name YRpp's for it
	int EnemyHouseIndex = -1;            // +0x5600
	DynamicVectorClass<AngerStruct> AngerNodes;  // +0x5604
	bool RecheckPower = false;           // +0x5778
	bool RecheckRadar = false;           // +0x5779
	unsigned Allies = 0;                 // +0x5788 one bit per house ArrayIndex (YRpp IndexBitfield)
	CDTimerClass TeamDelayTimer;         // +0x5798
	// The threat the AI estimates per 4x4 block of cells; GetThreatPosed
	// reads [y / 4 + 1][x / 4 + 1] (the executable folds the +1s into the
	// offset, 0x59F0).
	unsigned ThreatPosedEstimates[130][130] = {}; // +0x57E4
	char PlainName[21] = {};             // +0x15FF4
	WideChar UIName[21] = {};            // +0x1602A the display name (the UIName= string, or the country's)

	// The house of the player at this computer.
	static HouseClass * CurrentPlayer; // 0xA83D4C

	// All houses: Items and Count of the DynamicVectorClass<HouseClass*>
	// HouseClass::Array at 0xA80228 (MERGE when the vector exists).
	static HouseClass ** ArrayItems; // 0xA8022C
	static int ArrayCount;           // 0xA80238

	// Whether the player at this computer may give this house orders.
	bool IsControlledByCurrentPlayer() const;

	// Whether any human controls this house.
	bool IsControlledByHuman() const;

	// Allied with the house, or with the house owning the object, or with
	// the house of that ArrayIndex. A house is allied with itself.
	bool IsAlliedWith(HouseClass const * house) const;
	bool IsAlliedWith(ObjectClass const * object) const;
	bool IsAlliedWith(int houseIndex) const;

	// Adds to Balance (a negative amount takes).
	void GiveMoney(int amount);

	// Credits `amount` ore of a type: Balance grows by amount * the type's
	// Value * the country's IncomeMult, the score by amount * 5, both
	// truncated. Returns `amount`.
	float GiveTiberium(float amount, int tiberiumIndex);

	// Output over drain, as the x87 divides it: 1 when the output covers
	// the drain (or there is no drain), 0 without output.
	double GetPowerPercentage() const;

	// Whether this house may take the object over (YRpp: TechnoClass *;
	// only ObjectClass members are read): it is an object with an owner
	// this house is allied with.
	bool CanOverpower(ObjectClass const * techno) const;

	// Sets AIDifficulty and the multipliers from the matching
	// [Easy]/[Normal]/[Difficult] biases (times GameSpeedBias for the
	// speeds and build time; times the country's own multipliers outside
	// the campaign) and restarts TeamDelayTimer with AIHateDelays plus 175
	// frames per ArrayIndex. Returns the previous difficulty.
	int AssignHandicap(int difficulty);

	// The primary factory for a kind of object (AbstractType of the object
	// or its type): Unit / UnitType pick vehicles or, with `naval`, ships;
	// Building / BuildingType pick defenses for BuildCat 5 (Combat), else
	// buildings; Aircraft and Infantry their own; anything else null.
	FactoryClass * GetPrimaryFactory(AbstractType type, bool naval, int buildCat) const;
	void SetPrimaryFactory(FactoryClass * factory, AbstractType type, bool naval, int buildCat);

	// The index of the house whose PlainName is `name` (case-sensitive),
	// or -1.
	static int FindIndexByName(char const * name);

	// Adds `scoreAdd` to the anger at `house` and picks the angriest node
	// whose house is alive and not an ally as EnemyHouseIndex (-1 when
	// there is none).
	void UpdateAngerNodes(int scoreAdd, HouseClass * house);

	// Starts the power / radar blackout timer for `duration` frames and
	// flags the house for a recheck.
	void CreatePowerOutage(int duration);
	void CreateRadarOutage(int duration);

	// Sets HasThreatNode.
	void AcquiredThreatNode();

	// Self-heal per hospital / repair depot times the rules' amount.
	int GetInfSelfHealStep() const;
	int GetUnitSelfHealStep() const;

	// Whether a powered-unit center exists (the type argument is not read).
	bool GainedPoweredCenter(TechnoTypeClass * type) const;

	// Weed held over [General] WeedCapacity; 0 when nothing is held.
	double GetWeedStoragePercentage() const;

	// Always false in this build.
	bool IonSensitivesShouldBeOffline() const;

	// The house index of a "<Player @ A>" .. "<Player @ H>" name (4475 ..
	// 4482), or -1.
	static int GetPlayerAtFromString(char const * name);

	// The first house whose country has the given ArrayIndex, or null.
	static HouseClass * FindByCountryIndex(int countryIndex);

	// Whether a house index names one of the eight multiplayer slots
	// (YRpp PlayerAtA .. PlayerAtH, 4475 .. 4482).
	static bool Index_IsMP(int index);

	// The country's armor multiplier for a kind of type: infantry, vehicles,
	// aircraft, or buildings (defenses, BuildCat Combat, have their own);
	// 1 for anything else. A float field widened as the x87 does.
	double GetArmorMultiplier(TechnoTypeClass const * type) const;
};
