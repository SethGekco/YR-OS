// Library Delta 6 (Phobos 0.5), shields (src/library/delta2shields.cpp by
// Delta_Series()) on the wave 10a world: InheritArmor.Allowed= and
// InheritArmor.Disallowed= narrowing Delta 4's InheritArmorFromTechno=;
// ApplyArmorMult= and [CombatDamage] ShieldApplyArmorMult=: the shield's
// damage divided by the techno's armour multipliers; Respawn.Anim=,
// Respawn.Weapon=, the warhead's Shield.Respawn.Anim=/.Weapon=,
// SelfHealing.EnabledBy=.
#include "w10a_world.h"
#include "fakes.h"
#include "types/weapontypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "animtype/animtypeclass.h"
#include "anim/animclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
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
	UnitTypeClass & first = *new UnitTypeClass("D6SIN1");  // kept
	UnitTypeClass & second = *new UnitTypeClass("D6SIN2"); // kept
	UnitTypeClass & outside = *new UnitTypeClass("D6SOUT"); // kept
	WarheadTypeClass & gun = *new WarheadTypeClass("D6SGUN"); // kept
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D6SSKIN");
	ini.WriteString("D6SSKIN", "Strength", "100");
	ini.WriteString("D6SSKIN", "Armor", "heavy");
	ini.WriteString("D6SSKIN", "InheritArmorFromTechno", "yes");
	ini.WriteString("D6SSKIN", "InheritArmor.Allowed", "D6SIN1, D6SIN2");
	ini.WriteString("D6SSKIN", "InheritArmor.Disallowed", "D6SIN2");
	for (char const * id : {"D6SIN1", "D6SIN2", "D6SOUT"}) {
		ini.WriteString(id, "ShieldType", "D6SSKIN");
	}
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta2::Read_Shield_Types(&ini);
		for (UnitTypeClass * type : {&first, &second, &outside}) {
			Library::Read_Techno_Type(type, &ini);
		}
		Library::Read_Warhead_Type(&gun, &ini);
	};
	Tank one;
	Tank two;
	Tank out;
	auto place = [&]() {
		Place(one, first, house.get(), 5, 5);
		Place(two, second, house.get(), 5, 6);
		Place(out, outside, house.get(), 6, 5);
		Library::Delta2::Update_Shield(&one);
		Library::Delta2::Update_Shield(&two);
		Library::Delta2::Update_Shield(&out);
	};

	read(Library::Id::Delta5);
	place();
	CheckIs("Delta5: the lists unread, all inherit", Library::Delta2::Armor_Of(&one, 0, &gun)
		+ Library::Delta2::Armor_Of(&two, 0, &gun) + Library::Delta2::Armor_Of(&out, 0, &gun), 0);

	read(Library::Id::Delta6);
	place();
	CheckIs("Allowed=: the techno's", Library::Delta2::Armor_Of(&one, 0, &gun), 0);
	Check("Allowed= and Disallowed=: the shield's", Library::Delta2::Armor_Of(&two, 0, &gun) != 0);
	Check("not in Allowed=: the shield's", Library::Delta2::Armor_Of(&out, 0, &gun) != 0);
	Library::Clear();
}

void TestArmorMult(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 1000;
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & hard = *new UnitTypeClass("D6SAHARD");  // kept
	UnitTypeClass & plain = *new UnitTypeClass("D6SAPLN"); // kept
	WarheadTypeClass & gun = *new WarheadTypeClass("D6SAGUN"); // kept
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D6SAMULT");
	ini.WriteString("ShieldTypes", "1", "D6SAPLAIN");
	ini.WriteString("D6SAMULT", "Strength", "100");
	ini.WriteString("D6SAMULT", "ApplyArmorMult", "yes");
	ini.WriteString("D6SAPLAIN", "Strength", "100");
	ini.WriteString("D6SAHARD", "ShieldType", "D6SAMULT");
	ini.WriteString("D6SAPLN", "ShieldType", "D6SAPLAIN");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta2::Read_Shield_Types(&ini);
		Library::Read_Techno_Type(&hard, &ini);
		Library::Read_Techno_Type(&plain, &ini);
		Library::Read_Warhead_Type(&gun, &ini);
	};
	Tank one;
	Tank two;
	auto place = [&]() {
		Place(one, hard, house.get(), 5, 5);
		Place(two, plain, house.get(), 5, 6);
		one.ArmorMultiplier = 2.0;
		two.ArmorMultiplier = 2.0;
		Library::Delta2::Update_Shield(&one);
		Library::Delta2::Update_Shield(&two);
	};
	auto hit = [&](Tank & unit, int amount) {
		int damage = amount;
		Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false);
		return Library::Delta2::Shield_Strength(&unit);
	};

	read(Library::Id::Delta5);
	place();
	CheckIs("Delta5: the whole 40", hit(one, 40), 60);

	read(Library::Id::Delta6);
	place();
	CheckIs("ApplyArmorMult=yes: 40 halved", hit(one, 40), 80);
	CheckIs("not given, [CombatDamage] no: the whole 40", hit(two, 40), 60);
	one.ArmorMultiplier = 4.0;
	CheckIs("1 divided by 4: at least 1", hit(one, 1), 79);
	country.ArmorUnitsMult = 2.0f;
	one.ArmorMultiplier = 1.0;
	CheckIs("the house's multiplier too", hit(one, 40), 59);
	country.ArmorUnitsMult = 1.0f;
	int heal = -10;
	Library::Delta2::Shield_Takes(&one, &heal, 0, &gun, false);
	CheckIs("healing: not divided", Library::Delta2::Shield_Strength(&one), 69);

	ini.WriteString("CombatDamage", "ShieldApplyArmorMult", "yes");
	ini.WriteString("D6SAMULT", "ApplyArmorMult", "no");
	read(Library::Id::Delta6);
	place();
	CheckIs("[CombatDamage] yes: 40 halved", hit(two, 40), 80);
	CheckIs("the type's no over it", hit(one, 40), 60);
	Library::Clear();
}

// Respawn.Anim= (one of the list at random), Respawn.Weapon= (on the next
// update, through the blast), the warhead's Shield.Respawn.Anim= and
// .Weapon= while its duration runs; SelfHealing.EnabledBy= holding the
// self-healing and the respawn without one of the buildings.
void TestRespawn(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 1000;
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & tank = *new UnitTypeClass("D6SRTANK");   // kept
	UnitTypeClass & mend = *new UnitTypeClass("D6SRMEND");   // kept
	UnitTypeClass & bare = *new UnitTypeClass("D6SRBARE");   // kept
	WarheadTypeClass & smash = *new WarheadTypeClass("D6SRSMASH"); // kept
	WarheadTypeClass & gun = *new WarheadTypeClass("D6SRGUN");     // kept
	WarheadTypeClass & boom = *new WarheadTypeClass("D6SRBOOM");   // kept
	WarheadTypeClass & timed = *new WarheadTypeClass("D6SRTIMED"); // kept
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D6SRBACK");
	ini.WriteString("ShieldTypes", "1", "D6SRHEAL");
	ini.WriteString("D6SRBACK", "Strength", "100");
	ini.WriteString("D6SRBACK", "Respawn", "1.0");
	ini.WriteString("D6SRBACK", "Respawn.Rate", "0");
	ini.WriteString("D6SRBACK", "Respawn.Anim", "D6SRA1, D6SRA2");
	ini.WriteString("D6SRBACK", "Respawn.Weapon", "D6SRBLAST");
	ini.WriteString("D6SRBACK", "SelfHealing.EnabledBy", "D6SRPLANT");
	ini.WriteString("D6SRHEAL", "Strength", "100");
	ini.WriteString("D6SRHEAL", "SelfHealing", "10");
	ini.WriteString("D6SRHEAL", "SelfHealing.Rate", "0");
	ini.WriteString("D6SRHEAL", "SelfHealing.EnabledBy", "D6SRPLANT");
	ini.WriteString("D6SRTANK", "ShieldType", "D6SRBACK");
	ini.WriteString("D6SRMEND", "ShieldType", "D6SRHEAL");
	ini.WriteString("D6SRSMASH", "Shield.Break", "yes");
	ini.WriteString("D6SRTIMED", "Shield.Respawn.Duration", "100");
	ini.WriteString("D6SRTIMED", "Shield.Respawn.Anim", "D6SRA3");
	ini.WriteString("D6SRTIMED", "Shield.Respawn.Weapon", "D6SRBLAST2");
	WeaponTypeClass * const blast = WeaponTypeClass::FindOrAllocate("D6SRBLAST");
	blast->Damage = 30;
	blast->Warhead = &boom;
	WeaponTypeClass * const blast2 = WeaponTypeClass::FindOrAllocate("D6SRBLAST2");
	blast2->Damage = 20;
	blast2->Warhead = &boom;
	AnimTypeClass * const a1 = AnimTypeClass::FindOrAllocate("D6SRA1");
	AnimTypeClass * const a2 = AnimTypeClass::FindOrAllocate("D6SRA2");
	AnimTypeClass * const a3 = AnimTypeClass::FindOrAllocate("D6SRA3");
	BuildingTypeClass * const plant = BuildingTypeClass::FindOrAllocate("D6SRPLANT");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta2::Read_Shield_Types(&ini);
		for (UnitTypeClass * type : {&tank, &mend, &bare}) {
			Library::Read_Techno_Type(type, &ini);
		}
		for (WarheadTypeClass * warhead : {&smash, &gun, &boom, &timed}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	CellClass & cell = world.At(5, 5);
	Tank unit;
	Tank near;
	auto place = [&]() {
		Place(unit, tank, house.get(), 5, 5);
		Place(near, bare, house.get(), 5, 5);
		near.NextObject = nullptr;
		unit.NextObject = &near;
		cell.FirstObject = &unit;
		Library::Delta2::Update_Shield(&unit);
	};
	auto smashed = [&]() {
		int damage = 1;
		Library::Delta2::Shield_Takes(&unit, &damage, 0, &smash, false);
		return Library::Delta2::Shield_Strength(&unit);
	};
	house->OwnedBuildingTypes.Increment(plant->ArrayIndex);

	read(Library::Id::Delta5);
	place();
	CheckIs("Delta5: broken", smashed(), 0);
	int anims = AnimClass::Array.Count;
	Library::Delta2::Update_Shield(&unit);
	CheckIs("Delta5: respawned", Library::Delta2::Shield_Strength(&unit), 100);
	CheckIs("Delta5: no Respawn.Anim", AnimClass::Array.Count, anims);
	int hits = near.DamagesReceived;
	Library::Delta2::Update_Shield(&unit);
	CheckIs("Delta5: no Respawn.Weapon", near.DamagesReceived, hits);
	Library::Delta2::Forget_Shield(&unit);

	read(Library::Id::Delta6);
	place();
	CheckIs("Delta6: broken", smashed(), 0);
	anims = AnimClass::Array.Count;
	Library::Delta2::Update_Shield(&unit);
	CheckIs("respawned", Library::Delta2::Shield_Strength(&unit), 100);
	AnimClass const * const played = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	Check("Respawn.Anim: one of the list", played != nullptr && (played->Type == a1 || played->Type == a2));
	hits = near.DamagesReceived;
	Library::Delta2::Update_Shield(&unit);
	Check("Respawn.Weapon: the blast on the next update", near.DamagesReceived == hits + 1 && near.LastDamage == 30
		&& near.LastDamageAttacker == &unit);
	Library::Delta2::Update_Shield(&unit);
	CheckIs("Respawn.Weapon: once", near.DamagesReceived, hits + 1);

	// The warhead's for its duration.
	Library::Delta2::Shield_Warhead_Hit(&timed, &unit);
	CheckIs("timed: broken", smashed(), 0);
	anims = AnimClass::Array.Count;
	Library::Delta2::Update_Shield(&unit);
	AnimClass const * const timedAnim = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	Check("Shield.Respawn.Anim: the warhead's", timedAnim != nullptr && timedAnim->Type == a3);
	hits = near.DamagesReceived;
	Library::Delta2::Update_Shield(&unit);
	Check("Shield.Respawn.Weapon: the warhead's", near.DamagesReceived == hits + 1 && near.LastDamage == 20);
	Unsorted::CurrentFrame += 200;
	Library::Delta2::Update_Shield(&unit);
	CheckIs("timed over: broken", smashed(), 0);
	anims = AnimClass::Array.Count;
	Library::Delta2::Update_Shield(&unit);
	AnimClass const * const after = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	Check("over: the type's again", after != nullptr && (after->Type == a1 || after->Type == a2));
	Library::Delta2::Update_Shield(&unit);

	// SelfHealing.EnabledBy=: without the plant, no respawn.
	house->OwnedBuildingTypes.Decrement(plant->ArrayIndex);
	CheckIs("EnabledBy: broken", smashed(), 0);
	Library::Delta2::Update_Shield(&unit);
	CheckIs("EnabledBy: no plant, no respawn", Library::Delta2::Shield_Strength(&unit), 0);
	house->OwnedBuildingTypes.Increment(plant->ArrayIndex);
	Library::Delta2::Update_Shield(&unit);
	CheckIs("EnabledBy: the plant, respawned", Library::Delta2::Shield_Strength(&unit), 100);
	Library::Delta2::Update_Shield(&unit);

	// SelfHealing.EnabledBy=: and no self-healing.
	Tank healer;
	Place(healer, mend, house.get(), 6, 6);
	Library::Delta2::Update_Shield(&healer);
	int damage = 50;
	Library::Delta2::Shield_Takes(&healer, &damage, 0, &gun, false);
	int const hurt = Library::Delta2::Shield_Strength(&healer);
	house->OwnedBuildingTypes.Decrement(plant->ArrayIndex);
	Unsorted::CurrentFrame += 5; // past the restart in combat
	Library::Delta2::Update_Shield(&healer);
	CheckIs("EnabledBy: no plant, no self-healing", Library::Delta2::Shield_Strength(&healer), hurt);
	house->OwnedBuildingTypes.Increment(plant->ArrayIndex);
	Library::Delta2::Update_Shield(&healer);
	CheckIs("EnabledBy: the plant, healed 10", Library::Delta2::Shield_Strength(&healer), hurt + 10);
	house->OwnedBuildingTypes.Decrement(plant->ArrayIndex);

	cell.FirstObject = nullptr;
	unit.NextObject = nullptr;
	for (Tank * each : {&unit, &near, &healer}) {
		Library::Delta2::Forget_Shield(each);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	Test(world);
	TestArmorMult(world);
	TestRespawn(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
