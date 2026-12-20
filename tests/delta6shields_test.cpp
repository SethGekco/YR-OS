// Library Delta 6 (Phobos 0.5), shields (src/library/delta2shields.cpp by
// Delta_Series()) on the wave 10a world: InheritArmor.Allowed= and
// InheritArmor.Disallowed= narrowing Delta 4's InheritArmorFromTechno=.
#include "w10a_world.h"
#include "fakes.h"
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

} // namespace

int main()
{
	static World world;
	Test(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
