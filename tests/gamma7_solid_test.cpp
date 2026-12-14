// Library Gamma 7 (Ares 0.A): the Solid Buildings rework. [BuildingType]
// SolidHeight before the art's key; open gates and, with [CombatDamage]
// AlliedSolidTransparency, allies' buildings let projectiles by; an
// invisible projectile stops at a solid building on its line; a firer's
// line is blocked by an enemy's solid building above the projectile's
// SolidLevel (not by allies', open gates or lower levels; never for
// arcing projectiles). The hooks (TechnoClass::IsCloseEnough,
// FootClass::ApproachTarget, BulletClass::MoveTo) are checked by the code
// review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

BuildingTypeClass & Building(char const * id, int height)
{
	BuildingTypeClass & type = *new BuildingTypeClass(id); // kept: types outlive the arrays
	std::strcpy(type.ImageFile, id);
	type.Height = height;
	return type;
}

void Select(Library::Id id, CCINIClass & ini, BulletTypeClass & shell, BulletTypeClass & lob,
	std::initializer_list<BuildingTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_Bullet_Type(&shell, &ini);
	Library::Read_Bullet_Type(&lob, &ini);
	for (BuildingTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Read_General(&ini);
}

void TestSolid(World & world)
{
	BulletTypeClass & shell = *new BulletTypeClass("G7SOLIDSHELL"); // kept
	BulletTypeClass & lob = *new BulletTypeClass("G7SOLIDLOB");     // kept
	lob.Arcing = true;
	BuildingTypeClass & ruled = Building("G7SOLIDRULED", 4);
	BuildingTypeClass & art = Building("G7SOLIDART", 4);
	BuildingTypeClass & gate = Building("G7SOLIDGATE", 2);
	gate.Gate = true;
	WeaponTypeClass & gun = *new WeaponTypeClass("G7SOLIDGUN"); // kept
	gun.Projectile = &shell;
	WeaponTypeClass & mortar = *new WeaponTypeClass("G7SOLIDMORTAR"); // kept
	mortar.Projectile = &lob;
	CCINIClass ini;
	ini.WriteString("G7SOLIDSHELL", "SubjectToBuildings", "yes");
	ini.WriteString("G7SOLIDLOB", "SubjectToBuildings", "yes");
	ini.WriteString("G7SOLIDRULED", "SolidHeight", "2");
	ini.WriteString("G7SOLIDGATE", "SolidHeight", "-1");
	ini.WriteString("G7SOLIDGATE", "SolidLevel", "0");
	CCINIClass::INI_Art.WriteString("G7SOLIDART", "SolidHeight", "1");
	CCINIClass::INI_Art.WriteString("G7SOLIDRULED", "SolidHeight", "3");

	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = new HouseTypeClass("G7SOLIDMINE");     // kept
	theirs.Type = new HouseTypeClass("G7SOLIDTHEIRS"); // kept
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;

	FakeBuilding wall;
	wall.Type = &ruled;
	wall.Owner = &theirs;
	CellClass & cell = world.At(5, 5);
	cell.FirstObject = &wall;
	bool const active = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding looks only in a running game

	FakeUnit tank;
	tank.Owner = &mine;
	Place(tank, Centre(2, 5));
	FakeUnit enemy;
	enemy.Owner = &theirs;
	Place(enemy, Centre(9, 5));
	CoordStruct const from = Centre(2, 5);
	TypedFakeBullet bullet;
	bullet.Type = &shell;
	bullet.Owner = &tank;
	bullet.Height = 600;
	CoordStruct stop{};

	Select(Library::Id::Gamma6, ini, shell, lob, {&ruled, &art, &gate});
	Check("gamma6: the art's height (3)", Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	Check("gamma6: the line not asked", !Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));
	Check("gamma6: an invisible one flies on", !Library::Gamma7::Inviso_Stop(&bullet, from, enemy.Location, &stop));

	Select(Library::Id::Gamma7, ini, shell, lob, {&ruled, &art, &gate});
	Check("gamma7: [BuildingType] SolidHeight first (2)", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	bullet.Height = 200;
	Check("gamma7: below it, stopped", Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	wall.Type = &art;
	Check("gamma7: the art's key without one (1)", Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	bullet.Height = 300;
	Check("gamma7: above that, on", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	wall.Type = &ruled;

	Check("gamma7: an enemy's wall in the line", Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));
	Check("gamma7: not for an arcing one", !Library::Gamma7::Line_Blocked(&tank, from, &enemy, &mortar));
	Check("gamma7: not when it is the target", !Library::Gamma7::Line_Blocked(&tank, from, &wall, &gun));
	CoordStruct const beyond = Centre(2, 9);
	enemy.Location = Centre(9, 9);
	Check("gamma7: a clear line", !Library::Gamma7::Line_Blocked(&tank, beyond, &enemy, &gun));
	enemy.Location = Centre(9, 5);
	ini.WriteString("G7SOLIDSHELL", "SolidLevel", "1");
	Select(Library::Id::Gamma7, ini, shell, lob, {&ruled, &art, &gate});
	Check("gamma7: level 1 shot through (SolidLevel 1)", !Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));
	ini.WriteString("G7SOLIDRULED", "SolidLevel", "2");
	Select(Library::Id::Gamma7, ini, shell, lob, {&ruled, &art, &gate});
	Check("gamma7: level 2 blocks it", Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));
	wall.Owner = &mine;
	Check("gamma7: only an enemy's counts", !Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));
	wall.Owner = &theirs;
	mine.Allies = 1u << 1;
	Check("gamma7: an ally's neither", !Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));

	bullet.Height = 100;
	Check("gamma7: an ally's stops it by default", Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	ini.WriteString("CombatDamage", "AlliedSolidTransparency", "yes");
	Select(Library::Id::Gamma7, ini, shell, lob, {&ruled, &art, &gate});
	Check("gamma7: AlliedSolidTransparency lets it by", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	Check("gamma7: and an invisible one", !Library::Gamma7::Inviso_Stop(&bullet, from, enemy.Location, &stop));
	mine.Allies = 0;
	Check("gamma7: not an enemy's", Library::Gamma1::Hits_Solid_Building(&bullet, &cell));

	Check("gamma7: an invisible one stops at it", Library::Gamma7::Inviso_Stop(&bullet, from, enemy.Location, &stop)
		&& stop.X / 256 == 5 && stop.Y / 256 == 5);
	bullet.Target = &wall;
	Check("gamma7: unless it is the target", !Library::Gamma7::Inviso_Stop(&bullet, from, enemy.Location, &stop));
	bullet.Target = nullptr;
	bullet.Type = &lob;
	Check("gamma7: every projectile subject to buildings", Library::Gamma7::Inviso_Stop(&bullet, from, enemy.Location,
		&stop));
	bullet.Type = &shell;

	wall.Type = &gate;
	Check("gamma7: a closed gate is solid", Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	wall.CurrentMission = Mission::Open;
	wall.UnloadTimer.State1 = false;
	wall.UnloadTimer.State2 = true;
	Check("gamma7: an open gate never", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell)
		&& !Library::Gamma7::Inviso_Stop(&bullet, from, enemy.Location, &stop)
		&& !Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));
	wall.CurrentMission = Mission::Guard;
	wall.UnloadTimer.State1 = true;
	Check("gamma7: its level 0 shot through", !Library::Gamma7::Line_Blocked(&tank, from, &enemy, &gun));
	wall.Type = &ruled;

	Library::Clear();
	Game::IsActive = active;
	cell.FirstObject = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestSolid(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
