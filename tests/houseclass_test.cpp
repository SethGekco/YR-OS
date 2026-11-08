// VERIFIES 0x50B6F0 (HouseClass::IsControlledByCurrentPlayer),
// VERIFIES 0x50B730 (HouseClass::IsControlledByHuman), VERIFIES 0x4F9A50 and
// VERIFIES 0x4F9A90 (HouseClass::IsAlliedWith), VERIFIES 0x502D30
// (HouseClass::FindByCountryIndex) and VERIFIES 0x510F60
// (HouseClass::Index_IsMP). Expected values worked out by hand from the
// pseudocode. The session game mode and the house array are set by the test.
// Also, one pin per line:
// VERIFIES 0x4F9A10 (IsAlliedWith(int))
// VERIFIES 0x4F9950 (GiveMoney) and VERIFIES 0x4F9610 (GiveTiberium)
// VERIFIES 0x4FCE30 (GetPowerPercentage)
// VERIFIES 0x4F9AF0 (CanOverpower)
// VERIFIES 0x4F6EC0 (AssignHandicap)
// VERIFIES 0x500510 (GetPrimaryFactory) and VERIFIES 0x500850 (SetPrimaryFactory)
// VERIFIES 0x50C170 (FindIndexByName)
// VERIFIES 0x504790 (UpdateAngerNodes)
// VERIFIES 0x50BC90 (CreatePowerOutage) and VERIFIES 0x50BCD0 (CreateRadarOutage)
// VERIFIES 0x509130 (AcquiredThreatNode)
// VERIFIES 0x50D9E0 (GetInfSelfHealStep) and VERIFIES 0x50D9F0 (GetUnitSelfHealStep)
// VERIFIES 0x50E1B0 (GainedPoweredCenter)
// VERIFIES 0x4F9750 (GetWeedStoragePercentage)
// VERIFIES 0x53A130 (IonSensitivesShouldBeOffline)
// VERIFIES 0x510FB0 (GetPlayerAtFromString)
// VERIFIES 0x5117D0 (HouseTypeClass::FindIndexOfName)
// Every multiplier and amount is exactly representable, so the x87's
// truncation cannot show.
#include "house/houseclass.h"
#include "fakes.h"

#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class OwnedObject : public FakeObject
{
public:
	explicit OwnedObject(HouseClass * owner) : Owner(owner) {}
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	HouseClass * GetOwningHouse() const override { return Owner; }
	ObjectTypeClass * GetType() const override { return nullptr; }
	HouseClass * Owner;
};

} // namespace

int main()
{
	HouseClass a;
	HouseClass b;
	HouseClass c;
	a.ArrayIndex = 0;
	b.ArrayIndex = 1;
	c.ArrayIndex = -1;
	a.Allies = 1u << 1;

	// IsAlliedWith(HouseClass const *)
	Check("allied by bit", a.IsAlliedWith(&b));
	Check("alliance is one way", !b.IsAlliedWith(&a));
	Check("allied with itself", a.IsAlliedWith(&a));
	Check("not allied with null", !a.IsAlliedWith(static_cast<HouseClass const *>(nullptr)));
	Check("index -1 is never allied", !a.IsAlliedWith(&c));
	Check("index -1 still allied with itself", c.IsAlliedWith(&c));
	HouseClass sameIndex;
	sameIndex.ArrayIndex = 0;
	Check("same index counts as the same house", a.IsAlliedWith(&sameIndex));
	HouseClass high;
	high.ArrayIndex = 33;
	Check("quirk: index 33 tests bit 1", a.IsAlliedWith(&high));
	high.ArrayIndex = 34;
	Check("quirk: index 34 tests bit 2", !a.IsAlliedWith(&high));

	// IsAlliedWith(ObjectClass const *)
	OwnedObject ofB(&b);
	OwnedObject ofA(&a);
	OwnedObject ownerless(nullptr);
	Check("allied with an ally's object", a.IsAlliedWith(&ofB));
	Check("allied with own object", a.IsAlliedWith(&ofA));
	Check("not allied with an enemy's object", !b.IsAlliedWith(&ofA));
	Check("object without owner", !a.IsAlliedWith(&ownerless));
	Check("null object", !a.IsAlliedWith(static_cast<ObjectClass const *>(nullptr)));

	// IsControlledByCurrentPlayer / IsControlledByHuman
	HouseClass human;
	human.IsHumanPlayer = true;
	HouseClass controlled;
	controlled.IsInPlayerControl = true;
	HouseClass ai;

	SessionClass::Instance.GameMode = 0; // campaign
	HouseClass::CurrentPlayer = &ai;
	Check("campaign: human player is controlled", human.IsControlledByCurrentPlayer());
	Check("campaign: in player control is controlled", controlled.IsControlledByCurrentPlayer());
	Check("campaign: ai is not, even as CurrentPlayer", !ai.IsControlledByCurrentPlayer());
	Check("campaign: human", human.IsControlledByHuman());
	Check("campaign: in player control counts as human", controlled.IsControlledByHuman());
	Check("campaign: ai is not human", !ai.IsControlledByHuman());

	SessionClass::Instance.GameMode = 1; // anything but campaign
	HouseClass::CurrentPlayer = &ai;
	Check("multiplayer: only CurrentPlayer is controlled", ai.IsControlledByCurrentPlayer());
	Check("multiplayer: a human house elsewhere is not", !human.IsControlledByCurrentPlayer());
	Check("multiplayer: human flag", human.IsControlledByHuman());
	Check("multiplayer: player control alone is not human", !controlled.IsControlledByHuman());
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 0;

	// FindByCountryIndex
	HouseTypeClass countryA;
	HouseTypeClass countryB;
	countryA.ArrayIndex = 5;
	countryB.ArrayIndex = 7;
	a.Type = &countryA;
	b.Type = &countryB;
	HouseClass * houses[] = {&a, &b};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	Check("find country 7", HouseClass::FindByCountryIndex(7) == &b);
	Check("find country 5", HouseClass::FindByCountryIndex(5) == &a);
	Check("find missing country", HouseClass::FindByCountryIndex(9) == nullptr);
	HouseClass::ArrayCount = 0;
	Check("find in empty array", HouseClass::FindByCountryIndex(5) == nullptr);
	HouseClass::ArrayItems = nullptr;

	// Index_IsMP
	Check("below PlayerAtA", !HouseClass::Index_IsMP(4474));
	Check("PlayerAtA", HouseClass::Index_IsMP(4475));
	Check("PlayerAtH", HouseClass::Index_IsMP(4482));
	Check("above PlayerAtH", !HouseClass::Index_IsMP(4483));
	Check("ordinary index", !HouseClass::Index_IsMP(0));

	// IsAlliedWith(int)
	Check("allied by index", a.IsAlliedWith(1) && a.IsAlliedWith(0) && !a.IsAlliedWith(2) && !a.IsAlliedWith(-1));
	Check("allied by index quirk: 33 tests bit 1", a.IsAlliedWith(33));

	// Money.
	a.Balance = 100;
	a.GiveMoney(50);
	a.GiveMoney(-30);
	Check("give money", a.Balance == 120);

	// Power.
	a.PowerOutput = 50;
	a.PowerDrain = 200;
	Check("power quarter", a.GetPowerPercentage() == 0.25);
	a.PowerOutput = 0;
	Check("power none", a.GetPowerPercentage() == 0.0);
	a.PowerOutput = 300;
	Check("power surplus", a.GetPowerPercentage() == 1.0);
	a.PowerDrain = 0;
	Check("power no drain", a.GetPowerPercentage() == 1.0);
	a.PowerOutput = 0;
	Check("power nothing at all", a.GetPowerPercentage() == 1.0);

	// CanOverpower: an object (flag) with an allied owner.
	ofB.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Object);
	ofA.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Object);
	ownerless.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Object);
	Check("overpower an ally's object", a.CanOverpower(&ofB));
	Check("overpower own object", a.CanOverpower(&ofA));
	Check("cannot overpower an enemy's", !b.CanOverpower(&ofA));
	Check("cannot overpower without owner", !a.CanOverpower(&ownerless) && !a.CanOverpower(nullptr));
	ofB.AbstractFlags = 0;
	Check("cannot overpower a non-object", !a.CanOverpower(&ofB));

	// Primary factories by kind.
	FactoryClass vehicles;
	FactoryClass ships;
	FactoryClass aircraft;
	FactoryClass infantry;
	FactoryClass buildings;
	FactoryClass defenses;
	a.SetPrimaryFactory(&vehicles, AbstractType::Unit, false, 0);
	a.SetPrimaryFactory(&ships, static_cast<AbstractType>(0x28), true, 0);
	a.SetPrimaryFactory(&aircraft, AbstractType::Aircraft, false, 0);
	a.SetPrimaryFactory(&infantry, static_cast<AbstractType>(0x10), false, 0);
	a.SetPrimaryFactory(&buildings, AbstractType::Building, false, 1);
	a.SetPrimaryFactory(&defenses, AbstractType::BuildingType, false, 5);
	a.SetPrimaryFactory(&defenses, AbstractType::Cell, false, 0);
	Check("primary vehicles", a.GetPrimaryFactory(AbstractType::Unit, false, 0) == &vehicles
		&& a.GetPrimaryFactory(static_cast<AbstractType>(0x28), false, 5) == &vehicles);
	Check("primary ships", a.GetPrimaryFactory(AbstractType::Unit, true, 0) == &ships);
	Check("primary aircraft", a.GetPrimaryFactory(AbstractType::Aircraft, true, 0) == &aircraft
		&& a.GetPrimaryFactory(static_cast<AbstractType>(3), false, 0) == &aircraft);
	Check("primary infantry", a.GetPrimaryFactory(AbstractType::Infantry, false, 0) == &infantry);
	Check("primary buildings", a.GetPrimaryFactory(AbstractType::Building, false, 0) == &buildings
		&& a.GetPrimaryFactory(AbstractType::BuildingType, true, 4) == &buildings);
	Check("primary defenses", a.GetPrimaryFactory(AbstractType::Building, false, 5) == &defenses);
	Check("primary of another kind", a.GetPrimaryFactory(AbstractType::Cell, false, 0) == nullptr);

	// FindIndexByName: PlainName, case-sensitive.
	std::strcpy(a.PlainName, "Alpha");
	std::strcpy(b.PlainName, "Bravo");
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	Check("find by name", HouseClass::FindIndexByName("Bravo") == 1 && HouseClass::FindIndexByName("Alpha") == 0);
	Check("find by name is case-sensitive", HouseClass::FindIndexByName("alpha") == -1);
	Check("find by name missing", HouseClass::FindIndexByName("Charlie") == -1);

	// GetPlayerAtFromString.
	Check("player at A", HouseClass::GetPlayerAtFromString("<Player @ A>") == 4475);
	Check("player at D", HouseClass::GetPlayerAtFromString("<Player @ D>") == 4478);
	Check("player at H", HouseClass::GetPlayerAtFromString("<Player @ H>") == 4482);
	Check("player at: other", HouseClass::GetPlayerAtFromString("Alpha") == -1 && HouseClass::GetPlayerAtFromString("<player @ a>") == -1);

	// Anger nodes: the angriest living non-ally becomes the enemy.
	c.ArrayIndex = 2;
	AngerStruct nodes[2] = {{&b, 5}, {&c, 2}};
	a.AngerNodes.Items = nodes;
	a.AngerNodes.Count = 2;
	a.Allies = 0;
	a.UpdateAngerNodes(10, &c);
	Check("anger added", nodes[1].AngerLevel == 12 && nodes[0].AngerLevel == 5);
	Check("angriest is the enemy", a.EnemyHouseIndex == 2);
	a.UpdateAngerNodes(10, &b);
	Check("anger ties: the first wins", nodes[0].AngerLevel == 15 && a.EnemyHouseIndex == 1);
	b.Defeated = true;
	a.UpdateAngerNodes(0, nullptr);
	Check("a defeated house is skipped", a.EnemyHouseIndex == 2);
	a.Allies = 1u << 2;
	a.UpdateAngerNodes(0, nullptr);
	Check("allies are skipped", a.EnemyHouseIndex == -1);
	a.Allies = 1u << 1;
	b.Defeated = false;
	a.AngerNodes.Count = 0;
	a.UpdateAngerNodes(0, nullptr);
	Check("no nodes: no enemy", a.EnemyHouseIndex == -1);
	a.AngerNodes.Items = nullptr;

	// Outages and flags.
	Unsorted::CurrentFrame = 1234;
	a.CreatePowerOutage(90);
	a.CreateRadarOutage(45);
	Check("power outage", a.RecheckPower && a.PowerBlackoutTimer.StartTime == 1234 && a.PowerBlackoutTimer.TimeLeft == 90);
	Check("radar outage", a.RecheckRadar && a.RadarBlackoutTimer.StartTime == 1234 && a.RadarBlackoutTimer.TimeLeft == 45);
	Unsorted::CurrentFrame = 0;
	a.AcquiredThreatNode();
	Check("threat node", a.HasThreatNode);
	Check("powered center", !a.GainedPoweredCenter(nullptr));
	a.PoweredUnitCenters = 1;
	Check("powered center gained", a.GainedPoweredCenter(nullptr));
	Check("ion sensitives stay on", !a.IonSensitivesShouldBeOffline());

	// Rules-driven amounts.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.SelfHealInfantryAmount = 20;
	rules.SelfHealUnitAmount = 5;
	a.InfantrySelfHeal = 3;
	a.UnitsSelfHeal = 2;
	Check("self heal steps", a.GetInfSelfHealStep() == 60 && a.GetUnitSelfHealStep() == 10);
	rules.WeedCapacity = 400;
	Check("weed: none", a.GetWeedStoragePercentage() == 0.0);
	a.OwnedWeed.AddAmount(100.0f, 0);
	Check("weed: a quarter", a.GetWeedStoragePercentage() == 0.25);

	// GiveTiberium: Value * IncomeMult * amount to the balance, 5 * amount
	// to the score.
	TiberiumClass ore;
	ore.Value = 25;
	TiberiumClass * ores[1] = {&ore};
	TiberiumClass::ArrayItems = ores;
	countryA.IncomeMult = 1.0f;
	a.Type = &countryA;
	a.Balance = 0;
	a.PointTotal = 0;
	Check("give tiberium returns the amount", a.GiveTiberium(10.0f, 0) == 10.0f);
	Check("give tiberium credits", a.Balance == 250 && a.PointTotal == 50);
	countryA.IncomeMult = 1.5f;
	a.GiveTiberium(4.0f, 0);
	Check("give tiberium with income multiplier", a.Balance == 400 && a.PointTotal == 70);
	TiberiumClass::ArrayItems = nullptr;

	// AssignHandicap: biases of the difficulty, times GameSpeedBias for the
	// speeds and build time, times the country outside the campaign.
	DifficultyStruct & normal = rules.Difficulties[1];
	normal.FirepowerBias = 1.5;
	normal.GroundspeedBias = 2.0;
	normal.AirspeedBias = 3.0;
	normal.ArmorBias = 0.5;
	normal.ROFBias = 0.75;
	normal.CostBias = 1.25;
	normal.BuildTimeBias = 2.5;
	normal.RepairDelay = 0.1;
	normal.BuildDelay = 0.2;
	rules.GameSpeedBias = 2.0;
	int delays[3] = {100, 200, 300};
	rules.AIHateDelays.Items = delays;
	rules.AIHateDelays.Count = 3;
	Unsorted::CurrentFrame = 77;
	SessionClass::Instance.GameMode = 0;
	a.AIDifficulty = 0;
	Check("handicap returns the previous", a.AssignHandicap(1) == 0 && a.AIDifficulty == 1);
	Check("handicap campaign multipliers", a.FirepowerMultiplier == 1.5 && a.GroundspeedMultiplier == 4.0
		&& a.AirspeedMultiplier == 6.0 && a.ArmorMultiplier == 0.5 && a.ROFMultiplier == 0.75
		&& a.CostMultiplier == 1.25 && a.BuildTimeMultiplier == 5.0 && a.RepairDelay == 0.1 && a.BuildDelay == 0.2);
	Check("handicap team delay", a.TeamDelayTimer.StartTime == 77 && a.TeamDelayTimer.TimeLeft == 200);
	a.ArrayIndex = 2;
	a.AssignHandicap(2);
	Check("handicap team delay per index", a.TeamDelayTimer.TimeLeft == 300 + 2 * 175);
	a.ArrayIndex = 0;
	SessionClass::Instance.GameMode = 1;
	countryA.FirepowerMult = 2.0;
	countryA.GroundspeedMult = 0.5;
	countryA.AirspeedMult = 0.25;
	countryA.ArmorMult = 4.0;
	countryA.ROFMult = 2.0;
	countryA.CostMult = 0.5;
	countryA.BuildtimeMult = 0.25;
	Check("handicap returns the previous again", a.AssignHandicap(1) == 2);
	Check("handicap country multipliers", a.FirepowerMultiplier == 3.0 && a.GroundspeedMultiplier == 2.0
		&& a.AirspeedMultiplier == 1.5 && a.ArmorMultiplier == 2.0 && a.ROFMultiplier == 1.5
		&& a.CostMultiplier == 0.625 && a.BuildTimeMultiplier == 1.25 && a.RepairDelay == 0.1 && a.BuildDelay == 0.2);
	SessionClass::Instance.GameMode = 0;
	rules.AIHateDelays.Items = nullptr;
	rules.AIHateDelays.Count = 0;
	Unsorted::CurrentFrame = 0;

	// HouseTypeClass::FindIndexOfName: Name or ID, case ignored.
	std::strcpy(countryA.ID, "Americans");
	std::strcpy(countryA.Name, "America");
	std::strcpy(countryB.ID, "Russians");
	std::strcpy(countryB.Name, "Russia");
	HouseTypeClass * types[] = {&countryA, &countryB};
	HouseTypeClass::ArrayItems = types;
	HouseTypeClass::ArrayCount = 2;
	Check("country by name", HouseTypeClass::FindIndexOfName("russia") == 7);
	Check("country by id", HouseTypeClass::FindIndexOfName("AMERICANS") == 5);
	Check("country random", HouseTypeClass::FindIndexOfName("<Random>") == -2);
	Check("country missing", HouseTypeClass::FindIndexOfName("Martians") == -1 && HouseTypeClass::FindIndexOfName(nullptr) == -1);
	HouseTypeClass::ArrayItems = nullptr;
	HouseTypeClass::ArrayCount = 0;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
