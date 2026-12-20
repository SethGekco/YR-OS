// Library Delta 6 (Phobos 0.5): delta6taunt.cpp, [Warhead] Taunt=: a
// damaged techno sent to attack the techno behind the damage (the call in
// TechnoClass::ReceiveDamage, after the healing return, is checked by the
// code review).
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W10a;

namespace {

// A tank that records the mission it is given.
struct Tank : FakeUnit
{
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override
	{
		++Overrides;
		LastMission = mission;
		LastTarget = target;
		(void)destination;
	}
	int Overrides = 0;
	Mission LastMission = Mission::None;
	AbstractClass * LastTarget = nullptr;
};

void Test()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto mine = std::make_unique<HouseClass>();
	mine->Type = &country;
	mine->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	UnitTypeClass & armed = *new UnitTypeClass("D6TAARMED"); // kept
	UnitTypeClass & bare = *new UnitTypeClass("D6TABARE");   // kept
	WeaponTypeClass & gun = *new WeaponTypeClass("D6TAGUN"); // kept
	armed.Weapon[0].WeaponType = &gun;
	WarheadTypeClass & taunt = *new WarheadTypeClass("D6TATAUNT"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D6TAPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D6TATAUNT", "Taunt", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Warhead_Type(&taunt, &ini);
		Library::Read_Warhead_Type(&plain, &ini);
	};
	Tank me;
	me.Type = &armed;
	me.Owner = mine.get();
	me.IsAlive = true;
	Tank them;
	them.Type = &armed;
	them.Owner = theirs.get();
	them.IsAlive = true;

	read(Library::Id::Delta5);
	Check("Delta5: none", !Library::Delta6::Taunted(&me, &them, &taunt) && me.Overrides == 0);

	read(Library::Id::Delta6);
	Check("Taunt=yes: attacks the source", Library::Delta6::Taunted(&me, &them, &taunt) && me.Overrides == 1
		&& me.LastMission == Mission::Attack && me.LastTarget == &them);
	Check("another warhead: none", !Library::Delta6::Taunted(&me, &them, &plain) && me.Overrides == 1);
	Check("no source: none", !Library::Delta6::Taunted(&me, nullptr, &taunt) && me.Overrides == 1);
	FakeObject rock(AbstractType::Terrain, theirs.get());
	Check("a source that is no techno: none", !Library::Delta6::Taunted(&me, &rock, &taunt) && me.Overrides == 1);
	Check("itself: none", !Library::Delta6::Taunted(&me, &me, &taunt) && me.Overrides == 1);
	them.Owner = mine.get();
	Check("an ally: none", !Library::Delta6::Taunted(&me, &them, &taunt) && me.Overrides == 1);
	them.Owner = theirs.get();
	them.IsAlive = false;
	Check("a dead source: none", !Library::Delta6::Taunted(&me, &them, &taunt) && me.Overrides == 1);
	them.IsAlive = true;
	me.Type = &bare;
	Check("no weapon for it: none", !Library::Delta6::Taunted(&me, &them, &taunt) && me.Overrides == 1);
	me.Type = &armed;

	Library::Clear();
	Check("not chosen: none", !Library::Delta6::Taunted(&me, &them, &taunt) && me.Overrides == 1);
	me.Type = nullptr;
	them.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
