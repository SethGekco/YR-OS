// Library Gamma 5 (Ares 0.5), part A: the series, the C4 veteran ability,
// hover units under a ripple, [Side] Crew= and DefaultDisguise= no longer
// adding their type, and the sonar pulse holding every cloak. The other
// part A changes (animations' alpha lights, the crew of houses without a
// side, Mutate.Explosion=no's damage, Ivan bomb fragments) are checked by
// the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "side/sideclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestSeries()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: series 5, carrying 4", Library::Gamma_Series() == 5 && Library::Gamma5::In_Series()
		&& Library::Gamma4::In_Series());
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: not 5", Library::Gamma_Series() == 4 && !Library::Gamma5::In_Series());
	Library::Clear();
}

void TestC4()
{
	static InfantryTypeClass plain;
	std::strcpy(plain.ID, "G5PLAIN");
	static InfantryTypeClass ranked;
	std::strcpy(ranked.ID, "G5RANKED");
	ranked.VeteranAbilities.Flags[14] = true; // C4
	FakeInfantry rookie;
	rookie.Type = &ranked;
	FakeInfantry veteran;
	veteran.Type = &ranked;
	veteran.Veterancy.SetVeteran(true);
	FakeInfantry other;
	other.Type = &plain;
	other.Veterancy.SetVeteran(true);
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: the ability does not plant", !Library::Gamma5::C4_Ability(&veteran));
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: a veteran's C4 plants", Library::Gamma5::C4_Ability(&veteran));
	Check("gamma5: not before the rank, nor without it", !Library::Gamma5::C4_Ability(&rookie)
		&& !Library::Gamma5::C4_Ability(&other));
	Library::Clear();
}

void TestRipple()
{
	static UnitTypeClass hover;
	std::strcpy(hover.ID, "G5HOVER");
	hover.SpeedType = 3; // Hover
	static UnitTypeClass tank;
	std::strcpy(tank.ID, "G5TRACK");
	tank.SpeedType = 1; // Track
	FakeUnit a;
	a.Type = &hover;
	FakeUnit b;
	b.Type = &tank;
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: hovers rock", !Library::Gamma5::Ripple_Spares(a));
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: hovers spared, tracks not", Library::Gamma5::Ripple_Spares(a) && !Library::Gamma5::Ripple_Spares(b));
	Library::Clear();
}

void TestCrewAdded()
{
	SideClass sides[1];
	std::strcpy(sides[0].ID, "G5Side");
	SideClass * items[1] = {&sides[0]};
	LentArray<SideClass *> lent(SideClass::Array, items, 1);
	CCINIClass ini;
	ini.WriteString("G5Side", "Crew", "G5OLDCREW");
	ini.WriteString("G5Side", "DefaultDisguise", "G5OLDSPY");
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Gamma1::Read_Sides(&ini);
	Check("gamma4: Crew= adds its type", InfantryTypeClass::FindIndex("G5OLDCREW") != -1
		&& InfantryTypeClass::FindIndex("G5OLDSPY") != -1);
	CCINIClass fresh;
	fresh.WriteString("G5Side", "Crew", "G5NEWCREW");
	fresh.WriteString("G5Side", "DefaultDisguise", "none");
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Gamma1::Read_Sides(&fresh);
	Check("gamma5: not added", InfantryTypeClass::FindIndex("G5NEWCREW") == -1 && InfantryTypeClass::FindIndex("none") == -1);
	Library::Clear();
}

void TestSonar(World & world)
{
	SuperWeaponTypeClass & sonar = *new SuperWeaponTypeClass("G5PULSESW"); // kept
	sonar.Type = 3;
	CCINIClass ini;
	ini.WriteString("G5PULSESW", "Type", "SonarPulse");
	ini.WriteString("G5PULSESW", "SonarPulse.Range", "3");
	ini.WriteString("G5PULSESW", "SonarPulse.Delay", "50");
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < 8; ++x) {
			world.At(x, y).Land = LandType::Water;
		}
	}
	FakeTechno ranked(AbstractType::Unit); // cloaked by its rank or a generator, on water, near
	Place(ranked, Centre(5, 5));
	HouseClass & house = *new HouseClass; // kept
	SuperClass super{};
	super.Type = &sonar;
	super.Owner = &house;
	bool held[2] = {};
	Library::Id const ids[2] = {Library::Id::Gamma4, Library::Id::Gamma5};
	for (int i = 0; i < 2; ++i) {
		Library::Clear();
		Library::Select(ids[i]);
		Library::Read_Super_Weapon_Type(&sonar, &ini);
		ranked.CloakState = 2;
		Unsorted::CurrentFrame = 100;
		Library::Gamma1::Launch_New_Type(&super, CellStruct{5, 4});
		held[i] = Library::Gamma1::Sonar_Holds(&ranked);
	}
	Check("gamma4: a rank's cloak a moment only", !held[0]);
	Check("gamma5: held whatever cloaks it", held[1]);
	Library::Clear();
	super.Type = nullptr;
	super.Owner = nullptr;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < 8; ++x) {
			world.At(x, y).Land = LandType::Clear;
		}
	}
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestSeries();
	TestC4();
	TestRipple();
	TestCrewAdded();
	TestSonar(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
