// Library Gamma 7 (Ares 0.9): more facings. An SHP vehicle's Facings=
// past 8 (rounded down to a power of two) picks its frames' facing and
// puts the turret's frames after that many walking blocks; a weapon's 9 or
// more muzzle flashes are picked by firing direction among the largest
// power of two of them; a rotating projectile's AnimLength= frames for
// each facing, one every AnimRate= frames. The hooks (UnitClass::DrawAsSHP,
// TechnoClass::Fire's muzzle flash, BulletClass::GetAnimFrame) are checked
// by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

DirStruct Dir(unsigned short raw)
{
	DirStruct dir{};
	dir.Raw = raw;
	return dir;
}

void TestShapes()
{
	UnitTypeClass & type = *new UnitTypeClass("G7FTANK"); // kept
	FakeUnit tank;
	tank.Type = &type;
	tank.PrimaryFacing.SetCurrent(Dir(0x1000)); // a sixteenth turn
	type.Facings = 16;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	CheckIs("gamma6: gamemd's facing", Library::Gamma7::Shape_Facing(&tank, 5), 5);
	CheckIs("gamma6: the turret after eight", Library::Gamma7::Shape_Facings(&type), 8);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	CheckIs("gamma7: one of sixteen, an eighth turn on", Library::Gamma7::Shape_Facing(&tank, 5), 3);
	CheckIs("gamma7: the turret after sixteen", Library::Gamma7::Shape_Facings(&type), 16);
	type.Facings = 24;
	CheckIs("gamma7: 24 as sixteen", Library::Gamma7::Shape_Facings(&type), 16);
	type.Facings = 32;
	tank.PrimaryFacing.SetCurrent(Dir(0));
	CheckIs("gamma7: north of thirty-two", Library::Gamma7::Shape_Facing(&tank, 5), 4);
	type.Facings = 8;
	CheckIs("gamma7: eight, gamemd's", Library::Gamma7::Shape_Facing(&tank, 5), 5);
	CheckIs("gamma7: eight's turret", Library::Gamma7::Shape_Facings(&type), 8);

	WeaponTypeClass & gun = *new WeaponTypeClass("G7FGUN"); // kept
	AnimTypeClass * flashes[16];
	for (AnimTypeClass * & flash : flashes) {
		flash = new AnimTypeClass; // kept
		gun.Anim.AddItem(flash);
	}
	AnimTypeClass * const first = flashes[0];
	tank.PrimaryFacing.SetCurrent(Dir(0x1000));
	Check("gamma7: sixteen flashes", Library::Gamma7::Facing_Flash(&tank, &gun, first) == flashes[3]);
	gun.Anim.Count = 12;
	Check("gamma7: twelve as eight", Library::Gamma7::Facing_Flash(&tank, &gun, first) == flashes[2]);
	gun.Anim.Count = 8;
	Check("gamma7: eight, gamemd's", Library::Gamma7::Facing_Flash(&tank, &gun, first) == first);
	gun.Anim.Count = 16;
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: the first of sixteen", Library::Gamma7::Facing_Flash(&tank, &gun, first) == first);
	gun.Anim.Count = 0;
	Library::Clear();
}

void TestProjectile()
{
	BulletTypeClass & type = *new BulletTypeClass("G7FSHELL"); // kept
	type.AnimRate = 2;
	CCINIClass ini;
	ini.WriteString("G7FSHELL", "AnimLength", "4");
	TypedFakeBullet shell;
	shell.Type = &type;
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 10;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_Bullet_Type(&type, &ini);
	CheckIs("gamma6: the facing's frame", Library::Gamma7::Rotating_Frame(&shell, 5), 5);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_Bullet_Type(&type, &ini);
	CheckIs("gamma7: the facing's fourth block, its second frame", Library::Gamma7::Rotating_Frame(&shell, 5), 21);
	Unsorted::CurrentFrame = 17;
	CheckIs("gamma7: by the clock", Library::Gamma7::Rotating_Frame(&shell, 5), 20);
	type.AnimRate = 0;
	CheckIs("gamma7: AnimRate=0 holds the first", Library::Gamma7::Rotating_Frame(&shell, 5), 20);
	Library::Clear();
	Unsorted::CurrentFrame = frame;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestShapes();
	TestProjectile();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
