// Library Gamma 1 (Ares 0.1), part i2: the warhead keys
// IronCurtain.Duration=, Temporal.WarpAway=, Ripple.Radius=,
// Deployed.Damage= and AffectsEnemies=.

#include "w12n_common.h"

#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass; // kept, as the other tests' types
	std::strcpy(warhead.ID, id);
	return warhead;
}

// A vehicle whose every weapon slot is the test's.
struct Armed : FakeUnit
{
	WeaponStruct * GetWeapon(int) override { return &Weapon; }
	int SelectWeapon(AbstractClass *) const override { return 0; }
	WeaponStruct Weapon{};
};

struct Soldier : FakeInfantry
{
	bool IsDeployed() const override { return Deployed; }
	bool Deployed = false;
};

void TestCurtain()
{
	world->Reset();
	static UnitTypeClass unitType;
	FakeUnit unit;
	unit.Type = &unitType;
	Unsorted::CurrentFrame = 1000;
	Library::Gamma1::Curtain(&unit, -50, nullptr);
	Check("shortening nothing: nothing", !unit.IsIronCurtained());
	Library::Gamma1::Curtain(&unit, 100, nullptr);
	Check("curtained for the duration", unit.IsIronCurtained() && unit.IronCurtainTimer.GetTimeLeft() == 100);
	Unsorted::CurrentFrame = 1040;
	Library::Gamma1::Curtain(&unit, 50, nullptr);
	Check("added to what is left", unit.IronCurtainTimer.GetTimeLeft() == 110
		&& unit.IronCurtainTimer.StartTime == 1000);
	Library::Gamma1::Curtain(&unit, -30, nullptr);
	Check("a negative duration shortens it", unit.IronCurtainTimer.GetTimeLeft() == 80);
	Library::Gamma1::Curtain(&unit, -99999, nullptr);
	Check("at most to its end", !unit.IsIronCurtained() && unit.IronCurtainTimer.GetTimeLeft() == 0);

	WarheadTypeClass & curtain = Warhead("G1CURTAIN");
	curtain.CellSpread = 1.0f;
	CCINIClass ini;
	ini.WriteString("G1CURTAIN", "IronCurtain.Duration", "200");
	FakeUnit near;
	near.Type = &unitType;
	FakeUnit far;
	far.Type = &unitType;
	Place(near, Centre(5, 6));
	Place(far, Centre(9, 9));
	Library::Clear();
	Library::Read_Warhead_Type(&curtain, &ini);
	Library::Gamma1::Apply_Iron_Curtain(&curtain, Centre(5, 5), nullptr);
	Check("not chosen: nothing", !near.IsIronCurtained());
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&curtain, &ini);
	Library::Gamma1::Apply_Iron_Curtain(&curtain, Centre(5, 5), nullptr);
	Check("within the spread only", near.IsIronCurtained() && near.IronCurtainTimer.GetTimeLeft() == 200
		&& !far.IsIronCurtained());
	Library::Clear();
}

void TestRipple()
{
	WarheadTypeClass & ripple = Warhead("G1RIPPLE");
	WarheadTypeClass & plain = Warhead("G1NORIPPLE");
	CCINIClass ini;
	ini.WriteString("G1RIPPLE", "Ripple.Radius", "5");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&ripple, &ini);
	Library::Read_Warhead_Type(&plain, &ini);
	int const before = IonBlastClass::Array.Count;
	Library::Gamma1::Make_Ripple(&plain, Centre(3, 3));
	Check("no radius: no ripple", IonBlastClass::Array.Count == before);
	Library::Gamma1::Make_Ripple(&ripple, Centre(3, 3));
	Check("a ripple, drawn only", IonBlastClass::Array.Count == before + 1
		&& IonBlastClass::Array.Items[before]->DisableIonBeam == 1);
	IonBlastClass * const blast = IonBlastClass::Array.Items[before];
	blast->Update();
	Check("a frame on", blast->Lifetime == 1 && !Library::Gamma1::Ripple_Done(blast));
	blast->Lifetime = 5;
	Check("done at its radius", Library::Gamma1::Ripple_Done(blast));
	blast->Update(); // gone (freed)
	Check("gone at its radius", IonBlastClass::Array.Count == before);
	Library::Clear();
}

void TestWarpAway()
{
	world->Reset();
	static UnitTypeClass unitType;
	WarheadTypeClass & warp = Warhead("G1WARP");
	WarheadTypeClass & plain = Warhead("G1NOWARP");
	CCINIClass ini;
	ini.WriteString("G1WARP", "Temporal.WarpAway", "G1WARPANIM");
	static WeaponTypeClass weapon;
	weapon.Warhead = &warp;
	Armed owner;
	owner.Type = &unitType;
	owner.Weapon.WeaponType = &weapon;
	AnimTypeClass * const stock = reinterpret_cast<AnimTypeClass *>(0x1234); // never read through
	Library::Clear();
	Library::Read_Warhead_Type(&warp, &ini);
	Check("not chosen: [General] WarpAway", Library::Gamma1::Warp_Away(&owner, stock) == stock);
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&warp, &ini);
	Library::Read_Warhead_Type(&plain, &ini);
	int const anims = AnimTypeClass::Array.Count;
	AnimTypeClass * const own = AnimTypeClass::FindOrAllocate("G1WARPANIM"); // found: made by the read
	Check("the temporal warhead's animation", AnimTypeClass::Array.Count == anims
		&& Library::Gamma1::Warp_Away(&owner, stock) == own);
	weapon.Warhead = &plain;
	Check("a warhead without it: [General] WarpAway", Library::Gamma1::Warp_Away(&owner, stock) == stock);
	Check("no owner: [General] WarpAway", Library::Gamma1::Warp_Away(nullptr, stock) == stock);
	Library::Clear();
}

void TestDamage()
{
	WarheadTypeClass & half = Warhead("G1HALF");
	WarheadTypeClass & friendly = Warhead("G1FRIENDLY");
	CCINIClass ini;
	ini.WriteString("G1HALF", "Deployed.Damage", "50%");
	ini.WriteString("G1FRIENDLY", "AffectsEnemies", "no");
	Soldier soldier;
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & theirs = *new HouseClass;
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;

	Library::Clear();
	Library::Read_Warhead_Type(&half, &ini);
	Library::Read_Warhead_Type(&friendly, &ini);
	soldier.Deployed = true;
	Check("not chosen: the hit as it is", Library::Gamma1::Deployed_Damage(&soldier, &half, 100) == 100
		&& !Library::Gamma1::Spares_Enemy(&friendly, &mine, &theirs));
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&half, &ini);
	Library::Read_Warhead_Type(&friendly, &ini);
	Check("deployed: the warhead's share", Library::Gamma1::Deployed_Damage(&soldier, &half, 100) == 50);
	soldier.Deployed = false;
	Check("not deployed: the hit as it is", Library::Gamma1::Deployed_Damage(&soldier, &half, 100) == 100);
	soldier.Deployed = true;
	Check("deployed, another warhead: the hit as it is",
		Library::Gamma1::Deployed_Damage(&soldier, &friendly, 100) == 100);
	Check("AffectsEnemies=no: an enemy spared", Library::Gamma1::Spares_Enemy(&friendly, &mine, &theirs));
	Check("AffectsEnemies=no: its own house hurt", !Library::Gamma1::Spares_Enemy(&friendly, &mine, &mine));
	Check("AffectsEnemies=no: no attacking house, hurt", !Library::Gamma1::Spares_Enemy(&friendly, nullptr, &theirs));
	Check("AffectsEnemies (yes): an enemy hurt", !Library::Gamma1::Spares_Enemy(&half, &mine, &theirs));
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	TestCurtain();
	TestRipple();
	TestWarpAway();
	TestDamage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
