// Every building type's and animation type's art for a theater (wave 18,
// lower range): BuildingTypeClass::Init and AnimTypeClass::Init.
//
// Expected values by hand from the disassembly. The shapes are the test's,
// put in MixFileClass::Retrieve's cache under their names (as
// w18m_middlemisc_test does), so nothing is read from disk; the type
// lists are the test's own arrays, swapped in and back.
// VERIFIES 0x45E970
// VERIFIES 0x427940
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "object/imagename.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Remember(char const * name, void * data)
{
	char upper[260];
	std::strncpy(upper, name, sizeof upper - 1);
	upper[sizeof upper - 1] = '\0';
	for (char * p = upper; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
	}
	CRCEngine crc;
	auto * const node = static_cast<MixFileClass::CacheNode *>(::operator new(sizeof(MixFileClass::CacheNode)));
	node->Left = nullptr;
	node->Right = nullptr;
	node->ID = static_cast<int>(crc(upper, static_cast<int>(std::strlen(upper))));
	node->Data = data;
	MixFileClass::CacheInsert(node, &MixFileClass::CacheRoot);
}

SHPStruct * Shape(short frames)
{
	SHPStruct * const shape = new SHPStruct{};
	shape->Frames = frames;
	return shape;
}

SHPStruct * Owned()
{
	return static_cast<SHPStruct *>(::operator new(sizeof(SHPStruct)));
}

bool FramesAre(BuildingTypeClass const & type, int start, int count, int duration)
{
	return type.BuildingAnimFrame[0].Start == start && type.BuildingAnimFrame[0].Count == count
		&& type.BuildingAnimFrame[0].Duration == duration;
}

void TestBuildingInit()
{
	static int powerOff;
	static int wrench;
	Remember("POWEROFF.SHP", &powerOff);
	Remember("WRENCH.SHP", &wrench);
	SHPStruct * const imageA = Shape(4);
	SHPStruct * const buildupA = Shape(10);
	SHPStruct * const buildupC = Shape(-4);
	SHPStruct * const buildupD = Shape(0);
	Remember("W18TA.DES", imageA);
	Remember("W18TAB.DES", buildupA);
	Remember("W18TCB.DES", buildupC);
	Remember("W18TDB.DES", buildupD);
	SHPStruct * const kept = Shape(1);

	// A: Theater, its shape and build-up from the archives (desert, "DES").
	BuildingTypeClass & a = *new BuildingTypeClass(); // never deleted (its destructor tells the rules)
	a.Theater = true;
	std::strcpy(a.ImageFile, "W18TA");
	std::strcpy(a.BuildupFile, "W18TAB");
	a.Image = kept; // dropped, not freed
	a.CloakRadiusInCells = 5;
	// B: Theater, both read on demand: the shapes given up.
	BuildingTypeClass & b = *new BuildingTypeClass(); // never deleted (its destructor tells the rules)
	b.Theater = true;
	b.DemandLoad = true;
	b.DemandLoadBuildup = true;
	b.Image = Owned();
	b.ImageAllocated = true;
	// Not its own: forgotten, not freed, with the fixes; the executable
	// frees it all the same, so the default build hands it a block.
	b.Buildup = Fixes::Enabled ? kept : Owned();
	b.BuildingAnimFrame[0] = {9, 9, 9};
	b.CloakRadiusInCells = 0x82; // -126 signed: not the largest
	// C: no shape file; a build-up of -4 frames: 75 / -4.
	BuildingTypeClass & c = *new BuildingTypeClass(); // never deleted (its destructor tells the rules)
	c.Theater = true;
	std::strcpy(c.ImageFile, "W18TC");
	std::strcpy(c.BuildupFile, "W18TCB");
	c.CloakRadiusInCells = 7;
	// D: a build-up of no frames: 1.
	BuildingTypeClass & d = *new BuildingTypeClass(); // never deleted (its destructor tells the rules)
	d.Theater = true;
	std::strcpy(d.ImageFile, "W18TC");
	std::strcpy(d.BuildupFile, "W18TDB");
	// E: neither Theater nor NewTheater: untouched.
	BuildingTypeClass & e = *new BuildingTypeClass(); // never deleted (its destructor tells the rules)
	e.Image = kept;
	e.DemandLoad = true;
	e.BuildingAnimFrame[0] = {1, 2, 3};
	// F: NewTheater with DemandLoad: the owned shape given up, then LoadArt
	// for the theater (the shape not fetched: DemandLoad).
	BuildingTypeClass & f = *new BuildingTypeClass(); // never deleted (its destructor tells the rules)
	f.NewTheater = true;
	f.DemandLoad = true;
	f.Image = Owned();
	f.ImageAllocated = true;
	f.DemandLoadBuildup = true;
	f.Buildup = Fixes::Enabled ? kept : Owned(); // as B's
	std::strcpy(f.ImageFile, "W18TF");

	BuildingTypeClass * items[6] = {&a, &b, &c, &d, &e, &f};
	DynamicVectorClass<BuildingTypeClass *> & array = BuildingTypeClass::Array;
	BuildingTypeClass ** const oldItems = array.Items;
	int const oldCount = array.Count;
	array.Items = items;
	array.Count = 6;
	BSurface * const oldMask = BuildingClass::CloakMask;
	BuildingClass::CloakMask = nullptr;

	BuildingTypeClass::Init(3);
	Check("building: the two shapes", BuildingClass::PowerOffShape == reinterpret_cast<SHPStruct *>(&powerOff)
		&& BuildingClass::WrenchShape == reinterpret_cast<SHPStruct *>(&wrench));
	Check("building A: shape and build-up", a.Image == imageA && a.Buildup == buildupA && FramesAre(a, 0, 10, 7));
	Check("building B: given up", b.Image == nullptr && !b.ImageAllocated && b.Buildup == nullptr && !b.BuildupLoaded
		&& FramesAre(b, 9, 9, 9));
	Check("building C: no shape, -4 frames", c.Image == nullptr && c.Buildup == buildupC && FramesAre(c, 0, -4, -18));
	Check("building D: no frames", d.Buildup == buildupD && FramesAre(d, 0, 0, 1));
	Check("building E: untouched", e.Image == kept && e.Buildup == nullptr && FramesAre(e, 1, 2, 3));
	char expected[0x40];
	std::strcpy(expected, "W18TF.SHP");
	ImageName_SetTheaterLetter(expected, 3);
	Check("building F: given up, LoadArt for the theater", f.Image == nullptr && !f.ImageAllocated && f.Buildup == nullptr
		&& std::strncmp(f.TheaterSpecificID, expected, 0x13) == 0);
	// The mask: the largest radius 7, plus 16.
	Check("building: the cloak mask", BuildingClass::CloakMask != nullptr && BuildingClass::CloakMask->Width == 23
		&& BuildingClass::CloakMask->Height == 23);
	BSurface * const first = BuildingClass::CloakMask;

	// No radius: the mask kept. An empty list: the shapes only.
	a.CloakRadiusInCells = 0;
	c.CloakRadiusInCells = 0;
	a.Theater = false;
	array.Count = 1;
	BuildingTypeClass::Init(0);
	Check("building: no radius, the mask kept", BuildingClass::CloakMask == first);
	BuildingClass::PowerOffShape = nullptr;
	array.Count = 0;
	BuildingTypeClass::Init(0);
	Check("building: no types, the shapes read", BuildingClass::PowerOffShape == reinterpret_cast<SHPStruct *>(&powerOff)
		&& BuildingClass::CloakMask == first);

	delete BuildingClass::CloakMask;
	BuildingClass::CloakMask = oldMask;
	array.Items = oldItems;
	array.Count = oldCount;
	BuildingClass::PowerOffShape = nullptr;
	BuildingClass::WrenchShape = nullptr;
}

struct Recording : AnimTypeClass
{
	int Calls = 0;
	int Theater2D = -9;
	void Load2DArt(int theater) override
	{
		++Calls;
		Theater2D = theater;
	}
};

void TestAnimInit()
{
	SHPStruct * const theaterShape = Shape(3);
	SHPStruct * const plainShape = Shape(2);
	Remember("W18AT.URB", theaterShape);
	Remember("W18AP.SHP", plainShape);
	SHPStruct * const kept = Shape(1);

	// Theater: its own picture freed, "<ID>.URB" (theater 2, urban).
	static Recording theater;
	std::strcpy(theater.ID, "W18AT");
	theater.Theater = true;
	theater.Image = Owned();
	theater.ImageAllocated = true;
	// Theater, no ".URB": "<ID>.SHP".
	static Recording plain;
	std::strcpy(plain.ID, "W18AP");
	plain.Theater = true;
	plain.Image = kept; // not its own: forgotten
	// Theater, neither file: none.
	static Recording none;
	std::strcpy(none.ID, "W18AN");
	none.Theater = true;
	none.Image = kept;
	// NewTheater: slot 40 with the theater.
	static Recording newTheater;
	newTheater.NewTheater = true;
	newTheater.Image = kept;
	// DemandLoad and Theater: its own picture freed and forgotten.
	static Recording demand;
	demand.DemandLoad = true;
	demand.Theater = true;
	demand.Image = Owned();
	demand.ImageAllocated = true;
	// DemandLoad and NewTheater: a picture not its own forgotten; no call.
	static Recording demandNew;
	demandNew.DemandLoad = true;
	demandNew.NewTheater = true;
	demandNew.Image = kept;
	// DemandLoad alone, and neither: untouched.
	static Recording demandOnly;
	demandOnly.DemandLoad = true;
	demandOnly.Image = kept;
	static Recording neither;
	neither.Image = kept;

	AnimTypeClass * items[8] = {&theater, &plain, &none, &newTheater, &demand, &demandNew, &demandOnly, &neither};
	DynamicVectorClass<AnimTypeClass *> & array = AnimTypeClass::Array;
	AnimTypeClass ** const oldItems = array.Items;
	int const oldCount = array.Count;
	array.Items = items;
	array.Count = 8;

	// Theater 2 is urban ("URB").
	AnimTypeClass::Init(2);
	Check("anim: theater file", theater.Image == theaterShape && !theater.ImageAllocated);
	Check("anim: .SHP after", plain.Image == plainShape);
	Check("anim: neither file", none.Image == nullptr);
	Check("anim: NewTheater, slot 40", newTheater.Calls == 1 && newTheater.Theater2D == 2 && newTheater.Image == kept);
	Check("anim: no slot 40 for the others", theater.Calls == 0 && demandNew.Calls == 0 && neither.Calls == 0);
	Check("anim: DemandLoad, given up", demand.Image == nullptr && !demand.ImageAllocated && demandNew.Image == nullptr);
	Check("anim: untouched", demandOnly.Image == kept && neither.Image == kept);

	array.Items = oldItems;
	array.Count = oldCount;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	static RulesClass rules;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	RulesClass * const savedRules = RulesClass::Instance;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	TestBuildingInit();
	TestAnimInit();

	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = savedRules;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_typeinit: all passed\n");
	return 0;
}
