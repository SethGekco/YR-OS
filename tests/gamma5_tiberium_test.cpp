// Library Gamma 5 (Ares 0.5), part D: Tiberium. The keys and their
// defaults, the harvester's load into storage, the storage pips, a
// building's spill, the explosive load, the tiberium-proof defaults, the
// heal clock on ore and the damage on entering an ore cell. The hooks
// (the unload, the EVA line, the spills on the map, the explosion, the
// visceroids) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

// A vehicle whose damage is recorded, not dealt.
struct Harvester : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		++Hits;
		LastDamage = *damage;
		LastWarhead = warhead;
		return DamageState::Unchanged;
	}
	int Hits = 0;
	int LastDamage = 0;
	WarheadTypeClass * LastWarhead = nullptr;
};

void TestTiberium(World & world)
{
	LentRules lent;
	lent.Rules.HoverHeight = 120;
	lent.Rules.RepairStep = 7;
	lent.Rules.IRepairStep = 2;
	WarheadTypeClass & c4 = *new WarheadTypeClass; // kept
	std::strcpy(c4.ID, "G5C4");
	lent.Rules.C4Warhead = &c4;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;

	// Two kinds of ore: the first's image is overlay 0, the second's 1.
	static OverlayTypeClass oreImage;
	static OverlayTypeClass gemImage;
	oreImage.Tiberium = true;
	oreImage.ArrayIndex = 0;
	gemImage.Tiberium = true;
	gemImage.ArrayIndex = 1;
	static TiberiumClass ore;
	static TiberiumClass gem;
	std::strcpy(ore.ID, "G5ORE");
	std::strcpy(gem.ID, "G5GEM");
	ore.ArrayIndex = 0;
	ore.Image = &oreImage;
	ore.NumImages = 1;
	ore.Power = 25;
	ore.Value = 25;
	gem.ArrayIndex = 1;
	gem.Image = &gemImage;
	gem.NumImages = 1;
	gem.Power = 5;
	gem.Value = 50;
	OverlayTypeClass * overlays[2] = {&oreImage, &gemImage};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlays, 2);
	TiberiumClass * kinds[2] = {&ore, &gem};
	LentArray<TiberiumClass *> lentKinds(TiberiumClass::Array, kinds, 2);

	static BuildingTypeClass refineryType;
	std::strcpy(refineryType.ID, "G5REFN");
	refineryType.Refinery = true;
	refineryType.Storage = 10;
	refineryType.PipScale = 2;
	static BuildingTypeClass plainRefinery;
	std::strcpy(plainRefinery.ID, "G5PLAINREFN");
	plainRefinery.Refinery = true;
	plainRefinery.Storage = 10;
	static BuildingTypeClass siloType;
	std::strcpy(siloType.ID, "G5SILO");
	siloType.Storage = 20;
	static UnitTypeClass harvesterType;
	std::strcpy(harvesterType.ID, "G5HARV");
	harvesterType.Storage = 20;
	harvesterType.TiberiumHeal = true;
	harvesterType.Strength = 100;
	static UnitTypeClass tankType;
	std::strcpy(tankType.ID, "G5TANK");
	static InfantryTypeClass soldierType;
	std::strcpy(soldierType.ID, "G5GI");
	rulesmd.WriteString("G5REFN", "Refinery.UseStorage", "yes");
	rulesmd.WriteString("G5SILO", "TiberiumSpill", "yes");
	rulesmd.WriteString("G5HARV", "TiberiumSpill", "yes");
	rulesmd.WriteString("G5HARV", "TiberiumProof", "no");
	rulesmd.WriteString("G5HARV", "TiberiumTransmogrify", "40");
	rulesmd.WriteString("G5GEM", "Damage", "12");
	rulesmd.WriteString("G5GEM", "Warhead", "none");
	rulesmd.WriteString("G5GEM", "Heal.Delay", "0.1");
	rulesmd.WriteString("G5GEM", "Heal.UStep", "30");
	rulesmd.WriteString("General", "TiberiumHealEnabled", "yes");
	rulesmd.WriteString("General", "TiberiumHeal", "0.2");
	rulesmd.WriteString("General", "TiberiumDamageEnabled", "yes");
	rulesmd.WriteString("General", "URepairStep", "4");
	rulesmd.WriteString("CombatDamage", "TiberiumExplosiveWarhead", "G5C4");

	auto const readAll = [&]() {
		Library::Read_Techno_Type(&refineryType, &rulesmd);
		Library::Read_Techno_Type(&plainRefinery, &rulesmd);
		Library::Read_Techno_Type(&siloType, &rulesmd);
		Library::Read_Techno_Type(&harvesterType, &rulesmd);
		Library::Read_Techno_Type(&tankType, &rulesmd);
		Library::Read_Techno_Type(&soldierType, &rulesmd);
		Library::Gamma5::Read_Tiberium(&ore, &rulesmd);
		Library::Gamma5::Read_Tiberium(&gem, &rulesmd);
		Library::Read_General(&rulesmd);
	};

	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 1;
	FakeBuilding & refinery = *new FakeBuilding; // kept
	refinery.Type = &refineryType;
	refinery.Owner = &house;
	refinery.IsAlive = true;
	refinery.InLimbo = false;
	FakeBuilding & silo = *new FakeBuilding; // kept
	silo.Type = &siloType;
	silo.Owner = &house;
	silo.IsAlive = true;
	silo.InLimbo = false;
	FakeBuilding & plain = *new FakeBuilding; // kept
	plain.Type = &plainRefinery;
	plain.Owner = &house;
	plain.IsAlive = true;
	plain.InLimbo = false;
	house.Buildings.AddItem(&silo);
	house.Buildings.AddItem(&refinery);
	house.Buildings.AddItem(&plain);
	house.TotalStorage = 40;

	// Not the series: gamemd's.
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	readAll();
	Check("gamma4: no storage", !Library::Gamma5::Store_Tiberium(&refinery, 5.0f, 0));
	Check("gamma4: no pips", !Library::Gamma5::Tiberium_Pips(&silo));
	Check("gamma4: buildings spill", Library::Gamma5::Building_Spills(&plain));

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	readAll();
	// Storage: the refinery first, then the silo; the plain refinery's ten
	// take the rest; what finds no room is lost.
	Check("storage: at a UseStorage refinery", Library::Gamma5::Store_Tiberium(&refinery, 25.0f, 1));
	Check("storage: the refinery full first", refinery.Tiberium.GetAmount(1) == 10.0f);
	Check("storage: then the house's list", silo.Tiberium.GetAmount(1) == 15.0f && plain.Tiberium.GetTotalAmount() == 0.0f);
	Check("storage: the house's count", house.OwnedTiberium.GetAmount(1) == 25.0f && house.PointTotal == 125);
	Check("storage: the rest lost", Library::Gamma5::Store_Tiberium(&refinery, 20.0f, 0)
		&& silo.Tiberium.GetTotalAmount() == 20.0f && plain.Tiberium.GetAmount(0) == 10.0f
		&& house.OwnedTiberium.GetTotalAmount() == 40.0f);
	Check("storage: not at a plain refinery", !Library::Gamma5::Store_Tiberium(&plain, 5.0f, 0));
	Check("pips: a silo", Library::Gamma5::Tiberium_Pips(&silo));
	Check("pips: a refinery with UseStorage", Library::Gamma5::Tiberium_Pips(&refinery));
	Check("pips: not a plain refinery", !Library::Gamma5::Tiberium_Pips(&plain));
	Check("spill: TiberiumSpill=yes", Library::Gamma5::Building_Spills(&silo));
	Check("spill: not without it", !Library::Gamma5::Building_Spills(&plain));

	// The explosive load: bails times Power.
	Harvester harvester;
	harvester.Type = &harvesterType;
	harvester.Owner = &house;
	harvester.Tiberium.AddAmount(4.0f, 0);
	harvester.Tiberium.AddAmount(2.0f, 1);
	Check("explosive: off without the rules flag", Library::Gamma5::Explosive_Damage(&harvester) == 0);
	lent.Rules.TiberiumExplosive = true;
	Check("explosive: 4 x 25 + 2 x 5", Library::Gamma5::Explosive_Damage(&harvester) == 110);
	unsigned const savedFlags = ScenarioClass::Instance->SpecialFlags;
	ScenarioClass::Instance->SpecialFlags |= static_cast<unsigned>(ScenarioFlag::HarvesterImmune);
	Check("explosive: not with the harvester truce", Library::Gamma5::Explosive_Damage(&harvester) == 0);
	ScenarioClass::Instance->SpecialFlags = savedFlags;

	// The per-kind keys and their defaults.
	Check("ore: damage Power / 10", Library::Gamma5::Ore_Damage(&ore) == 2);
	Check("ore: Damage=", Library::Gamma5::Ore_Damage(&gem) == 12);
	ore.Power = 5;
	Check("ore: at least 1", Library::Gamma5::Ore_Damage(&ore) == 1);
	ore.Power = 25;
	Check("ore: C4Warhead by default", Library::Gamma5::Ore_Warhead(&ore) == &c4);
	Check("ore: Warhead=none", Library::Gamma5::Ore_Warhead(&gem) == nullptr);
	Check("ore: TiberiumHeal minutes", Library::Gamma5::Heal_Frames(&ore) == 180);
	Check("ore: Heal.Delay", Library::Gamma5::Heal_Frames(&gem) == 90);
	FakeInfantry soldier;
	soldier.Type = &soldierType;
	Check("ore: the steps by kind", Library::Gamma5::Heal_Step(&ore, &harvester) == 4
		&& Library::Gamma5::Heal_Step(&gem, &harvester) == 30 && Library::Gamma5::Heal_Step(&ore, &soldier) == 2);
	FakeUnit tank;
	tank.Type = &tankType;
	Check("proof: vehicles by default", Library::Gamma5::Tiberium_Proof(&tank));
	Check("proof: TiberiumProof=no", !Library::Gamma5::Tiberium_Proof(&harvester));
	Check("proof: soldiers by gamemd's key", !Library::Gamma5::Tiberium_Proof(&soldier));
	soldierType.TiberiumProof = true;
	Check("proof: gamemd's key yes", Library::Gamma5::Tiberium_Proof(&soldier));
	soldierType.TiberiumProof = false;

	// On ore: the heal clock and the damage on entering.
	CellClass & cell = world.At(8, 8);
	cell.OverlayTypeIndex = 0;
	cell.OverlayData = 3;
	Place(harvester, Centre(8, 8)); // alive, health 100
	harvester.Health = 50;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;
	Library::Gamma5::Tiberium_Heal(&harvester);
	Check("heal: the clock starts", harvester.Health == 50);
	Unsorted::CurrentFrame = 1179;
	Library::Gamma5::Tiberium_Heal(&harvester);
	Check("heal: not before the delay", harvester.Health == 50);
	Unsorted::CurrentFrame = 1180;
	Library::Gamma5::Tiberium_Heal(&harvester);
	Check("heal: URepairStep after the delay", harvester.Health == 54);
	harvester.Health = 98;
	Unsorted::CurrentFrame = 1360;
	Library::Gamma5::Tiberium_Heal(&harvester);
	Check("heal: held to Strength", harvester.Health == 100);
	harvester.Health = 50;
	Unsorted::CurrentFrame = 1540;
	harvester.Height = 200; // the fakes' GetHeight
	Library::Gamma5::Tiberium_Heal(&harvester);
	Check("heal: not above HoverHeight", harvester.Health == 50);
	harvester.Height = 0;
	Library::Gamma5::Tiberium_Heal(&harvester);
	Unsorted::CurrentFrame = 1720;
	Library::Gamma5::Tiberium_Heal(&harvester);
	Check("heal: the clock started anew", harvester.Health == 54);
	Library::Gamma5::Tiberium_Damage(&harvester);
	Check("damage: the ore's on entering", harvester.Hits == 1 && harvester.LastDamage == 2 && harvester.LastWarhead == &c4);
	cell.OverlayTypeIndex = 1;
	Library::Gamma5::Tiberium_Damage(&harvester);
	Check("damage: none with Warhead=none", harvester.Hits == 1);
	cell.OverlayTypeIndex = -1;
	Library::Gamma5::Tiberium_Damage(&harvester);
	Check("damage: none off ore", harvester.Hits == 1);
	Library::Gamma5::Forget_Tiberium(&harvester);

	Library::Clear();
	Library::Gamma5::Tiberium_Heal(&harvester);
	Library::Gamma5::Tiberium_Damage(&harvester);
	Check("not chosen: nothing", harvester.Health == 54 && harvester.Hits == 1);
	Unsorted::CurrentFrame = savedFrame;
	CCINIClass::INI_Rules = savedIni;
	(void)world;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestTiberium(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
