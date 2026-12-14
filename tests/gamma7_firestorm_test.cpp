// Library Gamma 7 (Ares 0.A): the Firestorm Wall's 0.A keys. The warhead
// and the animation names; IgnoresFirestorm techno types; a section's
// active or idle animation; damage to a burning section absorbed and
// taken off the drain by the coefficient; map actions 92 and 93 for a
// computer's house, kept on while its weapon stands and is not on hold.
// The hooks (Gamma 1's burn and update, BuildingClass::ReceiveDamage,
// TActionClass::Execute) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void Select(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types,
	SuperWeaponTypeClass & storm)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Gamma1::Read_Super_Weapon_Type(&storm, &ini);
}

void TestFirestorm()
{
	CCINIClass ini;
	ini.WriteString("CombatDamage", "FirestormWarhead", "G7FSWH");
	ini.WriteString("General", "DamageToFirestormDamageCoefficient", "0.5");
	ini.WriteString("AudioVisual", "FirestormIdleAnim", "G7FSIDLE");
	ini.WriteString("AudioVisual", "FirestormAirAnim", "none");
	ini.WriteString("G7FSIGNORE", "IgnoresFirestorm", "yes");
	ini.WriteString("G7FSSTORM", "Type", "Firestorm");
	UnitTypeClass & ghost = *new UnitTypeClass("G7FSIGNORE"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G7FSTANK");    // kept
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("G7FSSTORM"); // kept
	storm.RechargeTime = 900;
	BuildingTypeClass & section = *new BuildingTypeClass("G7FSWALL"); // kept
	section.FirestormWall = true;
	WarheadTypeClass * const c4 = RulesClass::Instance->C4Warhead;
	double const ratio = RulesClass::Instance->ChargeToDrainRatio;
	RulesClass::Instance->ChargeToDrainRatio = 2.0;

	FakeUnit unit;
	unit.Type = &ghost;

	Select(Library::Id::Gamma6, ini, {&ghost, &tank}, storm);
	Check("gamma6: FSIDLE", std::strcmp(Library::Gamma7::Firestorm_Anim("FSIDLE"), "FSIDLE") == 0);
	Check("gamma6: C4Warhead", Library::Gamma7::Firestorm_Warhead(c4) == c4);
	Check("gamma6: burned", !Library::Gamma7::Firestorm_Ignores(&unit));

	Select(Library::Id::Gamma7, ini, {&ghost, &tank}, storm);
	Check("gamma7: FirestormIdleAnim", std::strcmp(Library::Gamma7::Firestorm_Anim("FSIDLE"), "G7FSIDLE") == 0);
	Check("gamma7: FirestormAirAnim none", Library::Gamma7::Firestorm_Anim("FSAIR")[0] == '\0');
	Check("gamma7: FirestormGroundAnim's default", std::strcmp(Library::Gamma7::Firestorm_Anim("FSGRND"), "FSGRND") == 0);
	Check("gamma7: FirestormWarhead", Library::Gamma7::Firestorm_Warhead(c4) == WarheadTypeClass::FindOrAllocate("G7FSWH")
		&& Library::Gamma7::Firestorm_Warhead(c4) != c4);
	Check("gamma7: IgnoresFirestorm", Library::Gamma7::Firestorm_Ignores(&unit));
	unit.Type = &tank;
	Check("gamma7: others burn", !Library::Gamma7::Firestorm_Ignores(&unit));

	// The section's animation.
	AnimTypeClass active("GAFSDF_A");
	AnimTypeClass idle("G7FSIDLE");
	AnimTypeClass * anims[2] = {&active, &idle};
	{
		LentArray<AnimTypeClass *> lent(AnimTypeClass::Array, anims, 2);
		Check("gamma7: the active one without an idle one", Library::Gamma7::Firestorm_Section_Anim(nullptr) == &active);
		bool sawActive = false;
		bool sawIdle = false;
		for (int i = 0; i < 64; ++i) {
			AnimTypeClass * const chosen = Library::Gamma7::Firestorm_Section_Anim(&idle);
			sawActive = sawActive || chosen == &active;
			sawIdle = sawIdle || chosen == &idle;
		}
		Check("gamma7: either at random", sawActive && sawIdle);
		Library::Clear();
		Library::Select(Library::Id::Gamma6);
		Check("gamma6: the idle one", Library::Gamma7::Firestorm_Section_Anim(&idle) == &idle);
	}

	// Damage to a burning section.
	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 0;
	house.IsHumanPlayer = false;
	SuperClass super{};
	super.Type = &storm;
	super.Owner = &house;
	super.IsPresent = true;
	super.IsSuspended = false;
	super.CustomChargeTime = -1;
	super.ChargeDrainState = 2;
	super.RechargeTimer.StartTime = Unsorted::CurrentFrame;
	super.RechargeTimer.TimeLeft = 500;
	house.Supers.AddItem(&super);
	FakeBuilding wall;
	wall.Type = &section;
	wall.Owner = &house;
	wall.IsAlive = true;
	wall.InLimbo = false;
	house.FirestormActive = true;
	int damage = 100;
	Check("gamma6: taken", !Library::Gamma7::Firestorm_Absorbs(&wall, &damage) && damage == 100);
	Select(Library::Id::Gamma7, ini, {&ghost, &tank}, storm);
	Check("gamma7: absorbed, the drain shortened", Library::Gamma7::Firestorm_Absorbs(&wall, &damage) && damage == 0
		&& super.RechargeTimer.TimeLeft == 450);
	house.FirestormActive = false;
	damage = 100;
	Check("gamma7: not burning, taken", !Library::Gamma7::Firestorm_Absorbs(&wall, &damage) && damage == 100);

	// Map actions 92 and 93.
	super.ChargeDrainState = 1;
	Library::Gamma7::Firestorm_Action(&house, true);
	Check("gamma7: 92 on, no drain", house.FirestormActive && super.ChargeDrainState == 1
		&& Library::Gamma7::Firestorm_Forced(&house));
	Library::Gamma1::Firestorm_Update(&house);
	Check("gamma7: kept on", house.FirestormActive);
	super.IsSuspended = true;
	Library::Gamma1::Firestorm_Update(&house);
	Check("gamma7: on hold, off", !house.FirestormActive && !Library::Gamma7::Firestorm_Forced(&house));
	super.IsSuspended = false;
	Library::Gamma1::Firestorm_Update(&house);
	Check("gamma7: and forgotten", !house.FirestormActive);
	Library::Gamma7::Firestorm_Action(&house, true);
	super.ChargeDrainState = 2;
	super.RechargeTimer.StartTime = Unsorted::CurrentFrame;
	super.RechargeTimer.TimeLeft = 400;
	Library::Gamma7::Firestorm_Action(&house, false);
	Check("gamma7: 93 off, the drain back to charging", !house.FirestormActive && super.ChargeDrainState == 1
		&& super.RechargeTimer.TimeLeft == 900 - 200);
	house.IsHumanPlayer = true;
	Library::Gamma7::Firestorm_Action(&house, true);
	Check("gamma7: not a human's", !house.FirestormActive);
	house.IsHumanPlayer = false;

	house.Supers.Clear();
	Library::Clear();
	RulesClass::Instance->ChargeToDrainRatio = ratio;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestFirestorm();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
