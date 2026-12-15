// Library Delta 4 (Phobos 0.4 and 0.4.0.1), shields
// (src/library/delta2shields.cpp by Delta_Series()) on the wave 10a world:
// InheritArmorFromTechno=; ReceivedDamage.Minimum=/Maximum= and the
// warhead's Shield.ReceivedDamage.* with its multipliers, the blow past a
// broken shield still counted from before the limits;
// SelfHealing.RestartInCombat= with its delay (and the warhead's
// override); Shield.Penetrate.Types= and Shield.Break.Types= in place of
// Shield.AffectTypes=; Shield.RemoveAll= (and its replacement with
// ReplaceOnly=); a timed Shield.SelfHealing.Rate= moving the running timer
// as far through as it was, Shield.SelfHealing.RestartTimer= (0.4's name)
// starting it again; Delta 3 left as it was. The hit flash, the condition
// thresholds' pips and animations are checked by the code review.
#include "w10a_world.h"
#include "fakes.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include <cstdio>
#include <memory>

using namespace W10a;

namespace {

// A unit on the ground layer (the shield's update asks for the layer).
struct Tank : FakeUnit {
	Layer InWhichLayer() const override { return Layer::Ground; }
};

void Place(Tank & unit, UnitTypeClass & type, HouseClass * owner, int x, int y)
{
	unit.Type = &type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Test(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 1000;
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & plated = *new UnitTypeClass("D4HPLATE");   // kept
	UnitTypeClass & inherits = *new UnitTypeClass("D4HINHERIT"); // kept
	UnitTypeClass & capped = *new UnitTypeClass("D4HCAPPED");  // kept
	UnitTypeClass & healer = *new UnitTypeClass("D4HHEALER");  // kept
	UnitTypeClass & steady = *new UnitTypeClass("D4HSTEADY");  // kept
	UnitTypeClass & bare = *new UnitTypeClass("D4HBARE");      // kept
	WarheadTypeClass & gun = *new WarheadTypeClass("D4HGUN");       // kept
	WarheadTypeClass & limit = *new WarheadTypeClass("D4HLIMIT");   // kept
	WarheadTypeClass & calm = *new WarheadTypeClass("D4HCALM");     // kept
	WarheadTypeClass & pierce = *new WarheadTypeClass("D4HPIERCE"); // kept
	WarheadTypeClass & smash = *new WarheadTypeClass("D4HSMASH");   // kept
	WarheadTypeClass & wipe = *new WarheadTypeClass("D4HWIPE");     // kept
	WarheadTypeClass & swap = *new WarheadTypeClass("D4HSWAP");     // kept
	WarheadTypeClass & slow = *new WarheadTypeClass("D4HSLOW");     // kept
	WarheadTypeClass & anew = *new WarheadTypeClass("D4HANEW");     // kept
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D4HPLATE");
	ini.WriteString("ShieldTypes", "1", "D4HSKIN");
	ini.WriteString("ShieldTypes", "2", "D4HCAP");
	ini.WriteString("ShieldTypes", "3", "D4HMEND");
	ini.WriteString("ShieldTypes", "4", "D4HSTILL");
	ini.WriteString("ShieldTypes", "5", "D4HSPARE");
	ini.WriteString("D4HPLATE", "Strength", "100");
	ini.WriteString("D4HPLATE", "Armor", "heavy");
	ini.WriteString("D4HSKIN", "Strength", "100");
	ini.WriteString("D4HSKIN", "Armor", "heavy");
	ini.WriteString("D4HSKIN", "InheritArmorFromTechno", "yes");
	ini.WriteString("D4HCAP", "Strength", "100");
	ini.WriteString("D4HCAP", "ReceivedDamage.Minimum", "30");
	ini.WriteString("D4HCAP", "ReceivedDamage.Maximum", "10");
	ini.WriteString("D4HMEND", "Strength", "100");
	ini.WriteString("D4HMEND", "SelfHealing", "10");
	ini.WriteString("D4HMEND", "SelfHealing.Rate", "1.0"); // 900 frames
	ini.WriteString("D4HMEND", "SelfHealing.RestartInCombatDelay", "50");
	ini.WriteString("D4HSTILL", "Strength", "100");
	ini.WriteString("D4HSTILL", "SelfHealing", "10");
	ini.WriteString("D4HSTILL", "SelfHealing.Rate", "1.0");
	ini.WriteString("D4HSTILL", "SelfHealing.RestartInCombat", "no");
	ini.WriteString("D4HSPARE", "Strength", "60");
	ini.WriteString("D4HPLATE", "ConditionYellow", "0.9");
	ini.WriteString("D4HPLATE", "ShieldType", "D4HPLATE");
	ini.WriteString("D4HINHERIT", "ShieldType", "D4HSKIN");
	ini.WriteString("D4HCAPPED", "ShieldType", "D4HCAP");
	ini.WriteString("D4HHEALER", "ShieldType", "D4HMEND");
	ini.WriteString("D4HSTEADY", "ShieldType", "D4HSTILL");
	ini.WriteString("D4HLIMIT", "Shield.ReceivedDamage.Maximum", "20");
	ini.WriteString("D4HLIMIT", "Shield.ReceivedDamage.MaxMultiplier", "0.5");
	ini.WriteString("D4HLIMIT", "Shield.ReceivedDamage.Minimum", "0");
	ini.WriteString("D4HCALM", "Shield.SelfHealing.RestartInCombat", "no");
	ini.WriteString("D4HPIERCE", "Shield.Penetrate", "yes");
	ini.WriteString("D4HPIERCE", "Shield.Penetrate.Types", "D4HSKIN");
	ini.WriteString("D4HSMASH", "Shield.Break", "yes");
	ini.WriteString("D4HSMASH", "Shield.AffectTypes", "D4HSKIN");
	ini.WriteString("D4HSMASH", "Shield.Break.Types", "D4HPLATE");
	ini.WriteString("D4HWIPE", "Shield.RemoveAll", "yes");
	ini.WriteString("D4HSWAP", "Shield.RemoveAll", "yes");
	ini.WriteString("D4HSWAP", "Shield.AttachTypes", "D4HSPARE");
	ini.WriteString("D4HSWAP", "Shield.ReplaceOnly", "yes");
	ini.WriteString("D4HSLOW", "Shield.SelfHealing.Duration", "10000");
	ini.WriteString("D4HSLOW", "Shield.SelfHealing.Rate", "2.0"); // 1800 frames
	ini.WriteString("D4HANEW", "Shield.SelfHealing.Duration", "10000");
	ini.WriteString("D4HANEW", "Shield.SelfHealing.Rate", "2.0");
	ini.WriteString("D4HANEW", "Shield.SelfHealing.RestartTimer", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta2::Read_Shield_Types(&ini);
		for (UnitTypeClass * type : {&plated, &inherits, &capped, &healer, &steady, &bare}) {
			Library::Read_Techno_Type(type, &ini);
		}
		for (WarheadTypeClass * warhead : {&gun, &limit, &calm, &pierce, &smash, &wipe, &swap, &slow, &anew}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	read(Library::Id::Delta4);

	// InheritArmorFromTechno=: the techno's armor through a standing shield.
	Tank plate;
	Place(plate, plated, house.get(), 5, 5);
	Tank skin;
	Place(skin, inherits, house.get(), 5, 6);
	Library::Delta2::Update_Shield(&plate);
	Library::Delta2::Update_Shield(&skin);
	int const heavy = Library::Delta2::Armor_Of(&plate, 0, &gun);
	Check("the shield's armor", heavy != 0);
	CheckIs("InheritArmorFromTechno: the techno's", Library::Delta2::Armor_Of(&skin, 0, &gun), 0);

	// ReceivedDamage.Minimum=30, .Maximum=10 (the maximum holds last):
	// 10 a blow; the warhead's own maximum 20 times 0.5 and minimum 0.
	Tank cap;
	Place(cap, capped, house.get(), 6, 5);
	Library::Delta2::Update_Shield(&cap);
	int damage = 40;
	Check("ReceivedDamage: 10 taken", Library::Delta2::Shield_Takes(&cap, &damage, 0, &gun, false) && damage == 0
		&& Library::Delta2::Shield_Strength(&cap) == 90);
	damage = 5;
	Library::Delta2::Shield_Takes(&cap, &damage, 0, &gun, false);
	CheckIs("ReceivedDamage: a small blow held to the limits", Library::Delta2::Shield_Strength(&cap), 80);
	damage = 40;
	Library::Delta2::Shield_Takes(&cap, &damage, 0, &limit, false);
	CheckIs("Shield.ReceivedDamage.Maximum=20 times 0.5", Library::Delta2::Shield_Strength(&cap), 70);
	// Broken by a held blow: what passes counts from the whole blow.
	for (int i = 0; i < 6; ++i) {
		damage = 40;
		Library::Delta2::Shield_Takes(&cap, &damage, 0, &gun, false);
	}
	CheckIs("six more blows: 10 left", Library::Delta2::Shield_Strength(&cap), 10);
	damage = 40;
	Check("broken: 40 less the 10 it had goes on", !Library::Delta2::Shield_Takes(&cap, &damage, 0, &gun, false)
		&& damage == 30 && Library::Delta2::Shield_Strength(&cap) == 0);

	// SelfHealing.RestartInCombat= (yes) with a 50-frame delay: a hit at
	// frame 1400 puts the next heal at 1400 + 50 + 900.
	Tank heal;
	Place(heal, healer, house.get(), 7, 5);
	Library::Delta2::Update_Shield(&heal);
	damage = 30;
	Library::Delta2::Shield_Takes(&heal, &damage, 0, &gun, false);
	Unsorted::CurrentFrame = 1400;
	damage = 10;
	Library::Delta2::Shield_Takes(&heal, &damage, 0, &gun, false);
	CheckIs("hit twice: 60", Library::Delta2::Shield_Strength(&heal), 60);
	Unsorted::CurrentFrame = 1900;
	Library::Delta2::Update_Shield(&heal);
	CheckIs("the first timer's end: no heal", Library::Delta2::Shield_Strength(&heal), 60);
	Unsorted::CurrentFrame = 2349;
	Library::Delta2::Update_Shield(&heal);
	CheckIs("a frame early: none", Library::Delta2::Shield_Strength(&heal), 60);
	Unsorted::CurrentFrame = 2350;
	Library::Delta2::Update_Shield(&heal);
	CheckIs("restarted after the delay: healed", Library::Delta2::Shield_Strength(&heal), 70);
	// The warhead's Shield.SelfHealing.RestartInCombat=no: the timer runs.
	Unsorted::CurrentFrame = 2400;
	damage = 10;
	Library::Delta2::Shield_Takes(&heal, &damage, 0, &calm, false);
	Unsorted::CurrentFrame = 3250;
	Library::Delta2::Update_Shield(&heal);
	CheckIs("not restarted by that warhead: healed on time", Library::Delta2::Shield_Strength(&heal), 70);
	// SelfHealing.RestartInCombat=no on the type.
	Unsorted::CurrentFrame = 1000;
	Tank still;
	Place(still, steady, house.get(), 8, 5);
	Library::Delta2::Update_Shield(&still);
	damage = 30;
	Library::Delta2::Shield_Takes(&still, &damage, 0, &gun, false);
	Unsorted::CurrentFrame = 1800;
	damage = 10;
	Library::Delta2::Shield_Takes(&still, &damage, 0, &gun, false);
	Unsorted::CurrentFrame = 1900;
	Library::Delta2::Update_Shield(&still);
	CheckIs("RestartInCombat=no: healed on time", Library::Delta2::Shield_Strength(&still), 70);

	// Shield.Penetrate.Types=: only the listed type is passed.
	damage = 10;
	Check("Penetrate.Types: not this type", Library::Delta2::Shield_Takes(&plate, &damage, 0, &pierce, false)
		&& damage == 0);
	CheckIs("... its armor still the shield's", Library::Delta2::Armor_Of(&plate, 0, &pierce), heavy);
	damage = 10;
	Check("Penetrate.Types: the listed type passed", !Library::Delta2::Shield_Takes(&skin, &damage, 0, &pierce, false)
		&& damage == 10);
	// Shield.Break.Types= in place of Shield.AffectTypes=.
	damage = 5;
	Check("Break.Types: the listed type broken", !Library::Delta2::Shield_Takes(&plate, &damage, 0, &smash, false)
		&& Library::Delta2::Shield_Strength(&plate) == 0);
	int const skinBefore = Library::Delta2::Shield_Strength(&skin);
	damage = 5;
	Library::Delta2::Shield_Takes(&skin, &damage, 0, &smash, false);
	Check("... the AffectTypes= one only damaged", Library::Delta2::Shield_Strength(&skin) > 0
		&& Library::Delta2::Shield_Strength(&skin) < skinBefore);

	// Shield.RemoveAll=: any type gone; with ReplaceOnly= the first
	// attached type in its place.
	Library::Delta2::Shield_Warhead_Hit(&wipe, &skin);
	Library::Delta2::Update_Shield(&skin);
	CheckIs("RemoveAll: none", Library::Delta2::Shield_Strength(&skin), -1);
	Library::Delta2::Shield_Warhead_Hit(&swap, &cap);
	CheckIs("RemoveAll with ReplaceOnly: replaced", Library::Delta2::Shield_Strength(&cap), 60);

	// A timed Shield.SelfHealing.Rate=2.0 halfway through a 900-frame
	// timer: halfway through 1800 (Phobos 0.4); RestartTimer=: anew.
	Unsorted::CurrentFrame = 1000;
	Tank slowed;
	Place(slowed, steady, house.get(), 9, 5);
	Library::Delta2::Update_Shield(&slowed);
	damage = 30;
	Library::Delta2::Shield_Takes(&slowed, &damage, 0, &gun, false);
	Unsorted::CurrentFrame = 1450;
	Library::Delta2::Shield_Warhead_Hit(&slow, &slowed);
	Unsorted::CurrentFrame = 2349;
	Library::Delta2::Update_Shield(&slowed);
	CheckIs("in proportion: not yet", Library::Delta2::Shield_Strength(&slowed), 70);
	Unsorted::CurrentFrame = 2350;
	Library::Delta2::Update_Shield(&slowed);
	CheckIs("in proportion: 1450 + 900", Library::Delta2::Shield_Strength(&slowed), 80);
	Unsorted::CurrentFrame = 1000;
	Tank restarted;
	Place(restarted, steady, house.get(), 9, 6);
	Library::Delta2::Update_Shield(&restarted);
	damage = 30;
	Library::Delta2::Shield_Takes(&restarted, &damage, 0, &gun, false);
	Unsorted::CurrentFrame = 1450;
	Library::Delta2::Shield_Warhead_Hit(&anew, &restarted);
	Unsorted::CurrentFrame = 3249;
	Library::Delta2::Update_Shield(&restarted);
	CheckIs("RestartTimer: not yet", Library::Delta2::Shield_Strength(&restarted), 70);
	Unsorted::CurrentFrame = 3250;
	Library::Delta2::Update_Shield(&restarted);
	CheckIs("RestartTimer: 1450 + 1800", Library::Delta2::Shield_Strength(&restarted), 80);

	// Delta 3: none of it.
	read(Library::Id::Delta3);
	Unsorted::CurrentFrame = 1000;
	Tank old;
	Place(old, capped, house.get(), 4, 4);
	Library::Delta2::Update_Shield(&old);
	damage = 40;
	Library::Delta2::Shield_Takes(&old, &damage, 0, &gun, false);
	CheckIs("Delta3: no ReceivedDamage limits", Library::Delta2::Shield_Strength(&old), 60);
	Tank oldSkin;
	Place(oldSkin, inherits, house.get(), 4, 5);
	Library::Delta2::Update_Shield(&oldSkin);
	Check("Delta3: no InheritArmorFromTechno", Library::Delta2::Armor_Of(&oldSkin, 0, &gun) != 0);
	Library::Delta2::Shield_Warhead_Hit(&wipe, &oldSkin);
	Check("Delta3: no RemoveAll", Library::Delta2::Shield_Strength(&oldSkin) == 100);
	for (Tank * each : {&plate, &skin, &cap, &heal, &still, &slowed, &restarted, &old, &oldSkin}) {
		Library::Delta2::Forget_Shield(each);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	LightSourceClass::LightingEnabled = false;
	Test(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
