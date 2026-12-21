// Library Delta 6 (Phobos 0.5): randomized animations (delta6anims.h) on
// the wave 10a world. Read_Anim_Or_List reads one name before Delta 6 and
// a list from it; Pick_Anim takes one at random from the scenario's
// numbers (a list of one takes none); through the keys: WarpAway= (the
// erasing), AutoDeath.VanishAnimation=, a shield's HitAnim= and
// BreakAnim=. PassengerDeletion.Anim= and a TerrainType's DestroyAnim=
// take the same reader and pick (checked by the code review).
#include "w10a_world.h"
#include "fakes.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6anims.h"
#include "library/library.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include <cstdio>
#include <memory>
#include <vector>

using namespace W10a;

namespace {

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

// The type of the animation made since `count`, null unless exactly one.
AnimTypeClass * Made(int count)
{
	return AnimClass::Array.Count == count + 1 ? AnimClass::Array.Items[count]->Type : nullptr;
}

void TestHelpers()
{
	AnimTypeClass * const a1 = AnimTypeClass::FindOrAllocate("D6RA1");
	AnimTypeClass * const a2 = AnimTypeClass::FindOrAllocate("D6RA2");
	CCINIClass ini;
	ini.WriteString("D6RLIST", "One", "D6RA1");
	ini.WriteString("D6RLIST", "Two", "D6RA1, none, D6RA2");
	ini.WriteString("D6RLIST", "None", "none");
	AnimTypeClass * one = a2;
	std::vector<AnimTypeClass *> list;
	Library::Clear();
	Library::Select(Library::Id::Delta5);
	Library::Delta6::Read_Anim_Or_List(&ini, "D6RLIST", "One", one, list);
	Check("delta5: one name, no list", one == a1 && list.empty());
	Library::Delta6::Read_Anim_Or_List(&ini, "D6RLIST", "Missing", one, list);
	Check("delta5: not given, kept", one == a1);
	Library::Select(Library::Id::Delta6);
	Library::Delta6::Read_Anim_Or_List(&ini, "D6RLIST", "Two", one, list);
	Check("delta6: the list, none left out; the first the one", list.size() == 2 && list[0] == a1 && list[1] == a2
		&& one == a1);
	std::vector<AnimTypeClass *> nothing{a2};
	AnimTypeClass * none = a2;
	Library::Delta6::Read_Anim_Or_List(&ini, "D6RLIST", "None", none, nothing);
	Check("delta6: none, an empty list and null", nothing.empty() && none == nullptr);

	bool seen1 = false;
	bool seen2 = false;
	for (int i = 0; i < 64; ++i) {
		AnimTypeClass * const picked = Library::Delta6::Pick_Anim(list);
		seen1 = seen1 || picked == a1;
		seen2 = seen2 || picked == a2;
	}
	Check("Pick_Anim: both in 64 picks", seen1 && seen2);
	Randomizer const before = ScenarioClass::Instance->Random;
	std::vector<AnimTypeClass *> const single{a2};
	Check("a list of one: it", Library::Delta6::Pick_Anim(single) == a2 && Library::Delta6::One_Of(a1, single) == a1);
	Randomizer after = ScenarioClass::Instance->Random;
	Randomizer copy = before;
	Check("a list of one: no number taken", after.Random() == copy.Random());
	Check("Pick_Anim: none for an empty list", Library::Delta6::Pick_Anim({}) == nullptr);
	Library::Clear();
}

void TestKeys(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 1000;
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	AnimTypeClass * const a1 = AnimTypeClass::FindOrAllocate("D6RA1");
	AnimTypeClass * const a2 = AnimTypeClass::FindOrAllocate("D6RA2");
	AnimTypeClass * const fallback = AnimTypeClass::FindOrAllocate("D6RFALL");
	UnitTypeClass & tank = *new UnitTypeClass("D6RTANK"); // kept
	WarheadTypeClass & gun = *new WarheadTypeClass("D6RGUN"); // kept
	WarheadTypeClass & smash = *new WarheadTypeClass("D6RSMASH"); // kept
	CCINIClass ini;
	ini.WriteString("D6RTANK", "WarpAway", "D6RA1,D6RA2");
	ini.WriteString("D6RTANK", "AutoDeath.VanishAnimation", "D6RA1,D6RA2");
	ini.WriteString("D6RTANK", "ShieldType", "D6RSKIN");
	ini.WriteString("ShieldTypes", "0", "D6RSKIN");
	ini.WriteString("D6RSKIN", "Strength", "1000");
	ini.WriteString("D6RSKIN", "HitAnim", "D6RA1,D6RA2");
	ini.WriteString("D6RSKIN", "BreakAnim", "D6RA2,D6RA1");
	ini.WriteString("D6RSKIN", "Respawn", "1.0");
	ini.WriteString("D6RSKIN", "Respawn.Rate", "0");
	ini.WriteString("D6RSMASH", "Shield.Break", "yes");
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Delta2::Read_Shield_Types(&ini);
	Library::Read_Techno_Type(&tank, &ini);
	Library::Read_Warhead_Type(&gun, &ini);
	Library::Read_Warhead_Type(&smash, &ini);
	Tank unit;
	Place(unit, tank, house.get(), 5, 5);
	Library::Delta2::Update_Shield(&unit);

	bool away1 = false;
	bool away2 = false;
	bool vanish1 = false;
	bool vanish2 = false;
	bool hit1 = false;
	bool hit2 = false;
	bool break1 = false;
	bool break2 = false;
	bool others = false;
	for (int i = 0; i < 48; ++i) {
		AnimTypeClass * const away = Library::Delta2::Warp_Away(&tank, fallback);
		away1 = away1 || away == a1;
		away2 = away2 || away == a2;
		others = others || (away != a1 && away != a2);
		int count = AnimClass::Array.Count;
		Library::Delta4::Vanish_Anim(&unit);
		AnimTypeClass * made = Made(count);
		vanish1 = vanish1 || made == a1;
		vanish2 = vanish2 || made == a2;
		others = others || (made != a1 && made != a2);
		count = AnimClass::Array.Count;
		int damage = 1;
		Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false);
		made = Made(count);
		hit1 = hit1 || made == a1;
		hit2 = hit2 || made == a2;
		others = others || (made != a1 && made != a2);
		count = AnimClass::Array.Count;
		damage = 1;
		Library::Delta2::Shield_Takes(&unit, &damage, 0, &smash, false);
		made = Made(count);
		break1 = break1 || made == a1;
		break2 = break2 || made == a2;
		others = others || (made != a1 && made != a2);
		Library::Delta2::Update_Shield(&unit); // respawned at once
	}
	Check("WarpAway=: both of the list", away1 && away2);
	Check("AutoDeath.VanishAnimation=: both", vanish1 && vanish2);
	Check("HitAnim=: both", hit1 && hit2);
	Check("BreakAnim=: both", break1 && break2);
	Check("nothing else, one each time", !others);

	ini.WriteString("D6RTANK", "WarpAway", "D6RA2");
	Library::Clear();
	Library::Select(Library::Id::Delta5);
	Library::Read_Techno_Type(&tank, &ini);
	Check("delta5: WarpAway= not the erasing's", Library::Delta2::Warp_Away(&tank, fallback) == fallback);
	Library::Delta2::Forget_Shield(&unit);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestHelpers();
	TestKeys(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
