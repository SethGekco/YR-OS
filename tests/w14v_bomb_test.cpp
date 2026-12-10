// VERIFIES 0x4385D0
// VERIFIES 0x4393F0
// VERIFIES 0x438670 (BombClass::~BombClass, the plain destructor: the same body)
// VERIFIES 0x438E70
// VERIFIES 0x4391C0
// VERIFIES 0x439260
// VERIFIES 0x46BBC0
// VERIFIES 0x46C790
// VERIFIES 0x46BEE0
// Ivan bombs and projectile types (wave 14a, vehicle range): the bomb's
// constructor and deleting destructor, the bomb list's Plant and its saved
// game part (Save (?), Load (?)), and BulletTypeClass's constructor,
// FindOrAllocate and LoadFromINI, on the wave 10a world.
//
// Expected values by hand from the disassembly. ObjectTypeClass::LoadFromINI
// (0x5F92D0) and LoadVoxel (0x5F8110) are converted (wave 14b) and real:
// the object type's part reads Strength from the same section and fails
// without one; a voxel type with no body file releases its turret voxel.
// The art INI (CCINIClass::INI_Art) is empty, so the art keys keep their
// values and the Trailer is not looked up; no picture is in the mix
// cache, so the theater image stays null. The armor lookup by name the
// object type's part asks (ArmorType_FindIndex 0x772A50) is real since
// wave 14b: "steel" is the eighth of the eleven names, 7.
#include "w12n_common.h"

#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "object/pointerexpirednotification.h"
#include "trigger/triggerimage.h"
#include "types/weapontypeclass.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

void TestBomb()
{
	world->Rules.BombTickingSound = 77;
	int const count = BombClass::Array.Count;
	{
		BombClass bomb;
		Check("bomb: no house, target, ticking or harm done", bomb.OwnerHouse == nullptr && bomb.Target == nullptr
			&& bomb.ShouldPlayTickingSound == 0 && !bomb.Harmless);
		CheckIs("bomb: the rules' ticking sound", bomb.TickSound, 77);
		Check("bomb: in the list", BombClass::Array.Count == count + 1 && BombClass::Array.Items[count] == &bomb);
	}
	CheckIs("bomb: out of the list again", BombClass::Array.Count, count);
	BombClass * const first = new BombClass;
	BombClass * const second = new BombClass;
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(first);
	delete first;
	bool found = false;
	for (int i = 0; i < BombClass::Array.Count; ++i) {
		found = found || reinterpret_cast<std::uintptr_t>(BombClass::Array.Items[i]) == address;
	}
	Check("deleted: out of the list, the rest closed up", !found && BombClass::Array.Count == count + 1
		&& BombClass::Array.Items[count] == second);
	delete second;
	CheckIs("deleted: both gone", BombClass::Array.Count, count);
	world->Rules.BombTickingSound = -1;
}

void TestPlant()
{
	world->Reset();
	HouseClass & house = *new HouseClass;
	FakeTechno ivan(AbstractType::Infantry);
	Place(ivan, Centre(4, 4));
	ivan.Owner = &house;
	FakeTechno tank(AbstractType::Unit);
	Place(tank, Centre(6, 6));
	FakeObject crate;
	Place(crate, Centre(7, 7));
	BombListClass & list = BombListClass::Instance;
	int const bombs = list.Bombs.Count;
	int const all = BombClass::Array.Count;
	list.UpdateDelay = 30;
	Unsorted::CurrentFrame = 700;
	world->Rules.IvanTimedDelay = 450;

	list.Plant(&tank, &crate);
	list.Plant(nullptr, &crate);
	list.Plant(&ivan, nullptr);
	Check("plant: not infantry, no planter or no target: nothing", list.Bombs.Count == bombs
		&& BombClass::Array.Count == all && crate.AttachedBomb == nullptr && list.UpdateDelay == 30);

	list.Plant(&ivan, &crate);
	BombClass * const bomb = crate.AttachedBomb;
	Check("plant: a bomb on the target, in both lists", bomb != nullptr && list.Bombs.Count == bombs + 1
		&& list.Bombs.Items[bombs] == bomb && BombClass::Array.Count == all + 1);
	Check("plant: the planter, its house, the target", bomb != nullptr && bomb->Owner == &ivan
		&& bomb->OwnerHouse == &house && bomb->Target == &crate && bomb->DeathBomb == 0);
	Check("plant: planted now, going off 450 frames on", bomb != nullptr && bomb->PlantingFrame == 700
		&& bomb->DetonationFrame == 1150);
	CheckIs("plant: visibility worked out on the next update", list.UpdateDelay, 1);
	list.UpdateDelay = 30;
	list.Plant(&ivan, &crate);
	Check("plant: a target with a bomb, nothing", list.Bombs.Count == bombs + 1 && crate.AttachedBomb == bomb
		&& list.UpdateDelay == 30);
	list.Plant(&ivan, &tank);
	Check("plant: any object", tank.AttachedBomb != nullptr && list.Bombs.Count == bombs + 2
		&& tank.AttachedBomb->Target == &tank);
	delete tank.AttachedBomb;
	delete bomb;
	tank.AttachedBomb = nullptr;
	crate.AttachedBomb = nullptr;
	list.Bombs.Count = bombs;
	list.UpdateDelay = 100;
}

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

struct FailingWrite : ByteStream
{
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (++Writes == FailAt) {
			return static_cast<long>(0x80004005u);
		}
		return ByteStream::Write(buffer, count, written);
	}
	int Writes = 0;
	int FailAt = 0;
};

void TestSaveLoad()
{
	BombListClass saved;
	saved.Bombs.AddItem(Fake<BombClass>(0x1000));
	saved.Bombs.AddItem(Fake<BombClass>(0x2000));
	saved.Detectors.AddItem(Fake<TechnoClass>(0x3000));
	ByteStream stream;
	CheckIs("save: 0", saved.Save(&stream), 0);
	Check("save: 2, the ids, 1, the id", stream.Bytes.size() == 20 && stream.Word(0) == 2 && stream.Word(4) == 0x1000
		&& stream.Word(8) == 0x2000 && stream.Word(12) == 1 && stream.Word(16) == 0x3000);
	for (int fail = 1; fail <= 5; ++fail) {
		FailingWrite failing;
		failing.FailAt = fail;
		Check("save: a failed write answered, nothing after it",
			static_cast<int>(saved.Save(&failing)) < 0 && failing.Writes == fail);
	}
	BombListClass empty;
	ByteStream none;
	CheckIs("save: empty lists", empty.Save(&none), 0);
	Check("save: two zero counts", none.Bytes.size() == 8 && none.Word(0) == 0 && none.Word(4) == 0);

	// Load appends; the first `count` entries go to the swizzle manager:
	// with one already there, that one and the first id read (quirk), not
	// the second.
	ClearSwizzles();
	BombListClass loaded;
	loaded.Bombs.AddItem(Fake<BombClass>(0x9000));
	ByteStream in;
	in.Bytes = stream.Bytes;
	CheckIs("load: 0", loaded.Load(&in), 0);
	CheckIs("load: everything read", static_cast<long long>(in.Position), 20);
	Check("load: appended", loaded.Bombs.Count == 3 && loaded.Detectors.Count == 1);
	SwizzleManagerClass const & swizzle = SwizzleManagerClass::Instance;
	CheckIs("load: three requests", swizzle.Swizzles_Old.Count, 3);
	if (swizzle.Swizzles_Old.Count == 3 && loaded.Bombs.Count == 3) {
		SwizzlePointerClass const * const r = swizzle.Swizzles_Old.Items;
		Check("load: the first two bombs, then the detector", r[0].ID == 0x9000 && r[0].Pointer == &loaded.Bombs.Items[0]
			&& r[1].ID == 0x1000 && r[1].Pointer == &loaded.Bombs.Items[1] && r[2].ID == 0x3000
			&& r[2].Pointer == &loaded.Detectors.Items[0]);
		Check("load: the third bomb's id left as read",
			reinterpret_cast<std::uintptr_t>(loaded.Bombs.Items[2]) == 0x2000);
	}
	ClearSwizzles();
	// An empty stream: the counts stay 0, nothing appended.
	BombListClass shortLoad;
	ByteStream little;
	CheckIs("load: an empty stream, 0", shortLoad.Load(&little), 0);
	Check("load: an empty stream, nothing", shortLoad.Bombs.Count == 0 && shortLoad.Detectors.Count == 0
		&& swizzle.Swizzles_Old.Count == 0);
	loaded.Bombs.Clear();
	loaded.Detectors.Clear();
	saved.Bombs.Clear();
	saved.Detectors.Clear();
}

BulletTypeClass * cannon = nullptr;

void TestTypeConstructor()
{
	int const types = BulletTypeClass::Array.Count;
	int const listeners = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	cannon = new BulletTypeClass("Cannon");
	Check("type: its id, in the list and the type listeners", std::strcmp(cannon->ID, "Cannon") == 0
		&& BulletTypeClass::Array.Count == types + 1 && BulletTypeClass::Array.Items[types] == cannon
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == listeners + 1
		&& PointerExpiredNotification::NotifyInvalidType.Array.Items[listeners] == cannon);
	BulletTypeClass const & t = *cannon;
	Check("type: the flags clear but Shadow, NoRotate, AG", !t.Airburst && !t.Floater && !t.SubjectToCliffs
		&& !t.SubjectToElevation && !t.SubjectToWalls && !t.VeryHigh && t.Shadow && !t.Arcing && !t.Dropping
		&& !t.Level && !t.Inviso && !t.Proximity && !t.Ranged && t.NoRotate && !t.Inaccurate && !t.FlakScatter
		&& !t.AA && t.AG && !t.Degenerates && !t.Bouncy && !t.AnimPalette && !t.FirersPalette && !t.Vertical
		&& !t.Scalable && !t.Flat);
	Check("type: acceleration 3, spawn delay 3, cluster 1, elasticity 0.75", t.Acceleration == 3
		&& t.SpawnDelay == 3 && t.Cluster == 1 && t.Elasticity == 0.75);
	Check("type: no weapons, trailer, counts", t.AirburstWeapon == nullptr && t.ShrapnelWeapon == nullptr
		&& t.ShrapnelCount == 0 && t.DetonationAltitude == 0 && t.Color == 0 && t.Trailer == nullptr && t.ROT == 0
		&& t.CourseLockDuration == 0 && t.ScaledSpawnDelay == 0 && t.Arm == 0 && t.AnimLow == 0 && t.AnimHigh == 0
		&& t.AnimRate == 0);
	Check("type: logic, off the radar, not selectable, not a target, insignificant, immune",
		t.IsLogic && t.RadarInvisible && !t.Selectable && !t.LegalTarget && t.Insignificant && t.Immune
		&& !t.AllowCellContent);
	BulletTypeClass * const next = new BulletTypeClass("Cannon2");
	CheckIs("type: the next unique id", next->UniqueID, cannon->UniqueID + 1);
}

void TestFindOrAllocate()
{
	int const types = BulletTypeClass::Array.Count;
	Check("find: none", BulletTypeClass::FindOrAllocate("none") == nullptr
		&& BulletTypeClass::FindOrAllocate("NONE") == nullptr && BulletTypeClass::FindOrAllocate("<None>") == nullptr);
	Check("find: by id, any case", BulletTypeClass::FindOrAllocate("cAnNoN") == cannon);
	CheckIs("find: nothing made", BulletTypeClass::Array.Count, types);
	BulletTypeClass * const made = BulletTypeClass::FindOrAllocate("Flak");
	Check("find: a new one at the end", made != nullptr && BulletTypeClass::Array.Count == types + 1
		&& BulletTypeClass::Array.Items[types] == made && std::strcmp(made->ID, "Flak") == 0 && made->Cluster == 1);
	Check("find: then found", BulletTypeClass::FindOrAllocate("flak") == made);
}

void TestLoadFromINI()
{
	CCINIClass ini;
	char const * const keys[][2] = {
		{"Arm", "4"}, {"ROT", "12"}, {"CourseLockDuration", "7"}, {"Elasticity", "0.5"}, {"Acceleration", "9"},
		{"Arcing", "yes"}, {"Floater", "yes"}, {"SubjectToCliffs", "yes"}, {"SubjectToElevation", "yes"},
		{"SubjectToWalls", "yes"}, {"VeryHigh", "yes"}, {"Shadow", "no"}, {"Dropping", "yes"}, {"Level", "yes"},
		{"Inviso", "yes"}, {"Proximity", "yes"}, {"Ranged", "yes"}, {"Inaccurate", "yes"}, {"FlakScatter", "yes"},
		{"AA", "yes"}, {"AG", "no"}, {"Degenerates", "yes"}, {"Bouncy", "yes"}, {"Airburst", "yes"}, {"Cluster", "5"},
		{"Scalable", "yes"}, {"Image", "SHELLART"}, {"AirburstWeapon", "Bomblets"}, {"ShrapnelWeapon", "Shards"},
		{"ShrapnelCount", "-3"}, {"DetonationAltitude", "900"}, {"Vertical", "yes"}, {"FirersPalette", "yes"},
	};
	for (auto const & key : keys) {
		ini.WriteString("Shell", key[0], key[1]);
	}
	ini.WriteString("Shell", "Strength", "60");
	ini.WriteString("Shell", "Armor", "steel");
	BulletTypeClass & shell = *new BulletTypeClass("Shell");

	int const weapons = WeaponTypeClass::Array.Count;
	Check("ini: true", shell.LoadFromINI(&ini));
	Check("ini: the object type's part of this section", shell.Strength == 60 && shell.Armor == 7);
	Check("ini: the numbers", shell.Arm == 4 && shell.ROT == 12 && shell.CourseLockDuration == 7
		&& shell.Elasticity == 0.5 && shell.Acceleration == 9 && shell.Cluster == 5 && shell.ShrapnelCount == -3
		&& shell.DetonationAltitude == 900);
	Check("ini: the flags", shell.Arcing && shell.Floater && shell.SubjectToCliffs && shell.SubjectToElevation
		&& shell.SubjectToWalls && shell.VeryHigh && !shell.Shadow && shell.Dropping && shell.Level && shell.Inviso
		&& shell.Proximity && shell.Ranged && shell.Inaccurate && shell.FlakScatter && shell.AA && !shell.AG
		&& shell.Degenerates && shell.Bouncy && shell.Airburst && shell.Scalable && shell.Vertical
		&& shell.FirersPalette);
	Check("ini: the image name", std::strcmp(shell.ImageFile, "SHELLART") == 0);
	Check("ini: the art keys kept (an empty art file)", shell.SpawnDelay == 3 && shell.NoRotate && !shell.Flat
		&& shell.Trailer == nullptr && shell.AnimRate == 0 && !shell.AnimPalette);
	Check("ini: the two weapons made", WeaponTypeClass::Array.Count == weapons + 2 && shell.AirburstWeapon != nullptr
		&& std::strcmp(shell.AirburstWeapon->ID, "Bomblets") == 0 && shell.ShrapnelWeapon != nullptr
		&& std::strcmp(shell.ShrapnelWeapon->ID, "Shards") == 0);
	// Not a voxel: LoadVoxel not asked, a turret voxel stays.
	VoxLib * const turret = new VoxLib();
	shell.TurretVoxel.VXL = turret;
	Check("ini: again, not a voxel", shell.LoadFromINI(&ini) && shell.TurretVoxel.VXL == turret);
	WeaponTypeClass * const bomblets = shell.AirburstWeapon;
	Check("ini: the weapons found again", shell.AirburstWeapon == bomblets && WeaponTypeClass::Array.Count == weapons + 2);
	// A voxel: LoadVoxel finds no SHELLART.VXL, fails and releases the
	// turret voxel.
	shell.Voxel = true;
	Check("ini: a voxel, true", shell.LoadFromINI(&ini));
	Check("ini: a voxel without a body file, the turret voxel released", shell.TurretVoxel.VXL == nullptr
		&& shell.MainVoxel.VXL == nullptr);

	// No section: the object type's part fails, so false and everything
	// kept, the weapons too.
	BulletTypeClass & other = *new BulletTypeClass("Other");
	other.Inviso = true;
	other.AirburstWeapon = bomblets;
	Check("ini: no section, false", !other.LoadFromINI(&ini));
	Check("ini: no section, the values kept", other.Arm == 0 && other.Cluster == 1 && other.Shadow && other.AG
		&& other.AirburstWeapon == bomblets && other.ShrapnelWeapon == nullptr
		&& std::strcmp(other.ImageFile, "Other") == 0 && other.Strength == 0);
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestBomb();
	TestPlant();
	TestSaveLoad();
	TestTypeConstructor();
	TestFindOrAllocate();
	TestLoadFromINI();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
