// Library Delta 4 (Phobos 0.4 to 0.4.0.1): attached effects. Types from
// [AttachEffectTypes]; a warhead's attaching (refreshing, cumulative
// limits) and removing (by type and group, the cumulative counts); the
// countdown; a TechnoType's own (initial, renewal and recreation delays);
// Powered=; the discard conditions; the penetration of the Iron Curtain
// and force shield; the products (firepower, speed, ROF through Gamma 4's,
// armour by warhead), weapon range, crit chance, cloaking, disabled
// weapons (and an open-topped transport's), weapon filters, revenge
// weapons (fired through Delta 4's Revenge), reflected damage, tints, the
// animation and the expire weapons (at expiry and at death). The calls in
// TechnoClass's functions and Delta 2's Detonated are checked by the code
// review.

#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace Library {
namespace Delta3 {
extern void (*Detonation)(WarheadTypeClass *, int, TechnoClass *, TechnoClass *);
} // namespace Delta3
} // namespace Library

using namespace W10a;

namespace {

struct Mover : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool Moving = false;
};

struct Hit : FakeUnit
{
	int Taken = 0;
	WarheadTypeClass * By = nullptr;
	ObjectClass * From = nullptr;
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass * attacker, bool, bool, HouseClass *) override
	{
		Taken += *damage;
		By = warhead;
		From = attacker;
		return DamageState::Unaffected;
	}
};

// What Detonate_On was asked to do.
struct Asked
{
	WarheadTypeClass * Warhead;
	int Damage;
	TechnoClass * Target;
	TechnoClass * Firer;
};
std::vector<Asked> asked;

void Record(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer)
{
	asked.push_back(Asked{warhead, damage, target, firer});
}

void Write(CCINIClass & ini, char const * section, char const * key, char const * value)
{
	ini.WriteString(section, key, value);
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	Unsorted::CurrentFrame = 100;
	Game::IsActive = true;
	CCINIClass rules;
	char const * const list[] = {"D4AEBUFF", "D4AESTACK", "D4AEPOWER", "D4AEMOVE", "D4AEENTRY", "D4AEDRAIN",
		"D4AECLOAK", "D4AEDECLOAK", "D4AEDISABLE", "D4AEREFLECT", "D4AEREVENGE", "D4AECURTAIN", "D4AEPEN", "D4AEOWN",
		"D4AERANGE", "D4AEANIM", "D4AELISTED", "D4AEEXPIRE", "D4AEDEATH"};
	for (int i = 0; i < static_cast<int>(sizeof(list) / sizeof(list[0])); ++i) {
		char key[8];
		std::snprintf(key, sizeof(key), "%d", i);
		Write(rules, "AttachEffectTypes", key, list[i]);
	}
	Write(rules, "D4AEBUFF", "Duration", "10");
	Write(rules, "D4AEBUFF", "FirepowerMultiplier", "2.0");
	Write(rules, "D4AEBUFF", "SpeedMultiplier", "1.5");
	Write(rules, "D4AEBUFF", "ROFMultiplier", "0.5");
	Write(rules, "D4AEBUFF", "ROFMultiplier.ApplyOnCurrentTimer", "no");
	Write(rules, "D4AEBUFF", "ArmorMultiplier", "2.0");
	Write(rules, "D4AEBUFF", "ArmorMultiplier.DisallowWarheads", "D4AEPIERCE");
	Write(rules, "D4AEBUFF", "WeaponRange.Multiplier", "2.0");
	Write(rules, "D4AEBUFF", "WeaponRange.ExtraRange", "1.0");
	Write(rules, "D4AEBUFF", "WeaponRange.DisallowWeapons", "D4AESHORT");
	Write(rules, "D4AEBUFF", "Crit.Multiplier", "2.0");
	Write(rules, "D4AEBUFF", "Crit.ExtraChance", "10%");
	Write(rules, "D4AEBUFF", "Tint.Color", "255,0,0");
	Write(rules, "D4AEBUFF", "Tint.Intensity", "0.5");
	Write(rules, "D4AEBUFF", "Groups", "buffs");
	Write(rules, "D4AESTACK", "Duration", "20");
	Write(rules, "D4AESTACK", "Cumulative", "yes");
	Write(rules, "D4AESTACK", "Cumulative.MaxCount", "3");
	Write(rules, "D4AESTACK", "Groups", "BUFFS, OTHER");
	Write(rules, "D4AEPOWER", "Duration", "-1");
	Write(rules, "D4AEPOWER", "Powered", "yes");
	Write(rules, "D4AEPOWER", "FirepowerMultiplier", "3.0");
	Write(rules, "D4AEMOVE", "Duration", "-1");
	Write(rules, "D4AEMOVE", "DiscardOn", "move");
	Write(rules, "D4AEENTRY", "Duration", "-1");
	Write(rules, "D4AEENTRY", "DiscardOn", "entry, firing");
	Write(rules, "D4AEDRAIN", "Duration", "-1");
	Write(rules, "D4AEDRAIN", "DiscardOn", "drain");
	Write(rules, "D4AECLOAK", "Duration", "5");
	Write(rules, "D4AECLOAK", "Cloakable", "yes");
	Write(rules, "D4AEDECLOAK", "Duration", "5");
	Write(rules, "D4AEDECLOAK", "ForceDecloak", "yes");
	Write(rules, "D4AEDISABLE", "Duration", "5");
	Write(rules, "D4AEDISABLE", "DisableWeapons", "yes");
	Write(rules, "D4AEREFLECT", "Duration", "-1");
	Write(rules, "D4AEREFLECT", "ReflectDamage", "yes");
	Write(rules, "D4AEREFLECT", "ReflectDamage.Multiplier", "50%");
	Write(rules, "D4AEREFLECT", "ReflectDamage.Warhead", "D4AEREFWH");
	Write(rules, "D4AEREVENGE", "Duration", "-1");
	Write(rules, "D4AEREVENGE", "RevengeWeapon", "D4AEREVWPN");
	Write(rules, "D4AEREVENGE", "RevengeWeapon.AffectsHouses", "enemies");
	Write(rules, "D4AECURTAIN", "Duration", "10");
	Write(rules, "D4AEPEN", "Duration", "10");
	Write(rules, "D4AEPEN", "PenetratesIronCurtain", "yes");
	Write(rules, "D4AEPEN", "PenetratesForceShield", "no");
	Write(rules, "D4AEOWN", "Duration", "3");
	Write(rules, "D4AERANGE", "Duration", "-1");
	Write(rules, "D4AERANGE", "DiscardOn", "inrange");
	Write(rules, "D4AERANGE", "DiscardOn.RangeOverride", "2.0");
	Write(rules, "D4AELISTED", "Duration", "6");
	Write(rules, "D4AEEXPIRE", "Duration", "2");
	Write(rules, "D4AEEXPIRE", "ExpireWeapon", "D4AEEXPWPN");
	Write(rules, "D4AEDEATH", "Duration", "-1");
	Write(rules, "D4AEDEATH", "ExpireWeapon", "D4AEEXPWPN");
	Write(rules, "D4AEDEATH", "ExpireWeapon.TriggerOn", "death");
	Write(rules, "D4AEANIM", "Duration", "-1");
	Write(rules, "D4AEANIM", "Animation", "D4AEPIC");
	Write(rules, "D4AEANIM", "Animation.HideIfAttachedWith", "D4AEBUFF");
	Write(rules, "D4AEANIM", "Powered", "yes");
	Write(rules, "D4AEANIM", "Animation.OfflineAction", "Paused");

	auto const warhead = [&](char const * name) { return WarheadTypeClass::FindOrAllocate(name); };
	WarheadTypeClass & buffs = *warhead("D4AEWH");
	Write(rules, "D4AEWH", "AttachEffect.AttachTypes", "D4AEBUFF, D4AESTACK");
	Write(rules, "D4AEWH", "AttachEffect.DurationOverrides", "10, 7");
	WarheadTypeClass & remove = *warhead("D4AEREMOVE");
	Write(rules, "D4AEREMOVE", "AttachEffect.RemoveTypes", "D4AESTACK");
	Write(rules, "D4AEREMOVE", "AttachEffect.CumulativeRemoveMinCounts", "2");
	Write(rules, "D4AEREMOVE", "AttachEffect.CumulativeRemoveMaxCounts", "1");
	WarheadTypeClass & group = *warhead("D4AEREMGRP");
	Write(rules, "D4AEREMGRP", "AttachEffect.RemoveGroups", "buffs");
	WarheadTypeClass & pierce = *warhead("D4AEPIERCE");
	WarheadTypeClass & suppress = *warhead("D4AESUPP");
	Write(rules, "D4AESUPP", "SuppressReflectDamage", "yes");
	WarheadTypeClass & refwh = *warhead("D4AEREFWH");
	WarheadTypeClass & remexp = *warhead("D4AEREMEXP");
	Write(rules, "D4AEREMEXP", "AttachEffect.RemoveTypes", "D4AEEXPIRE");
	// The expire weapon's warhead: an explosion to count.
	WarheadTypeClass & boom = *warhead("D4AEBOOMWH");
	AnimTypeClass & blast = *AnimTypeClass::FindOrAllocate("D4AEBOOM");
	blast.End = 4;
	blast.LoopEnd = 4;
	boom.AnimList.AddItem(&blast);
	// One warhead each for the rest.
	char const * const singles[] = {"D4AEPOWER", "D4AEMOVE", "D4AEENTRY", "D4AEDRAIN", "D4AECLOAK", "D4AEDECLOAK",
		"D4AEDISABLE", "D4AEREFLECT", "D4AEREVENGE", "D4AECURTAIN", "D4AEPEN", "D4AEOWN", "D4AERANGE", "D4AEANIM",
		"D4AEEXPIRE", "D4AEDEATH"};
	WarheadTypeClass * single[sizeof(singles) / sizeof(singles[0])];
	for (std::size_t i = 0; i < sizeof(singles) / sizeof(singles[0]); ++i) {
		char name[0x20];
		std::snprintf(name, sizeof(name), "%sWH", singles[i]);
		single[i] = warhead(name);
		Write(rules, name, "AttachEffect.AttachTypes", singles[i]);
	}
	auto const by = [&](char const * type) -> WarheadTypeClass & {
		for (std::size_t i = 0; i < sizeof(singles) / sizeof(singles[0]); ++i) {
			if (std::strcmp(singles[i], type) == 0) {
				return *single[i];
			}
		}
		return buffs;
	};
	WeaponTypeClass & weapon = *WeaponTypeClass::FindOrAllocate("D4AEGUN");
	weapon.Warhead = &buffs;
	WeaponTypeClass & shortGun = *WeaponTypeClass::FindOrAllocate("D4AESHORT");
	WeaponTypeClass & revenge = *WeaponTypeClass::FindOrAllocate("D4AEREVWPN");
	revenge.Warhead = &refwh;
	revenge.Damage = 30;
	WeaponTypeClass & expire = *WeaponTypeClass::FindOrAllocate("D4AEEXPWPN");
	expire.Warhead = &boom;
	expire.Damage = 10;
	WeaponTypeClass & needs = *WeaponTypeClass::FindOrAllocate("D4AEREQ");
	Write(rules, "D4AEREQ", "AttachEffect.RequiredTypes", "D4AEBUFF");
	WeaponTypeClass & barred = *WeaponTypeClass::FindOrAllocate("D4AEDIS");
	Write(rules, "D4AEDIS", "AttachEffect.DisallowedGroups", "other");
	WeaponTypeClass & self = *WeaponTypeClass::FindOrAllocate("D4AESELF");
	Write(rules, "D4AESELF", "AttachEffect.RequiredTypes", "D4AEBUFF");
	Write(rules, "D4AESELF", "AttachEffect.CheckOnFirer", "yes");
	WeaponTypeClass & ignore = *WeaponTypeClass::FindOrAllocate("D4AEIGN");
	ignore.Warhead = &buffs;
	Write(rules, "D4AEIGN", "AttachEffect.RequiredTypes", "D4AEBUFF");
	Write(rules, "D4AEIGN", "AttachEffect.IgnoreFromSameSource", "yes");
	WeaponTypeClass & counted = *WeaponTypeClass::FindOrAllocate("D4AECNT");
	Write(rules, "D4AECNT", "AttachEffect.RequiredTypes", "D4AESTACK");
	Write(rules, "D4AECNT", "AttachEffect.RequiredMinCounts", "2");

	static UnitTypeClass unitType("D4AEUNIT");
	static UnitTypeClass ownerType("D4AEOWNER");
	Write(rules, "D4AEOWNER", "AttachEffect.AttachTypes", "D4AEOWN");
	Write(rules, "D4AEOWNER", "AttachEffect.InitialDelays", "1");
	Write(rules, "D4AEOWNER", "AttachEffect.Delays", "2");
	Write(rules, "D4AEOWNER", "AttachEffect.RecreationDelays", "4");
	static UnitTypeClass carrier("D4AECARRIER");
	carrier.OpenTopped = true;
	Write(rules, "D4AECARRIER", "OpenTopped.CheckTransportDisableWeapons", "yes");
	Write(rules, "D4AECARRIER", "OpenTopped.UseTransportRangeModifiers", "yes");

	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		for (WarheadTypeClass * each : {&buffs, &remove, &group, &pierce, &suppress, &refwh, &remexp, &boom}) {
			Library::Read_Warhead_Type(each, &rules);
		}
		for (WarheadTypeClass * each : single) {
			Library::Read_Warhead_Type(each, &rules);
		}
		for (WeaponTypeClass * each : {&weapon, &shortGun, &revenge, &needs, &barred, &self, &ignore, &counted}) {
			Library::Read_Weapon_Type(each, &rules);
		}
		for (UnitTypeClass * each : {&unitType, &ownerType, &carrier}) {
			Library::Read_Techno_Type(each, &rules);
		}
	};

	HouseClass ours;
	HouseClass theirs;
	ours.ArrayIndex = 0;
	theirs.ArrayIndex = 1;
	Hit friendly;
	friendly.Type = &unitType;
	friendly.Owner = &ours;
	friendly.IsAlive = true;
	Hit shooter;
	shooter.Type = &unitType;
	shooter.Owner = &theirs;
	shooter.IsAlive = true;
	Hit victim;
	victim.Type = &unitType;
	victim.Owner = &ours;
	victim.IsAlive = true;
	victim.IsOnMap = true;
	victim.InLimbo = false;
	Mover motor;
	victim.Locomotor = &motor;
	auto const hit = [&](WarheadTypeClass & with, TechnoClass * firer) {
		Library::Delta4::Warhead_Effect_Hit(&with, firer, firer != nullptr ? firer->Owner : nullptr, &victim);
	};
	auto const count = [&](TechnoClass const & techno, char const * name) {
		return Library::Delta4::Attached_Count(&techno, name);
	};
	auto const left = [&](char const * name) { return Library::Delta4::Attached_Left(&victim, name); };
	auto const tick = [&](TechnoClass & techno, int frames) {
		for (int i = 0; i < frames; ++i) {
			++Unsorted::CurrentFrame;
			Library::Delta4::Update_Attached(&techno);
		}
	};

	read(Library::Id::Delta3);
	Check("delta3: no warhead effects", !Library::Delta4::Warhead_Effects(&buffs));
	read(Library::Id::Delta4);
	Check("warhead effects", Library::Delta4::Warhead_Effects(&buffs) && Library::Delta4::Warhead_Effects(&remove)
		&& !Library::Delta4::Warhead_Effects(&pierce));

	// Attached, with the durations overridden.
	hit(buffs, &shooter);
	Check("attached", count(victim, "D4AEBUFF") == 1 && count(victim, "d4aestack") == 1);
	Check("durations", left("D4AEBUFF") == 10 && left("D4AESTACK") == 7);
	// The products.
	Check("firepower through Gamma 4", Library::Gamma4::Effect_Firepower(&victim) == 2.0);
	Check("speed through Gamma 4", Library::Gamma4::Effect_Speed(&victim) == 1.5);
	Check("rof through Gamma 4", Library::Gamma4::Effect_Rof(&victim, 100) == 50);
	Check("armor by warhead", Library::Delta4::Attached_Armor(&victim, &buffs) == 2.0
		&& Library::Delta4::Attached_Armor(&victim, &pierce) == 1.0);
	Check("range: doubled and a cell more", Library::Delta4::Attached_Range(&victim, &weapon, 512) == 1280);
	Check("range: a disallowed weapon", Library::Delta4::Attached_Range(&victim, &shortGun, 512) == 512);
	// Phobos 0.5 (Delta 6): Ares' ProjectileRange= (Gamma 6) takes the
	// weapon range modifiers too, unless ProjectileRange.ApplyModifiers=no.
	{
		BulletTypeClass & rocket = *new BulletTypeClass("D4AEROCKET"); // kept
		rocket.Ranged = true;
		CCINIClass ranges;
		ranges.WriteString(weapon.ID, "ProjectileRange", "2");
		ranges.WriteString(shortGun.ID, "ProjectileRange", "2");
		ranges.WriteString(shortGun.ID, "ProjectileRange.ApplyModifiers", "no");
		TypedFakeBullet shot;
		shot.Type = &rocket;
		shot.Owner = &victim;
		auto const fuel = [&](WeaponTypeClass & gun) {
			shot.WeaponType = &gun;
			Library::Gamma6::Fuel_Up(&shot);
			return shot.Range;
		};
		Library::Select(Library::Id::Gamma6);
		Library::Gamma6::Read_Weapon_Keys(&weapon, &ranges);
		Library::Gamma6::Read_Weapon_Keys(&shortGun, &ranges);
		CheckIs("delta4: ProjectileRange= as written", fuel(weapon), 512);
		Library::Select(Library::Id::Delta6);
		Library::Gamma6::Read_Weapon_Keys(&weapon, &ranges);
		Library::Gamma6::Read_Weapon_Keys(&shortGun, &ranges);
		CheckIs("delta6: ProjectileRange= doubled and a cell more", fuel(weapon), 1280);
		ranges.WriteString(weapon.ID, "ProjectileRange.ApplyModifiers", "no");
		Library::Gamma6::Read_Weapon_Keys(&weapon, &ranges);
		CheckIs("delta6: ApplyModifiers=no: as written", fuel(weapon), 512);
		shot.Type = nullptr;
		shot.WeaponType = nullptr;
		shot.Owner = nullptr;
		Library::Select(Library::Id::Delta4);
	}
	Check("crit: doubled and 10% more", Library::Delta4::Attached_Crit(&victim, &buffs, 0.2) > 0.4999
		&& Library::Delta4::Attached_Crit(&victim, &buffs, 0.2) < 0.5001);
	int color = -1;
	double intensity = 0.0;
	int houses = 0;
	Check("tint", Library::Delta4::Attached_Tint(&victim, 0, &color, &intensity, &houses) && color == 0xFF0000
		&& intensity == 0.5 && houses == Library::Delta3::HousesAll
		&& !Library::Delta4::Attached_Tint(&victim, 1, &color, &intensity, &houses));
	Check("the shooter has none", Library::Gamma4::Effect_Firepower(&shooter) == 1.0
		&& Library::Delta4::Attached_Range(&shooter, &weapon, 512) == 512);

	// Counting down; attached again: started over, one of it; the
	// cumulative one a second instance.
	tick(victim, 3);
	Check("counted down", left("D4AEBUFF") == 7 && left("D4AESTACK") == 4);
	hit(buffs, &shooter);
	Check("again: one, started over", count(victim, "D4AEBUFF") == 1 && left("D4AEBUFF") == 10);
	Check("again: a second stack", count(victim, "D4AESTACK") == 2);
	hit(buffs, &shooter);
	Check("third stack", count(victim, "D4AESTACK") == 3);
	tick(victim, 1);
	hit(buffs, &shooter);
	Check("at the limit: still three", count(victim, "D4AESTACK") == 3);

	// Removed: at least two there, one at a time.
	hit(remove, nullptr);
	Check("remove: one of three", count(victim, "D4AESTACK") == 2);
	hit(remove, nullptr);
	Check("remove: one of two", count(victim, "D4AESTACK") == 1);
	hit(remove, nullptr);
	Check("remove: fewer than two stay", count(victim, "D4AESTACK") == 1);
	hit(group, nullptr);
	Check("remove by group", count(victim, "D4AESTACK") == 0 && count(victim, "D4AEBUFF") == 0);
	Check("nothing left at work", Library::Gamma4::Effect_Firepower(&victim) == 1.0);

	// Expiry.
	hit(buffs, &shooter);
	tick(victim, 9);
	Check("expiry: one frame left", count(victim, "D4AEBUFF") == 1 && left("D4AEBUFF") == 1);
	tick(victim, 1);
	Check("expiry: gone", count(victim, "D4AEBUFF") == 0);
	hit(group, nullptr);

	// Powered: not at work while deactivated.
	hit(by("D4AEPOWER"), &shooter);
	Check("powered: at work", Library::Gamma4::Effect_Firepower(&victim) == 3.0);
	victim.Deactivated = true;
	Check("powered: deactivated", Library::Gamma4::Effect_Firepower(&victim) == 1.0
		&& count(victim, "D4AEPOWER") == 1);
	victim.Deactivated = false;

	// Discarded: moving; entering and firing; drained; in range.
	hit(by("D4AEMOVE"), &shooter);
	tick(victim, 1);
	Check("move: kept while still", count(victim, "D4AEMOVE") == 1);
	motor.Moving = true;
	tick(victim, 1);
	Check("move: discarded", count(victim, "D4AEMOVE") == 0);
	motor.Moving = false;
	hit(by("D4AEENTRY"), &shooter);
	Library::Delta4::Attached_Fired(&victim);
	Check("firing: discarded", count(victim, "D4AEENTRY") == 0);
	hit(by("D4AEENTRY"), &shooter);
	Library::Delta4::Attached_Entered(&victim);
	Check("entry: discarded", count(victim, "D4AEENTRY") == 0);
	hit(by("D4AEDRAIN"), &shooter);
	victim.DrainingMe = &shooter;
	tick(victim, 1);
	Check("drain: discarded", count(victim, "D4AEDRAIN") == 0);
	victim.DrainingMe = nullptr;
	shooter.Location = CoordStruct{5 * 256, 5 * 256, 0};
	victim.Location = CoordStruct{20 * 256, 5 * 256, 0};
	victim.Target = &shooter;
	hit(by("D4AERANGE"), &shooter);
	tick(victim, 1);
	Check("in range: kept far off", count(victim, "D4AERANGE") == 1);
	victim.Location = CoordStruct{6 * 256, 5 * 256, 0};
	tick(victim, 1);
	Check("in range: discarded within two cells", count(victim, "D4AERANGE") == 0);
	victim.Target = nullptr;

	// Cloaking.
	victim.Cloakable = false;
	hit(by("D4AECLOAK"), &shooter);
	Check("cloakable while it lasts", victim.Cloakable);
	tick(victim, 5);
	Check("cloakable taken back", !victim.Cloakable && count(victim, "D4AECLOAK") == 0);
	Check("decloak: none", !Library::Delta4::Attached_Decloaks(&victim));
	hit(by("D4AEDECLOAK"), &shooter);
	Check("decloak", Library::Delta4::Attached_Decloaks(&victim));

	// Disabled weapons, a passenger of an open-topped transport too.
	Hit rider;
	rider.Type = &unitType;
	rider.Owner = &ours;
	rider.Transporter = &victim;
	Check("disable: none", !Library::Delta4::Attached_Disables(&victim) && !Library::Delta4::Attached_Disables(&rider));
	hit(by("D4AEDISABLE"), &shooter);
	Check("disable: its own", Library::Delta4::Attached_Disables(&victim));
	Check("disable: not a transport without the key", !Library::Delta4::Attached_Disables(&rider));
	victim.Type = &carrier;
	Check("disable: the transport's", Library::Delta4::Attached_Disables(&rider));
	// The transport's range lent: none here but the buff's.
	hit(buffs, &shooter);
	Check("range: the transport's for a passenger", Library::Delta4::Attached_Range(&rider, &weapon, 512) == 1280);
	victim.Type = &unitType;
	Check("range: not without the key", Library::Delta4::Attached_Range(&rider, &weapon, 512) == 512);
	hit(group, nullptr);
	rider.Transporter = nullptr;

	// The Iron Curtain and the force shield.
	victim.IronCurtainTimer = CDTimerClass{Unsorted::CurrentFrame, 0, 100};
	hit(by("D4AECURTAIN"), &shooter);
	hit(by("D4AEPEN"), &shooter);
	Check("curtain: kept off", count(victim, "D4AECURTAIN") == 0);
	Check("curtain: penetrated", count(victim, "D4AEPEN") == 1);
	hit(group, nullptr);
	Library::Delta4::Forget_Attached(&victim);
	victim.ForceShielded = 1;
	hit(by("D4AEPEN"), &shooter);
	Check("force shield: not penetrated", count(victim, "D4AEPEN") == 0);
	victim.ForceShielded = 0;
	victim.IronCurtainTimer = CDTimerClass{-1, 0, 0};

	// Weapon filters.
	Check("required: none there", !Library::Delta4::Attached_Allows(&shooter, &needs, &victim));
	Check("disallowed: none there", Library::Delta4::Attached_Allows(&shooter, &barred, &victim));
	hit(buffs, &shooter);
	Check("required: there", Library::Delta4::Attached_Allows(&shooter, &needs, &victim));
	Check("disallowed: a type of the group there", !Library::Delta4::Attached_Allows(&shooter, &barred, &victim));
	Check("on the firer: the shooter has none, the victim has it",
		!Library::Delta4::Attached_Allows(&shooter, &self, &victim) && Library::Delta4::Attached_Allows(&victim, &self, &shooter));
	Check("same source ignored", !Library::Delta4::Attached_Allows(&shooter, &ignore, &victim)
		&& Library::Delta4::Attached_Allows(&rider, &ignore, &victim));
	Check("cumulative count: one of two", !Library::Delta4::Attached_Allows(&shooter, &counted, &victim));
	hit(buffs, &shooter);
	Check("cumulative count: two", Library::Delta4::Attached_Allows(&shooter, &counted, &victim));
	Check("no keys: allowed", Library::Delta4::Attached_Allows(&shooter, &weapon, &victim));
	hit(group, nullptr);

	// Revenge and reflected damage.
	houses = 0;
	Check("revenge: none", Library::Delta4::Attached_Revenge(&victim, 0, &houses) == nullptr);
	hit(by("D4AEREVENGE"), &shooter);
	Check("revenge: granted", Library::Delta4::Attached_Revenge(&victim, 0, &houses) == &revenge
		&& houses == Library::Delta3::HousesEnemies && Library::Delta4::Attached_Revenge(&victim, 1, &houses) == nullptr);
	auto const before = Library::Delta3::Detonation;
	Library::Delta3::Detonation = &Record;
	asked.clear();
	Library::Delta4::Revenge(&victim, &shooter, &buffs);
	Check("revenge: fired at the killer", asked.size() == 1 && asked[0].Warhead == &refwh && asked[0].Damage == 30
		&& asked[0].Target == &shooter && asked[0].Firer == &victim);
	asked.clear();
	Library::Delta4::Revenge(&victim, &friendly, &buffs);
	Check("revenge: enemies only", asked.empty());
	Library::Delta3::Detonation = before;
	hit(by("D4AEREFLECT"), &shooter);
	Library::Delta4::Reflect_Damage(&victim, 40, &buffs, &shooter);
	Check("reflect: half dealt back", shooter.Taken == 20 && shooter.By == &refwh && shooter.From == &victim);
	shooter.Taken = 0;
	Library::Delta4::Reflect_Damage(&victim, 40, &suppress, &shooter);
	Check("reflect: suppressed", shooter.Taken == 0);
	Library::Delta4::Reflect_Damage(&victim, 0, &buffs, &shooter);
	Check("reflect: no damage, none", shooter.Taken == 0);
	Library::Delta4::Forget_Attached(&victim);

	// Expire weapons: at expiry (by default), not at a removal; at death
	// with TriggerOn=death.
	auto const blasts = [&] {
		int count = 0;
		for (int i = 0; i < AnimClass::Array.Count; ++i) {
			count += AnimClass::Array.Items[i]->Type == &blast ? 1 : 0;
		}
		return count;
	};
	int const blasted = blasts();
	hit(by("D4AEEXPIRE"), &shooter);
	tick(victim, 1);
	Check("expire weapon: not yet", blasts() == blasted);
	tick(victim, 1);
	Check("expire weapon: at expiry", blasts() == blasted + 1 && count(victim, "D4AEEXPIRE") == 0);
	hit(by("D4AEEXPIRE"), &shooter);
	hit(remexp, nullptr);
	Check("expire weapon: not at a removal", blasts() == blasted + 1 && count(victim, "D4AEEXPIRE") == 0);
	hit(by("D4AEDEATH"), &shooter);
	tick(victim, 1);
	Check("death weapon: not while alive", blasts() == blasted + 1);
	hit(by("D4AEEXPIRE"), &shooter);
	Library::Delta4::Attached_Died(&victim);
	Check("death weapon: at death, the expire-only one not", blasts() == blasted + 2
		&& count(victim, "D4AEDEATH") == 0 && count(victim, "D4AEEXPIRE") == 0);

	// The type's own: one frame's initial delay, three frames, two frames'
	// renewal delay; after a removal four frames.
	Hit own;
	own.Type = &ownerType;
	own.Owner = &ours;
	own.IsAlive = true;
	tick(own, 1);
	Check("own: the initial delay", count(own, "D4AEOWN") == 0);
	tick(own, 1);
	Check("own: made", count(own, "D4AEOWN") == 1 && Library::Delta4::Attached_Left(&own, "D4AEOWN") == 3);
	tick(own, 3);
	Check("own: expired", count(own, "D4AEOWN") == 0);
	tick(own, 1);
	Check("own: the renewal delay", count(own, "D4AEOWN") == 0);
	tick(own, 1);
	Check("own: renewed", count(own, "D4AEOWN") == 1);
	Write(rules, "D4AEREMOVE", "AttachEffect.RemoveTypes", "D4AEOWN");
	read(Library::Id::Delta4);
	Library::Delta4::Forget_Attached(&own);
	tick(own, 2);
	Check("own: made again", count(own, "D4AEOWN") == 1);
	Library::Delta4::Warhead_Effect_Hit(&remove, nullptr, nullptr, &own);
	Check("own: removed", count(own, "D4AEOWN") == 0);
	tick(own, 4);
	Check("own: the recreation delay", count(own, "D4AEOWN") == 0);
	tick(own, 1);
	Check("own: recreated", count(own, "D4AEOWN") == 1);
	Library::Delta4::Forget_Attached(&own);

	// A type the list read from the rules, used by a type read from
	// another file (a map's) that does not define it.
	CCINIClass other;
	static UnitTypeClass listedUser("D4AELISTUSER");
	other.WriteString("D4AELISTUSER", "AttachEffect.AttachTypes", "D4AELISTED");
	Library::Read_Techno_Type(&listedUser, &other);
	Hit user;
	user.Type = &listedUser;
	user.Owner = &ours;
	user.IsAlive = true;
	tick(user, 1);
	Check("listed: its rules duration", Library::Delta4::Attached_Left(&user, "D4AELISTED") == 6);
	Library::Delta4::Forget_Attached(&user);

	// The animation: shown on the map, hidden with the buff, paused while
	// deactivated (Powered=, OfflineAction=Paused).
	AnimTypeClass & picture = *AnimTypeClass::FindOrAllocate("D4AEPIC");
	picture.LoopCount = 1;
	picture.End = 4;
	picture.LoopEnd = 4;
	int const anims = AnimClass::Array.Count;
	hit(by("D4AEANIM"), &shooter);
	AnimClass * const anim = Library::Delta4::Attached_Anim(&victim, "D4AEANIM");
	Check("anim: shown", anim != nullptr && AnimClass::Array.Count == anims + 1 && anim->Type == &picture);
	if (anim != nullptr) {
		Check("anim: visible", !anim->Invisible && !anim->Paused && anim->RemainingIterations >= 2);
		hit(buffs, &shooter);
		Check("anim: hidden with the buff", anim->Invisible);
		hit(group, nullptr);
		tick(victim, 1);
		Check("anim: shown again", !anim->Invisible);
		victim.Deactivated = true;
		tick(victim, 1);
		Check("anim: paused while offline", anim->Paused);
		victim.Deactivated = false;
		tick(victim, 1);
		Check("anim: going again", !anim->Paused);
	}
	Library::Delta4::Forget_Attached(&victim);

	read(Library::Id::Delta3);
	hit(buffs, &shooter);
	Check("delta3: nothing attached", count(victim, "D4AEBUFF") == 0);

	Library::Clear();
	for (Hit * each : {&shooter, &victim, &rider, &own, &user, &friendly}) {
		each->Locomotor = nullptr;
		RetireVehicle(*each);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
