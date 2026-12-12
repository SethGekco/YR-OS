// Library Alpha 7 (RockPatch CE, docs/LIBRARIES.md) as
// src/library/alpha7*.cpp models it: the series and CE's renamed keys and
// clone types (the executable's own type names).
#include "w10a_world.h"

#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/alpha3.h"
#include "scenario/scenarioclass.h"
#include "library/alpha5.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/lightningstorm.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestSeries()
{
	Library::Clear();
	Check("name and find", std::strcmp(Library::Name(Library::Id::Alpha7), "Alpha7") == 0
		&& Library::Find("ALPHA7") == Library::Id::Alpha7);
	Library::Select(Library::Id::Alpha6);
	Library::Select(Library::Id::Alpha7);
	Check("Alpha7 replaces Alpha6: series 7", Library::Alpha_Series() == 7 && !Library::Active(Library::Id::Alpha6)
		&& Library::Alpha7::Renamed());
	Check("CE's names", std::strcmp(Library::Alpha7::Key("ParaDropInf", "DropInf"), "DropInf") == 0);
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Check("alpha6: the old names", !Library::Alpha7::Renamed()
		&& std::strcmp(Library::Alpha7::Key("ParaDropInf", "DropInf"), "ParaDropInf") == 0);
	Library::Clear();
}

// Type=LightningStorm makes a storm clone with the LStorm* keys; the
// 1.08 names and Type=NewLightningStorm do nothing in CE.
void TestStorm()
{
	RulesClass & rules = *RulesClass::Instance;
	int const savedDamage = rules.LightningDamage;
	int const savedDuration = rules.LightningStormDuration;
	rules.LightningDamage = 200;
	rules.LightningStormDuration = 900;
	SuperWeaponTypeClass * const storm = new SuperWeaponTypeClass("A7STORM"); // never deleted
	SuperWeaponTypeClass * const old = new SuperWeaponTypeClass("A7OLDSTORM");
	SuperWeaponTypeClass * const plain = new SuperWeaponTypeClass("A7PLAINSTORM");
	CCINIClass ini;
	ini.WriteString("A7STORM", "Type", "LightningStorm");
	ini.WriteString("A7STORM", "LStormDamage", "77");
	ini.WriteString("A7STORM", "LightningStormDuration", "333");
	ini.WriteString("A7OLDSTORM", "Type", "NewLightningStorm");
	ini.WriteString("A7PLAINSTORM", "Type", "LightningStorm");
	LightningStorm::Clear();
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Library::Read_Super_Weapon_Type(old, &ini);
	Check("alpha6: Type=LightningStorm is the original's", !Library::Alpha5::Is_Storm_Clone(storm)
		&& Library::Alpha5::Is_Storm_Clone(old));
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Library::Read_Super_Weapon_Type(old, &ini);
	Library::Read_Super_Weapon_Type(plain, &ini);
	Check("alpha7: every Type=LightningStorm a clone, NewLightningStorm none", Library::Alpha5::Is_Storm_Clone(storm)
		&& Library::Alpha5::Is_Storm_Clone(plain) && !Library::Alpha5::Is_Storm_Clone(old));
	Library::Alpha5::Start_Storm(storm);
	Library::Alpha5::Swap_Storm_Rules(true);
	bool const renamed = rules.LightningDamage == 77 && rules.LightningStormDuration == 900;
	Library::Alpha5::Swap_Storm_Rules(false);
	Check("alpha7: LStormDamage read, the 1.08 name not", renamed);
	Library::Alpha5::Start_Storm(plain);
	Library::Alpha5::Swap_Storm_Rules(true);
	bool const same = rules.LightningDamage == 200 && rules.LightningStormDuration == 900;
	Library::Alpha5::Swap_Storm_Rules(false);
	Check("alpha7: a clone without keys runs on the rules' values", same);
	Check("the rules' own back", rules.LightningDamage == 200 && rules.LightningStormDuration == 900);
	LightningStorm::Clear();
	Library::Clear();
	rules.LightningDamage = savedDamage;
	rules.LightningStormDuration = savedDuration;
}

// Type=MultiMissile makes a nuke clone with the Nuke* keys; ScreenFlash is
// not read.
void TestNuke()
{
	SuperWeaponTypeClass * const nuke = new SuperWeaponTypeClass("A7NUKE"); // never deleted
	CCINIClass ini;
	ini.WriteString("A7NUKE", "Type", "MultiMissile");
	ini.WriteString("A7NUKE", "NukeTakeOff", "A7NUKETO");
	ini.WriteString("A7NUKE", "FirstAnim", "A7OLDBALL");
	ini.WriteString("A7NUKE", "ScreenFlash", "no");
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(nuke, &ini);
	Check("alpha6: Type=MultiMissile is the original's", !Library::Alpha2::Is_Nuke_Clone(nuke));
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(nuke, &ini);
	int const self = nuke->ArrayIndex;
	Check("alpha7: a nuke clone", Library::Alpha2::Is_Nuke_Clone(nuke));
	Check("alpha7: NukeTakeOff read", Library::Alpha2::Nuke_Take_Off(self, nullptr)
		== AnimTypeClass::FindOrAllocate("A7NUKETO"));
	// (A name read is allocated as an animation type.)
	Check("alpha7: FirstAnim and ScreenFlash not read", AnimTypeClass::FindIndex("A7OLDBALL") == -1
		&& Library::Alpha2::Nuke_Screen_Flash(self));
	Library::Clear();
}

// Type=PsychicDominator makes a Dominator clone, its warhead Warhead=.
void TestDominator()
{
	SuperWeaponTypeClass * const dominator = new SuperWeaponTypeClass("A7DOM"); // never deleted
	CCINIClass ini;
	ini.WriteString("A7DOM", "Type", "PsychicDominator");
	ini.WriteString("A7DOM", "Warhead", "A7DOMWH");
	ini.WriteString("A7DOM", "DomWarhead", "A7OLDWH");
	RulesClass & rules = *RulesClass::Instance;
	WarheadTypeClass * const saved = rules.DominatorWarhead;
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(dominator, &ini);
	Check("alpha6: Type=PsychicDominator is the original's", !Library::Alpha2::Is_Dominator_Clone(dominator));
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(dominator, &ini);
	Check("alpha7: a Dominator clone", Library::Alpha2::Is_Dominator_Clone(dominator));
	Library::Alpha2::Start_Dominator(dominator);
	Library::Alpha2::Swap_Dominator_Rules(true);
	bool const warhead = rules.DominatorWarhead == WarheadTypeClass::FindOrAllocate("A7DOMWH");
	Library::Alpha2::Swap_Dominator_Rules(false);
	Check("alpha7: Warhead read, DomWarhead not", warhead && rules.DominatorWarhead == saved);
	// A clone without the lighting keys lights as gamemd (the map's level).
	SuperWeaponTypeClass * const plain = new SuperWeaponTypeClass("A7DOMPLAIN"); // never deleted
	ini.WriteString("A7DOMPLAIN", "Type", "PsychicDominator");
	Library::Read_Super_Weapon_Type(plain, &ini);
	ScenarioClass & scenario = *ScenarioClass::Instance;
	int const level = scenario.DominatorLighting.Level;
	scenario.DominatorLighting.Level = 7;
	Library::Alpha2::Start_Dominator(plain);
	LightingStruct const * const lit = Library::Alpha2::Dominator_Lighting();
	Check("alpha7: a clone without LightLevel takes the map's", lit != nullptr && lit->Level == 7);
	scenario.DominatorLighting.Level = level;
	Library::Alpha2::Start_Dominator(nullptr);
	Library::Clear();
}

// DropInf and DropInfNum for a paradrop clone (still Type=NewParaDrop);
// Type=SpyPlane for a spy plane clone.
void TestParaDropAndSpyPlane()
{
	SuperWeaponTypeClass * const drop = new SuperWeaponTypeClass("A7DROP"); // never deleted
	SuperWeaponTypeClass * const spy = new SuperWeaponTypeClass("A7SPY");
	SuperWeaponTypeClass * const oldSpy = new SuperWeaponTypeClass("A7OLDSPY");
	CCINIClass ini;
	ini.WriteString("A7DROP", "Type", "NewParaDrop");
	ini.WriteString("A7DROP", "DropInfNum", "4");
	ini.WriteString("A7DROP", "ParaDropNum", "9");
	ini.WriteString("A7SPY", "Type", "SpyPlane");
	ini.WriteString("A7OLDSPY", "Type", "NewSpyPlane");
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(drop, &ini);
	Library::Read_Super_Weapon_Type(spy, &ini);
	Library::Read_Super_Weapon_Type(oldSpy, &ini);
	Library::Alpha1::ParaDropClone const * const clone = Library::Alpha1::Para_Drop_Clone(drop);
	Check("alpha7: DropInfNum read, ParaDropNum not", clone != nullptr && clone->Numbers.Count == 1
		&& clone->Numbers.Items[0] == 4);
	Check("alpha7: Type=SpyPlane a spy plane clone, NewSpyPlane none", Library::Alpha3::Is_Spy_Plane_Clone(spy)
		&& !Library::Alpha3::Is_Spy_Plane_Clone(oldSpy));
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(spy, &ini);
	Check("alpha6: Type=SpyPlane is the original's", !Library::Alpha3::Is_Spy_Plane_Clone(spy));
	Library::Clear();
}

// AITargetingType: CE's default 0 leaves a clone to the AI's handling of
// its own type; a NewParaDrop clone 5, the paradrops' target (1.08: 6).
void TestAITargeting()
{
	SuperWeaponTypeClass * const storm = new SuperWeaponTypeClass("A7AISTORM"); // never deleted
	SuperWeaponTypeClass * const drop = new SuperWeaponTypeClass("A7AIDROP");
	SuperWeaponTypeClass * const aimed = new SuperWeaponTypeClass("A7AIAIMED");
	CCINIClass ini;
	ini.WriteString("A7AISTORM", "Type", "LightningStorm");
	ini.WriteString("A7AIDROP", "Type", "NewParaDrop");
	ini.WriteString("A7AIAIMED", "Type", "MultiMissile");
	ini.WriteString("A7AIAIMED", "AITargetingType", "5");
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Library::Read_Super_Weapon_Type(drop, &ini);
	Library::Read_Super_Weapon_Type(aimed, &ini);
	Check("alpha7: a clone without AITargetingType left to the AI's own handling",
		Library::Alpha3::AI_Kind(storm) == -1);
	Check("alpha7: a NewParaDrop clone aimed as the paradrops", Library::Alpha3::AI_Kind(drop) == 5);
	Check("alpha7: AITargetingType=5 aims as the paradrops", Library::Alpha3::AI_Kind(aimed) == 5);
	Library::Clear();
	ini.WriteString("A7AISTORM", "Type", "NewLightningStorm");
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Library::Read_Super_Weapon_Type(aimed, &ini);
	Check("alpha6: a clone without the key aimed as the nuke (1)", Library::Alpha3::AI_Kind(storm) == 0);
	Library::Clear();
}

// Type=IonCannon: a clone in series 7 only; the AI leaves it without an
// AITargetingType.
void TestIonCannon()
{
	SuperWeaponTypeClass * const ion = new SuperWeaponTypeClass("A7ION"); // never deleted
	SuperWeaponTypeClass * const aimed = new SuperWeaponTypeClass("A7IONAIMED");
	CCINIClass ini;
	ini.WriteString("A7ION", "Type", "ioncannon");
	ini.WriteString("A7IONAIMED", "Type", "IonCannon");
	ini.WriteString("A7IONAIMED", "AITargetingType", "1");
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(ion, &ini);
	Check("alpha6: Type=IonCannon nothing", !Library::Alpha7::Is_Ion_Cannon(ion));
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(ion, &ini);
	Library::Read_Super_Weapon_Type(aimed, &ini);
	Check("alpha7: Type=IonCannon (any case) an ion cannon", Library::Alpha7::Is_Ion_Cannon(ion));
	Check("alpha7: the AI leaves it without AITargetingType", Library::Alpha3::AI_Kind(ion) == -1);
	Check("alpha7: AITargetingType=1 aims it as the nuke", Library::Alpha3::AI_Kind(aimed) == 0);
	ini.WriteString("A7ION", "Type", "MultiMissile");
	Library::Read_Super_Weapon_Type(ion, &ini);
	Check("a later read with another Type: no longer one", !Library::Alpha7::Is_Ion_Cannon(ion));
	Library::Clear();
	Check("cleared", !Library::Alpha7::Is_Ion_Cannon(aimed));
}

// LStormText2: the approaching storm's text, series 7 only.
void TestStormText2()
{
	SuperWeaponTypeClass * const storm = new SuperWeaponTypeClass("A7TEXTSTORM"); // never deleted
	CCINIClass ini;
	ini.WriteString("A7TEXTSTORM", "Type", "LightningStorm");
	ini.WriteString("A7TEXTSTORM", "LStormText2", "A7_COMING");
	ini.WriteString("A7TEXTSTORM", "LStormText", "A7_HERE");
	LightningStorm::Clear();
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Library::Alpha5::Start_Storm(storm);
	Check("the clone's approaching text", std::strcmp(Library::Alpha5::Storm_Text2("TXT_LIGHTNING_STORM_APPROACHING"),
		"A7_COMING") == 0);
	Check("and its storm text", std::strcmp(Library::Alpha5::Storm_Text("TXT_LIGHTNING_STORM"), "A7_HERE") == 0);
	Library::Alpha5::Start_Storm(nullptr);
	Check("no run: gamemd's", std::strcmp(Library::Alpha5::Storm_Text2("TXT_LIGHTNING_STORM_APPROACHING"),
		"TXT_LIGHTNING_STORM_APPROACHING") == 0);
	LightningStorm::Clear();
	Library::Clear();
	ini.WriteString("A7TEXTSTORM", "Type", "NewLightningStorm");
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(storm, &ini);
	Library::Alpha5::Start_Storm(storm);
	Check("alpha6: LStormText2 not read", std::strcmp(Library::Alpha5::Storm_Text2("TXT_LIGHTNING_STORM_APPROACHING"),
		"TXT_LIGHTNING_STORM_APPROACHING") == 0);
	Library::Alpha5::Start_Storm(nullptr);
	LightningStorm::Clear();
	Library::Clear();
}

// NukeDamage: the rules' AtomDamage while a clone's payload strikes.
void TestNukeDamage()
{
	SuperWeaponTypeClass * const nuke = new SuperWeaponTypeClass("A7DAMAGENUKE"); // never deleted
	SuperWeaponTypeClass * const plain = new SuperWeaponTypeClass("A7PLAINNUKE");
	CCINIClass ini;
	ini.WriteString("A7DAMAGENUKE", "Type", "MultiMissile");
	ini.WriteString("A7DAMAGENUKE", "NukeDamage", "4321");
	ini.WriteString("A7PLAINNUKE", "Type", "MultiMissile");
	RulesClass & rules = *RulesClass::Instance;
	int const saved = rules.AtomDamage;
	rules.AtomDamage = 1000;
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(nuke, &ini);
	Library::Read_Super_Weapon_Type(plain, &ini);
	int payload = 0; // a bullet's address only: the tags keep pointers
	int other = 0;
	BulletClass const * const bullet = reinterpret_cast<BulletClass const *>(&payload);
	BulletClass const * const untagged = reinterpret_cast<BulletClass const *>(&other);
	Library::Alpha2::Tag_Nuke(bullet, nuke->ArrayIndex, true);
	Library::Alpha7::Swap_Atom_Damage(bullet, true);
	bool const in = rules.AtomDamage == 4321;
	Library::Alpha7::Swap_Atom_Damage(bullet, false);
	Check("the clone's NukeDamage in, then back", in && rules.AtomDamage == 1000);
	Library::Alpha2::Tag_Nuke(bullet, plain->ArrayIndex, true);
	Library::Alpha7::Swap_Atom_Damage(bullet, true);
	Check("a clone without it: the rules'", rules.AtomDamage == 1000);
	Library::Alpha7::Swap_Atom_Damage(bullet, false);
	Library::Alpha7::Swap_Atom_Damage(untagged, true);
	Check("another bullet: the rules'", rules.AtomDamage == 1000);
	Library::Alpha7::Swap_Atom_Damage(untagged, false);
	Library::Alpha2::Untag_Nuke(bullet);
	Library::Clear();
	rules.AtomDamage = saved;
}

} // namespace

int main()
{
	static World world;
	TestSeries();
	TestStorm();
	TestNuke();
	TestDominator();
	TestParaDropAndSpyPlane();
	TestAITargeting();
	TestIonCannon();
	TestStormText2();
	TestNukeDamage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
