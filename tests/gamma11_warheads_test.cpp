// Library Gamma 11 (Ares 2.0): Ion Cannon warheads, BridgeAbsoluteDestroyer=,
// AffectsOwner=, EffectsRequireDamage=, EffectsRequireVerses=,
// AllowZeroDamage=, KillDriver.RemoveVeterancy=, PreImpactAnim.Moves=,
// ImmuneToBerserk= and CanBeDriven=. The hooks (BulletClass's detonation
// and wait, IonBlastClass::Update and its shove, MapClass::DamageArea,
// TechnoClass::ReceiveDamage and GetFireError) are checked by the code
// review.

#include "w12n_common.h"
#include "w24l_standinlocomotor.h"
#include "fakes.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass(id); // kept: types outlive the arrays
	for (double & verse : warhead.Verses) {
		verse = 1.0;
	}
	return warhead;
}

void Select(Library::Id id, CCINIClass & ini, std::initializer_list<WarheadTypeClass *> warheads,
	std::initializer_list<TechnoTypeClass *> types = {})
{
	Library::Clear();
	Library::Select(id);
	for (WarheadTypeClass * warhead : warheads) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestIonCannon()
{
	WarheadTypeClass & ion = Warhead("G11ION");
	WarheadTypeClass & calm = Warhead("G11CALM");
	WarheadTypeClass & quick = Warhead("G11QUICK");
	WarheadTypeClass & wave = Warhead("G11WAVE");
	WarheadTypeClass & old = Warhead("G11OLD");
	CCINIClass ini;
	ini.WriteString("G11ION", "IonCannon", "yes");
	ini.WriteString("G11ION", "IonCannon.Blast", "none");
	ini.WriteString("G11ION", "IonCannon.Beam", "none");
	ini.WriteString("G11ION", "IonCannon.Warhead", "none");
	ini.WriteString("G11CALM", "IonCannon", "yes");
	ini.WriteString("G11CALM", "IonCannon.Rock", "no");
	ini.WriteString("G11CALM", "IonCannon.Ripple", "200");
	ini.WriteString("G11CALM", "IonCannon.Warhead", "none");
	ini.WriteString("G11QUICK", "IonCannon", "yes");
	ini.WriteString("G11QUICK", "IonCannon.Ripple", "0");
	ini.WriteString("G11QUICK", "IonCannon.Blast", "none");
	ini.WriteString("G11QUICK", "IonCannon.Beam", "none");
	ini.WriteString("G11QUICK", "IonCannon.Warhead", "none");
	ini.WriteString("G11WAVE", "IonCannon.Ripple", "20");
	ini.WriteString("G11OLD", "Ripple.Radius", "20");
	CoordStruct const at = Centre(5, 5);
	int const before = IonBlastClass::Array.Count;

	Select(Library::Id::Gamma10, ini, {&ion, &calm, &quick, &wave, &old});
	Library::Gamma11::Ion_Cannon(&ion, at, nullptr);
	CheckIs("gamma10: no ion blast", IonBlastClass::Array.Count, before);
	Library::Gamma1::Make_Ripple(&old, at);
	CheckIs("gamma10: Ripple.Radius= still read", IonBlastClass::Array.Count, before + 1);
	IonBlastClass * const kept = IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
	delete kept;

	Select(Library::Id::Gamma11, ini, {&ion, &calm, &quick, &wave, &old});
	Library::Gamma1::Make_Ripple(&old, at);
	CheckIs("gamma11: Ripple.Radius= no longer read", IonBlastClass::Array.Count, before);
	Library::Gamma11::Ion_Cannon(&quick, at, nullptr);
	CheckIs("Ripple=0: struck at once, no blast", IonBlastClass::Array.Count, before);

	Library::Gamma11::Ion_Cannon(&ion, at, nullptr);
	CheckIs("an ion blast", IonBlastClass::Array.Count, before + 1);
	IonBlastClass * const blast = IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
	Check("struck and shoved", blast->DisableIonBeam == 0);
	Check("its own strike", Library::Gamma11::Ion_Strike(blast));
	Check("rocks by default", Library::Gamma11::Ion_Rocks(blast));
	blast->Lifetime = 78;
	Check("79 frames by default", !Library::Gamma11::Ripple_Done(blast));
	blast->Lifetime = 79;
	Check("done at 79", Library::Gamma11::Ripple_Done(blast));
	delete blast;

	Library::Gamma11::Ion_Cannon(&calm, at, nullptr);
	IonBlastClass * const still = IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
	Check("Rock=no: no tilt", !Library::Gamma11::Ion_Rocks(still));
	still->Lifetime = 78;
	Check("200 is 79", !Library::Gamma11::Ripple_Done(still));
	delete still;

	Library::Gamma11::Ion_Cannon(&wave, at, nullptr);
	CheckIs("a ripple without the cannon", IonBlastClass::Array.Count, before + 1);
	IonBlastClass * const ripple = IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
	Check("drawn only", ripple->DisableIonBeam == 1);
	Check("no strike asked", Library::Gamma11::Ion_Strike(ripple));
	ripple->Lifetime = 19;
	Check("not yet", !Library::Gamma11::Ripple_Done(ripple));
	ripple->Lifetime = 20;
	Check("ends at its frame", Library::Gamma11::Ripple_Done(ripple));
	delete ripple;
	CheckIs("all gone", IonBlastClass::Array.Count, before);

	IonBlastClass * const plain = new IonBlastClass(at);
	Check("the executable's blast: its own strike", !Library::Gamma11::Ion_Strike(plain) && Library::Gamma11::Ion_Rocks(plain)
		&& !Library::Gamma11::Ripple_Done(plain));
	delete plain;
	Library::Clear();
}

void TestBridgesAndOwner()
{
	WarheadTypeClass & sure = Warhead("G11SURE");
	WarheadTypeClass & soft = Warhead("G11SOFT");
	WarheadTypeClass & plain = Warhead("G11PLAINB");
	WarheadTypeClass & self = Warhead("G11SELF");
	WarheadTypeClass & spare = Warhead("G11SPARE");
	soft.AffectsAllies = false;
	self.AffectsAllies = false;
	spare.AffectsAllies = true;
	CCINIClass ini;
	ini.WriteString("G11SURE", "BridgeAbsoluteDestroyer", "yes");
	ini.WriteString("G11SOFT", "BridgeAbsoluteDestroyer", "no");
	ini.WriteString("G11SELF", "AffectsOwner", "yes");
	ini.WriteString("G11SPARE", "AffectsOwner", "no");
	HouseClass & home = *new HouseClass; // kept
	home.ArrayIndex = 0;
	HouseClass & friendly = *new HouseClass; // kept
	friendly.ArrayIndex = 1;

	Select(Library::Id::Gamma10, ini, {&sure, &soft, &plain, &self, &spare});
	Check("gamma10: the ion warhead's", Library::Gamma11::Bridge_Absolute(&sure, false) == false
		&& Library::Gamma11::Bridge_Absolute(&soft, true));
	Check("gamma10: AffectsAllies=", !Library::Gamma11::Affects_House(&self, &home, &home)
		&& Library::Gamma11::Affects_House(&spare, &home, &home));

	Select(Library::Id::Gamma11, ini, {&sure, &soft, &plain, &self, &spare});
	Check("given yes", Library::Gamma11::Bridge_Absolute(&sure, false));
	Check("given no: not the ion warhead's", !Library::Gamma11::Bridge_Absolute(&soft, true));
	Check("not given: the ion warhead's", Library::Gamma11::Bridge_Absolute(&plain, true)
		&& !Library::Gamma11::Bridge_Absolute(&plain, false));
	Check("AffectsOwner=yes: its own", Library::Gamma11::Affects_House(&self, &home, &home));
	Check("AffectsOwner=yes: not an ally", !Library::Gamma11::Affects_House(&self, &home, &friendly));
	Check("AffectsOwner=no: not its own", !Library::Gamma11::Affects_House(&spare, &home, &home));
	Check("AffectsOwner=no: an ally", Library::Gamma11::Affects_House(&spare, &home, &friendly));
	Check("not given: AffectsAllies=", !Library::Gamma11::Affects_House(&soft, &home, &home)
		&& Library::Gamma11::Affects_House(&plain, &home, &home));
	Check("no attacker: AffectsAllies=", Library::Gamma11::Affects_House(&spare, nullptr, &home));
	FakeUnit firer;
	firer.Owner = &home;
	Check("through the attacker", Library::Gamma11::Affects_Allies(&self, &firer, &home)
		&& !Library::Gamma11::Affects_Allies(&spare, &firer, &home));
	Library::Clear();
}

void TestEffects()
{
	WarheadTypeClass & plain = Warhead("G11PLAINE");
	WarheadTypeClass & strict = Warhead("G11STRICT");
	WarheadTypeClass & loose = Warhead("G11LOOSE");
	WarheadTypeClass & zero = Warhead("G11ZERO");
	plain.Verses[2] = 0.0;
	loose.Verses[2] = 0.0;
	strict.Verses[3] = 0.001;
	CCINIClass ini;
	ini.WriteString("G11STRICT", "EffectsRequireDamage", "yes");
	ini.WriteString("G11LOOSE", "EffectsRequireVerses", "no");
	ini.WriteString("G11ZERO", "AllowZeroDamage", "yes");

	Select(Library::Id::Gamma10, ini, {&plain, &strict, &loose, &zero});
	Check("gamma10: no zero damage", !Library::Gamma11::Allow_Zero_Damage(&zero));

	Select(Library::Id::Gamma11, ini, {&plain, &strict, &loose, &zero});
	Check("healing: none", !Library::Gamma11::Effect_Applies(&plain, -10, 0));
	Check("no damage: applies by default", Library::Gamma11::Effect_Applies(&plain, 0, 0));
	Check("Verses 0%: none by default", !Library::Gamma11::Effect_Applies(&plain, 50, 2));
	Check("EffectsRequireVerses=no: Verses 0% too", Library::Gamma11::Effect_Applies(&loose, 50, 2));
	Check("EffectsRequireDamage=yes: no damage, none", !Library::Gamma11::Effect_Applies(&strict, 0, 0));
	Check("EffectsRequireDamage=yes: damage dealt", Library::Gamma11::Effect_Applies(&strict, 50, 0));
	Check("EffectsRequireDamage=yes: under a hitpoint after Verses", !Library::Gamma11::Effect_Applies(&strict, 50, 3));
	Check("AllowZeroDamage=yes", Library::Gamma11::Allow_Zero_Damage(&zero) && !Library::Gamma11::Allow_Zero_Damage(&plain));
	Library::Clear();
}

void TestBerserk()
{
	UnitTypeClass & brave = *new UnitTypeClass("G11BRAVE"); // kept
	UnitTypeClass & fragile = *new UnitTypeClass("G11FRAGILE"); // kept
	UnitTypeClass & usual = *new UnitTypeClass("G11USUAL"); // kept
	CCINIClass ini;
	ini.WriteString("G11BRAVE", "ImmuneToBerserk", "yes");
	ini.WriteString("G11FRAGILE", "ImmuneToBerserk", "no");
	FakeUnit unit;

	Select(Library::Id::Gamma10, ini, {}, {&brave, &fragile, &usual});
	unit.Type = &brave;
	Check("gamma10: the psionic answer", !Library::Gamma11::Berserk_Immune(&unit, false));

	Select(Library::Id::Gamma11, ini, {}, {&brave, &fragile, &usual});
	Check("yes: immune without psionic immunity", Library::Gamma11::Berserk_Immune(&unit, false));
	unit.Type = &fragile;
	Check("no: affected despite it", !Library::Gamma11::Berserk_Immune(&unit, true));
	unit.Type = &usual;
	Check("unset: the psionic answer", Library::Gamma11::Berserk_Immune(&unit, true)
		&& !Library::Gamma11::Berserk_Immune(&unit, false));
	Library::Clear();
}

void TestDrivers()
{
	UnitTypeClass & tank = *new UnitTypeClass("G11TANK"); // kept
	tank.DeactivateSound = -1;
	tank.ActivateSound = -1;
	tank.Strength = 100;
	UnitTypeClass & locked = *new UnitTypeClass("G11LOCKED"); // kept
	locked.DeactivateSound = -1;
	locked.ActivateSound = -1;
	locked.Strength = 100;
	InfantryTypeClass & driverType = *new InfantryTypeClass("G11DRIVE"); // kept
	driverType.Strength = 100;
	Platform_RegisterComClass(driverType.Locomotor, MakeStandInLocomotor);
	WarheadTypeClass & kill = Warhead("G11KILL");
	WarheadTypeClass & rookie = Warhead("G11ROOKIE");
	CCINIClass ini;
	ini.WriteString("G11KILL", "KillDriver", "yes");
	ini.WriteString("G11ROOKIE", "KillDriver", "yes");
	ini.WriteString("G11ROOKIE", "KillDriver.RemoveVeterancy", "yes");
	ini.WriteString("G11LOCKED", "CanBeDriven", "no");
	ini.WriteString("G11DRIVE", "CanDrive", "yes");

	HouseTypeClass * countries[3] = {new HouseTypeClass("G11HOME"), new HouseTypeClass("G11FOE"),
		new HouseTypeClass("Special")}; // kept
	HouseClass * houses[3];
	for (int i = 0; i < 3; ++i) {
		countries[i]->ArrayIndex = i;
		countries[i]->MultiplayPassive = i == 2;
		houses[i] = new HouseClass; // kept
		houses[i]->Type = countries[i];
		houses[i]->ArrayIndex = i;
	}
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 3);
	HouseClass ** const items = HouseClass::ArrayItems;
	int const count = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;

	FakeUnit car;
	car.Type = &tank;
	car.Owner = houses[1];
	car.Veterancy.Veterancy = 2.0f;
	car.Health = 100;
	Place(car, Centre(5, 5));
	FakeUnit van;
	van.Type = &locked;
	van.Owner = houses[1];
	van.Health = 100;
	van.Veterancy.Veterancy = 1.0f;
	Place(van, Centre(7, 7));
	FakeInfantry driver;
	driver.Type = &driverType;
	driver.Owner = houses[0];

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&tank), static_cast<TechnoTypeClass *>(&locked),
			 static_cast<TechnoTypeClass *>(&driverType)}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Read_Warhead_Type(&kill, &ini);
	Library::Read_Warhead_Type(&rookie, &ini);
	Check("no damage: the driver still dies", Library::Gamma2::Kill_Driver(&car, 0, &kill, nullptr, false));
	Check("its veterancy kept", car.Veterancy.Veterancy == 2.0f);
	car.Owner = houses[2];
	Check("CanBeDriven= by default: hijackable", Library::Gamma2::Hijackable(&driver, &car));
	Check("reclaimed", Library::Gamma2::Reclaim(&driver, &car));

	Check("RemoveVeterancy=yes", Library::Gamma2::Kill_Driver(&van, 50, &rookie, nullptr, false));
	van.Owner = houses[2];
	Check("a rookie", van.Veterancy.Veterancy == 0.0f);
	Check("CanBeDriven=no: not hijackable", !Library::Gamma2::Hijackable(&driver, &van));
	Check("CanBeDriven=no: not reclaimed", !Library::Gamma2::Reclaim(&driver, &van));
	Check("still the Special house's", van.Owner == houses[2]);

	Library::Clear();
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = count;
}

void TestPreImpact()
{
	WarheadTypeClass & moves = Warhead("G11MOVES");
	WarheadTypeClass & stays = Warhead("G11STAYS");
	CCINIClass ini;
	ini.WriteString("G11MOVES", "PreImpactAnim.Moves", "yes");
	AnimTypeClass & type = *new AnimTypeClass; // kept
	std::strcpy(type.ID, "G11PREANIM");
	AnimClass * const anim = new AnimClass(&type, Centre(6, 6), 0, 1, 0x600u, 0, false); // kept
	BulletClass & bullet = *new BulletClass; // kept
	bullet.Location = Centre(3, 3);
	bullet.NextAnim = anim;
	bullet.SpawnNextAnim = true;
	anim->Location = Centre(8, 9);

	Select(Library::Id::Gamma10, ini, {&moves, &stays});
	bullet.WH = &moves;
	Library::Gamma11::Follow_Pre_Impact(&bullet);
	Check("gamma10: stays", bullet.Location.X == Centre(3, 3).X);

	Select(Library::Id::Gamma11, ini, {&moves, &stays});
	bullet.WH = &stays;
	Library::Gamma11::Follow_Pre_Impact(&bullet);
	Check("Moves=no: stays", bullet.Location.X == Centre(3, 3).X);
	bullet.WH = &moves;
	Library::Gamma11::Follow_Pre_Impact(&bullet);
	Check("Moves=yes: where the animation is", bullet.Location.X == Centre(8, 9).X && bullet.Location.Y == Centre(8, 9).Y);
	Check("its cell the target", bullet.Target == MapClass::Instance.GetCellAt(CellStruct{8, 9}));
	bullet.NextAnim = nullptr;
	bullet.SpawnNextAnim = false;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestIonCannon();
	TestBridgesAndOwner();
	TestEffects();
	TestBerserk();
	TestDrivers();
	TestPreImpact();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
