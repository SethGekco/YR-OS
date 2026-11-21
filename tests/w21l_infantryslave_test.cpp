// Two InfantryClass helpers of the slave manager (0x6AF6C0; wave 21b lower
// range): IsFullyLoaded (0x522D30) and UnloadTiberiumTo (0x522D50), on the
// wave 10a world. The slave's storage answer is the test's; the master is a
// soldier that counts its slot 282. Expected values by hand from the
// disassembly (GiveTiberium: 5 points a unit, Value x IncomeMult x amount
// credits).
// VERIFIES 0x522D30
// VERIFIES 0x522D50
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <limits>

using namespace W10a;

namespace {

class Slave : public FakeInfantry
{
public:
	double GetStoragePercentage() const override { return Share; }
	double Share = 0.0;
};

class Master : public FakeInfantry
{
public:
	void UpdateRefinerySmokeSystems() override { ++Smokes; }
	int Smokes = 0;
};

HouseTypeClass country;
HouseClass house;

void Test_IsFullyLoaded()
{
	Slave slave;
	slave.Share = 1.0;
	Check("full: 1.0", slave.IsFullyLoaded());
	slave.Share = 0.5;
	Check("half: not full", !slave.IsFullyLoaded());
	slave.Share = 1.0000001;
	Check("above 1.0: not full", !slave.IsFullyLoaded());
	slave.Share = std::numeric_limits<double>::quiet_NaN();
	Check("NaN: full (unordered sets C3)", slave.IsFullyLoaded());
}

void Test_Unload()
{
	static TiberiumClass ore;
	static TiberiumClass gems;
	ore.Value = 25;
	gems.Value = 100;
	TiberiumClass * ores[2] = {&ore, &gems};
	LentArray<TiberiumClass *> lentOres(TiberiumClass::Array, ores, 2);
	int virtuals[3] = {0, 2, 4};
	LentArray<int> lentVirtuals(RulesClass::Instance->AIVirtualPurifiers, virtuals, 3);
	float const savedBonus = RulesClass::Instance->PurifierBonus;
	RulesClass::Instance->PurifierBonus = 0.25f;
	int const savedMode = SessionClass::Instance.GameMode;
	country.IncomeMult = 1.0f;

	Slave slave;
	Master master;
	master.Owner = &house;

	// A human house with two purifiers: ore 4 (bonus 2 x 0.25 x 4 = 2),
	// gems 2 (bonus 1). Credits 100 + 50 + 200 + 100, points 20 + 10 +
	// 10 + 5; the master's slot 282 once.
	house.IsHumanPlayer = true;
	house.NumOrePurifiers = 2;
	house.Balance = 1000;
	house.PointTotal = 0;
	SessionClass::Instance.GameMode = 5;
	slave.Tiberium.AddAmount(4.0f, 0);
	slave.Tiberium.AddAmount(2.0f, 1);
	slave.UnloadTiberiumTo(&master);
	CheckIs("human: the load and the bonus paid", house.Balance, 1450);
	CheckIs("human: the score", house.PointTotal, 45);
	Check("human: the storage empty", slave.Tiberium.GetAmount(0) == 0.0f && slave.Tiberium.GetAmount(1) == 0.0f);
	CheckIs("human: slot 282 once", master.Smokes, 1);

	// The AI outside a campaign: its difficulty's virtual purifiers (1:
	// 2) on top of none of its own: ore 4, bonus 2.
	house.IsHumanPlayer = false;
	house.NumOrePurifiers = 0;
	house.AIDifficulty = 1;
	house.Balance = 1000;
	house.PointTotal = 0;
	slave.Tiberium.AddAmount(4.0f, 0);
	slave.UnloadTiberiumTo(&master);
	CheckIs("AI, skirmish: the virtual purifiers' bonus", house.Balance, 1150);
	CheckIs("AI, skirmish: the score", house.PointTotal, 30);
	CheckIs("AI, skirmish: slot 282 again", master.Smokes, 2);

	// In a campaign (GameMode 0) no virtual purifiers: no bonus.
	SessionClass::Instance.GameMode = 0;
	house.Balance = 1000;
	slave.Tiberium.AddAmount(4.0f, 0);
	slave.UnloadTiberiumTo(&master);
	CheckIs("AI, campaign: the load alone", house.Balance, 1100);

	// A difficulty outside the list adds nothing (the original reads it
	// unchecked).
	SessionClass::Instance.GameMode = 5;
	house.AIDifficulty = 7;
	house.Balance = 1000;
	slave.Tiberium.AddAmount(4.0f, 0);
	slave.UnloadTiberiumTo(&master);
	CheckIs("AI, unknown difficulty: the load alone", house.Balance, 1100);

	// Nothing stored: nothing given, slot 282 not run.
	house.Balance = 1000;
	master.Smokes = 0;
	slave.UnloadTiberiumTo(&master);
	CheckIs("empty: nothing paid", house.Balance, 1000);
	CheckIs("empty: slot 282 not run", master.Smokes, 0);

	master.Owner = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	RulesClass::Instance->PurifierBonus = savedBonus;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	country.ArrayIndex = 0;
	house.Type = &country;
	house.ArrayIndex = 0;
	Test_IsFullyLoaded();
	Test_Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
