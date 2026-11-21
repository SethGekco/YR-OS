// The IUnknown/IPersist slots of AbstractClass and the Size and GetClassID
// slots of the classes of the lower range.
//
// VERIFIES 0x410300 (AbstractClass::AddRef), VERIFIES 0x410310 (Release),
// VERIFIES 0x410450 (IsDirty), VERIFIES 0x4103E0 (GetSizeMax),
// VERIFIES 0x4104A0 (GetOwningHouse), VERIFIES 0x4104B0 (GetArrayIndex),
// VERIFIES 0x4104C0 (GetCoords), VERIFIES 0x410520 (IsOnFloor),
// VERIFIES 0x410530 (IsInAir), VERIFIES 0x410C20
// (AbstractTypeClass::LoadTheaterSpecificArt).
// Size: VERIFIES 0x41C170 (Aircraft), VERIFIES 0x41CFC0 (AircraftType), VERIFIES 0x41FFE0
// (AITriggerType), VERIFIES 0x420D90 (AlphaShape), VERIFIES 0x426530 (Anim), VERIFIES 0x428E70
// (AnimType), VERIFIES 0x436900 (BuildingLight), VERIFIES 0x4393D0 (Bomb), VERIFIES 0x459E70
// (Building), VERIFIES 0x465DA0 (BuildingType), VERIFIES 0x46B540 (Bullet), VERIFIES 0x46C860
// (BulletType), VERIFIES 0x46D070 (Campaign), VERIFIES 0x4729A0 (CaptureManager), VERIFIES 0x487E70
// (Cell), VERIFIES 0x4A7C70 (DiskLaser), VERIFIES 0x4CA760 (Factory).
// GetClassID: VERIFIES 0x41C190 (Aircraft), VERIFIES 0x41CEB0 (AircraftType),
// VERIFIES 0x41E500 (AITriggerType), VERIFIES 0x420D40 (AlphaShape), VERIFIES 0x426540 (Anim),
// VERIFIES 0x428990 (AnimType), VERIFIES 0x436910 (BuildingLight), VERIFIES 0x438B00 (Bomb), VERIFIES 0x459E80
// (Building), VERIFIES 0x465380 (BuildingType), VERIFIES 0x46B560 (Bullet), VERIFIES 0x46C750
// (BulletType), VERIFIES 0x46CF80 (Campaign), VERIFIES 0x472960 (CaptureManager), VERIFIES 0x485200
// (Cell), VERIFIES 0x4A7C30 (DiskLaser), VERIFIES 0x4CA230 (Factory).
//
// Expected values by hand: each Size is the constant its function returns
// and each class id the four dwords its function stores, copied from the
// pseudocode into the table below (the sources hold the ids in GUID form,
// so the comparison also checks the byte order).

#include "fakes.h"
#include "w12a_typerules.h"
#include "rules/rulesclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "alphashape/alphashapeclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "campaign/campaignclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "disklaser/disklaserclass.h"
#include "factory/factoryclass.h"
#include "graphics/shpstruct.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>

static int failures = 0;

static void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Size and class id of one object against the pseudocode's constants.
// `extra`: the bytes a class's own GetSizeMax adds (wave 19b:
// TechnoTypeClass's, 0x7170A0, adds 4 and 4 an item for each of its 18
// lists; the types made here have them empty: 72).
static void CheckKind(char const * what, AbstractClass const & object, int size, unsigned a, unsigned b, unsigned c,
	unsigned d, int extra = 0)
{
	char text[96];
	std::snprintf(text, sizeof text, "%s: Size", what);
	Check(text, object.Size() == size);

	ClassID id;
	std::memset(&id, 0xEE, sizeof id);
	unsigned words[4];
	long const result = object.GetClassID(&id);
	std::memcpy(words, &id, sizeof words);
	std::snprintf(text, sizeof text, "%s: GetClassID", what);
	Check(text, result == 0 && words[0] == a && words[1] == b && words[2] == c && words[3] == d);
	std::snprintf(text, sizeof text, "%s: GetClassID(null) is E_POINTER", what);
	Check(text, object.GetClassID(nullptr) == static_cast<long>(0x80004003u));

	// GetSizeMax goes through the Size slot: four bytes more, high half 0
	// (and the class's own bytes).
	unsigned long long max = ~0ull;
	std::snprintf(text, sizeof text, "%s: GetSizeMax", what);
	Check(text, object.GetSizeMax(&max) == 0 && max == static_cast<unsigned long long>(size) + 4 + extra);
}

// The smallest concrete AbstractClass: nothing overridden but the kind.
class Plain : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// The same for AbstractTypeClass, built the loading way (nothing registered).
class PlainType : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// AbstractClass's own slots.
	{
		Plain plain;
		Check("AddRef answers 1", plain.AddRef() == 1 && plain.AddRef() == 1);
		Check("Release answers 1", plain.Release() == 1 && plain.Release() == 1);
		Check("neither counts", plain.RefCount == 0);
		plain.Dirty = true;
		Check("a dirty object: S_OK", plain.IsDirty() == 0);
		plain.Dirty = false;
		Check("a clean object: S_FALSE", plain.IsDirty() == 1);
		Check("no house", plain.GetOwningHouse() == nullptr);
		Check("array index 0", plain.GetArrayIndex() == 0);
		CoordStruct coords{7, 8, 9};
		Check("coords (0, 0, 0), returned", plain.GetCoords(&coords) == &coords && coords.X == 0 && coords.Y == 0
			&& coords.Z == 0);
		Check("not on the floor, not in the air", !plain.IsOnFloor() && !plain.IsInAir());
		// The abstract classes' stub slots: size 0, the id left alone.
		ClassID id;
		std::memset(&id, 0x5A, sizeof id);
		Check("the stub slots", plain.Size() == 0 && plain.GetClassID(&id) == 0 && id.Data1 == 0x5A5A5A5Au);
		unsigned long long max = ~0ull;
		Check("GetSizeMax of size 0", plain.GetSizeMax(&max) == 0 && max == 4);
		Check("GetSizeMax(null)", plain.GetSizeMax(nullptr) == static_cast<long>(0x80004003u));
	}

	// AbstractTypeClass::LoadTheaterSpecificArt: nothing happens.
	{
		PlainType type;
		std::strcpy(type.ID, "SLOT5B");
		char before[sizeof(PlainType)];
		std::memcpy(before, static_cast<void *>(&type), sizeof before);
		type.AbstractTypeClass::LoadTheaterSpecificArt(3);
		Check("LoadTheaterSpecificArt changes nothing", std::memcmp(before, static_cast<void *>(&type), sizeof before) == 0);
	}

	// Sizes and class ids.
	{
		FakeAircraft aircraft;
		CheckKind("Aircraft", aircraft, 0x6D8, 0x0E272DC2, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24);
		AircraftTypeClass aircraftType;
		CheckKind("AircraftType", aircraftType, 0xE10, 0xAE8B33D9, 0x11D2061C, 0x6000A4AC, 0xB55B0508, 72);
		AITriggerTypeClass trigger;
		CheckKind("AITriggerType", trigger, 0x110, 0xBA093524, 0x11D24CF4, 0x100026BC, 0x4DB08F4B);
		FakeAnim anim;
		CheckKind("Anim", anim, 0x1C8, 0x0E272DC3, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24);
		AnimTypeClass animType;
		CheckKind("AnimType", animType, 0x378, 0xAE8B33DA, 0x11D2061C, 0x6000A4AC, 0xB55B0508);
		FakeBuildingLight light;
		CheckKind("BuildingLight", light, 0xE8, 0x54822258, 0x11D1D8A8, 0x600062B4, 0x79A9C697);
		// The bomb constructor (0x4385D0) reads the rules' BombTickingSound.
		static RulesClass bombRules;
		RulesClass * const savedRules = RulesClass::Instance;
		RulesClass::Instance = &bombRules;
		BombClass bomb;
		RulesClass::Instance = savedRules;
		CheckKind("Bomb", bomb, 0x5C, 0x0679E983, 0x11D3AD9D, 0x100016BE, 0x6CA1624B);
		FakeBuilding building;
		CheckKind("Building", building, 0x720, 0x0E272DC6, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24);
		BuildingTypeClass buildingType;
		CheckKind("BuildingType", buildingType, 0x1798, 0xAE8B33DB, 0x11D2061C, 0x6000A4AC, 0xB55B0508, 72);
		TypedFakeBullet bullet;
		CheckKind("Bullet", bullet, 0x160, 0x0E272DC9, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24);
		// ~BulletTypeClass tells the rules: they stay installed.
		RulesClass::Instance = &bombRules;
		BulletTypeClass bulletType;
		CheckKind("BulletType", bulletType, 0x2F8, 0x5AF2CE77, 0x11D20634, 0x6000A4AC, 0xB55B0508);
		CampaignClass campaign;
		CheckKind("Campaign", campaign, 0x3A0, 0xFFDAC848, 0x11D21517, 0x60007581, 0xB55B0508);
		CaptureManagerClass capture;
		CheckKind("CaptureManager", capture, 0x50, 0x0679E982, 0x11D3AD9D, 0x100016BE, 0x6CA1624B);
		CellClass cell;
		CheckKind("Cell", cell, 0x148, 0xC1BF99CE, 0x11D21A8C, 0x60007581, 0xB55B0508);
		DiskLaserClass laser;
		CheckKind("DiskLaser", laser, 0x40, 0x5230C9A8, 0x47EC846A, 0x957EA2BD, 0x491D5E44);
		FactoryClass factory;
		CheckKind("Factory", factory, 0x74, 0x34ECD9A8, 0x11D20AB0, 0x6000A7AC, 0xB55B0508);

		BuildingTypeClass shapeType;
		SHPStruct image{0, 30, 40, 1};
		shapeType.AlphaImage = &image;
		FakeObject object;
		object.TypePtr = &shapeType;
		AlphaShapeClass shape(&object, 5, 6);
		CheckKind("AlphaShape", shape, 0x40, 0x623C7584, 0x11D274E7, 0x6000F5B8, 0xED09C808);
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
