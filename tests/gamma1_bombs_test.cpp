// Library Gamma 1 (Ares 0.1), part h3: Ivan bombs per weapon
// (IvanBomb.Warhead/Damage/Detachable/DestroysBridges/Delay/AttachSound/
// TickingSound/Image/FlickerRate) and the fuse over the whole shape.

#include "w12n_common.h"

#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

WeaponTypeClass & Weapon(char const * id)
{
	WeaponTypeClass & weapon = *new WeaponTypeClass; // kept, as the other tests' types
	std::strcpy(weapon.ID, id);
	return weapon;
}

void TestKeys()
{
	world->Reset();
	WarheadTypeClass & stock = *new WarheadTypeClass;
	world->Rules.IvanWarhead = &stock;
	world->Rules.IvanDamage = 100;
	world->Rules.IvanTimedDelay = 450;
	world->Rules.BombTickingSound = 5;
	world->Rules.BombAttachSound = 3;
	WeaponTypeClass & bomber = Weapon("G1BOMBER");
	WeaponTypeClass & plain = Weapon("G1PLAINBOMB");
	CCINIClass ini;
	ini.WriteString("G1BOMBER", "IvanBomb.Warhead", "G1BLAST");
	ini.WriteString("G1BOMBER", "IvanBomb.Damage", "250");
	ini.WriteString("G1BOMBER", "IvanBomb.Detachable", "no");
	ini.WriteString("G1BOMBER", "IvanBomb.DestroysBridges", "no");
	ini.WriteString("G1BOMBER", "IvanBomb.Delay", "120");
	ini.WriteString("G1BOMBER", "IvanBomb.AttachSound", "G1NOSUCH");
	ini.WriteString("G1PLAINBOMB", "Name", "plain");

	HouseClass & house = *new HouseClass; // kept
	FakeTechno ivan(AbstractType::Infantry);
	Place(ivan, Centre(4, 4));
	ivan.Owner = &house;
	FakeObject crate;
	Place(crate, Centre(7, 7));
	FakeObject barrel;
	Place(barrel, Centre(8, 8));
	BombListClass & list = BombListClass::Instance;
	int const bombs = list.Bombs.Count;
	Unsorted::CurrentFrame = 700;

	// Out of the series: gamemd's bomb, whatever the weapon.
	Library::Clear();
	Library::Read_Weapon_Type(&bomber, &ini);
	Library::Gamma1::Note_Bomb_Weapon(&bomber);
	list.Plant(&ivan, &crate);
	Library::Gamma1::Note_Bomb_Weapon(nullptr);
	BombClass * bomb = crate.AttachedBomb;
	Check("not chosen: gamemd's bomb", bomb != nullptr && bomb->DetonationFrame == 1150 && bomb->TickSound == 5
		&& Library::Gamma1::Bomb_Warhead(bomb, &stock) == &stock
		&& Library::Gamma1::Bomb_Damage(bomb, 100) == 100 && Library::Gamma1::Bomb_Detachable(bomb)
		&& Library::Gamma1::Bomb_Destroys_Bridges(bomb) && Library::Gamma1::Bomb_Attach_Sound(bomb, 3) == 3);
	delete bomb;
	crate.AttachedBomb = nullptr;
	list.Bombs.Count = bombs;

	Library::Select(Library::Id::Gamma1);
	Library::Read_Weapon_Type(&bomber, &ini);
	Library::Read_Weapon_Type(&plain, &ini);
	Library::Gamma1::Note_Bomb_Weapon(&bomber);
	list.Plant(&ivan, &crate);
	Library::Gamma1::Note_Bomb_Weapon(&plain);
	list.Plant(&ivan, &barrel);
	Library::Gamma1::Note_Bomb_Weapon(nullptr);
	bomb = crate.AttachedBomb;
	BombClass * const other = barrel.AttachedBomb;
	WarheadTypeClass * const blast = WarheadTypeClass::Find("G1BLAST");
	Check("delay: the weapon's", bomb != nullptr && bomb->PlantingFrame == 700 && bomb->DetonationFrame == 820);
	Check("ticking: the rules' without the key", bomb != nullptr && bomb->TickSound == 5);
	Check("blast: the weapon's warhead and damage", blast != nullptr
		&& Library::Gamma1::Bomb_Warhead(bomb, &stock) == blast && Library::Gamma1::Bomb_Damage(bomb, 100) == 250);
	Check("not detachable, bridges stand", !Library::Gamma1::Bomb_Detachable(bomb)
		&& !Library::Gamma1::Bomb_Destroys_Bridges(bomb));
	Check("attach sound: a name that is no sound, none", Library::Gamma1::Bomb_Attach_Sound(bomb, 3) == -1);
	Check("a weapon without keys: gamemd's bomb", other != nullptr && other->DetonationFrame == 1150
		&& Library::Gamma1::Bomb_Warhead(other, &stock) == &stock && Library::Gamma1::Bomb_Damage(other, 100) == 100
		&& Library::Gamma1::Bomb_Detachable(other) && Library::Gamma1::Bomb_Destroys_Bridges(other)
		&& Library::Gamma1::Bomb_Attach_Sound(other, 3) == 3);

	// Taken off the list as it goes (Update deletes a bomb without target;
	// no ticking sound for the one kept, there being no sounds here).
	BombClass * const kept = bomb;
	kept->TickSound = -1;
	other->Target = nullptr;
	barrel.AttachedBomb = nullptr;
	list.UpdateDelay = 30;
	list.Update();
	Check("update: the targetless bomb deleted", list.Bombs.Count == bombs + 1 && list.Bombs.Items[bombs] == kept);
	// A bomb made where it was takes none of its keys: the record goes with
	// it (by address only, never read through).
	Check("update: its keys dropped", Library::Gamma1::Bomb_Detachable(other));
	CCINIClass map;
	map.WriteString("G1BOMBER", "IvanBomb.Damage", "300");
	Library::Read_Weapon_Type(&bomber, &map);
	Check("a later read changes its keys only", Library::Gamma1::Bomb_Damage(bomb, 100) == 300
		&& !Library::Gamma1::Bomb_Detachable(bomb));
	list.Clear();
	Check("clear: every bomb's keys dropped", Library::Gamma1::Bomb_Detachable(bomb)
		&& Library::Gamma1::Bomb_Damage(bomb, 100) == 100);
	delete bomb;
	crate.AttachedBomb = nullptr;
	list.Bombs.Count = 0;
	list.UpdateDelay = 100;
	Library::Clear();
}

void TestFuse()
{
	world->Reset();
	world->Rules.IvanTimedDelay = 450;
	world->Rules.IvanIconFlickerRate = 8;
	alignas(SHPStruct) unsigned char raw[sizeof(SHPStruct)] = {};
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(raw);
	shape->Frames = 13;
	world->Rules.BOMBCURS_SHP = shape;
	WeaponTypeClass & quick = Weapon("G1QUICKBOMB");
	WeaponTypeClass & missing = Weapon("G1MISSINGBOMB");
	CCINIClass ini;
	ini.WriteString("G1QUICKBOMB", "IvanBomb.Delay", "120");
	ini.WriteString("G1QUICKBOMB", "IvanBomb.FlickerRate", "4");
	ini.WriteString("G1MISSINGBOMB", "IvanBomb.Image", "g1nosuch.shp");

	BombClass * const plain = new BombClass;
	plain->PlantingFrame = 1000;
	plain->DetonationFrame = 1450;
	BombClass * const fast = new BombClass;
	fast->PlantingFrame = 1000;
	fast->DetonationFrame = 1450;

	Library::Clear();
	Unsorted::CurrentFrame = 1440;
	Check("not chosen: gamemd's pairs of frames", plain->GetCurrentFlickerFrame() == 10);
	Unsorted::CurrentFrame = 1448;
	Check("not chosen: the flicker's second half", plain->GetCurrentFlickerFrame() == 11);

	Library::Select(Library::Id::Gamma1);
	Library::Read_Weapon_Type(&quick, &ini);
	Library::Read_Weapon_Type(&missing, &ini);
	Library::Gamma1::Note_Bomb_Weapon(&quick);
	Library::Gamma1::Arm_Bomb(fast);
	Library::Gamma1::Note_Bomb_Weapon(&missing);
	Library::Gamma1::Arm_Bomb(plain);
	Library::Gamma1::Note_Bomb_Weapon(nullptr);
	Check("arm: the delay from the planting frame", fast->DetonationFrame == 1120 && plain->DetonationFrame == 1450);
	// 450 frames over 12: 37 a frame.
	Unsorted::CurrentFrame = 1440;
	Check("whole shape: frame 11 where gamemd shows 10", plain->GetCurrentFlickerFrame() == 11);
	Unsorted::CurrentFrame = 1448;
	Check("whole shape: the 13th frame in the flicker", plain->GetCurrentFlickerFrame() == 12);
	Unsorted::CurrentFrame = 1600;
	Check("whole shape: at most the last frame", plain->GetCurrentFlickerFrame() == 12);
	// 120 frames over 12: 10 a frame; the weapon's flicker of 4.
	Unsorted::CurrentFrame = 1035;
	Check("own delay and flicker: first half", fast->GetCurrentFlickerFrame() == 3);
	Unsorted::CurrentFrame = 1037;
	Check("own delay and flicker: second half", fast->GetCurrentFlickerFrame() == 4);
	Check("image: a shape not found, bombcurs.shp", Library::Gamma1::Bomb_Image(plain, shape) == shape
		&& Library::Gamma1::Bomb_Image(fast, shape) == shape);
	plain->DeathBomb = 1;
	Check("a death bomb: gamemd's frame 12", plain->GetCurrentFlickerFrame() == 12);
	plain->DeathBomb = 0;
	shape->Frames = 1;
	Check("a shape of one frame: it", plain->GetCurrentFlickerFrame() == 0);
	shape->Frames = 13;
	fast->DetonationFrame = 1005;
	Unsorted::CurrentFrame = 1009;
	Check("a delay shorter than the frames: a frame a step", fast->GetCurrentFlickerFrame() == 9);
	world->Rules.BOMBCURS_SHP = nullptr;
	delete plain;
	delete fast;
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	TestKeys();
	TestFuse();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
