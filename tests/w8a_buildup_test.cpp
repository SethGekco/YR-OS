// VERIFIES 0x465960 (BuildingTypeClass::LoadBuildup, slot 48)
// VERIFIES 0x4513D0 (BuildingClass::GetImage, slot 27)
// The build-up shape of a building type, read from its file on demand, and
// the building's choice between it and the type's shape. The shape files
// are small ones the test writes into its working directory and removes
// again. Expected values are worked out by hand from the disassembly.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "graphics/shpstruct.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

void WriteFile(char const * name, unsigned char const * bytes, int count)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fwrite(bytes, 1, static_cast<unsigned>(count), file);
	std::fclose(file);
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

// The name has no theater letter to set (it does not begin with G, N, C or
// Y and A or T), so the theater's own file is "w8a_bup.SHP"; the generic
// one has 'G' as its second character.
char const OwnName[] = "w8a_bup.SHP";
char const GenericName[] = "wGa_bup.SHP";

void Forget(BuildingTypeClass & type)
{
	if (type.Buildup != nullptr) {
		::operator delete(type.Buildup);
	}
	type.Buildup = nullptr;
	type.BuildupLoaded = false;
	type.BuildingAnimFrame[0].Start = 77;
	type.BuildingAnimFrame[0].Count = 77;
	type.BuildingAnimFrame[0].Duration = 77;
}

void TestLoadBuildup()
{
	static World world;
	// Shape headers: kind 0, width, height, frames (little-endian shorts).
	unsigned char const own[12] = {0, 0, 5, 0, 6, 0, 13, 0, 0xA1, 0xA2, 0xA3, 0xA4}; // 13 frames
	unsigned char const shared[10] = {0, 0, 7, 0, 8, 0, 20, 0, 0xB1, 0xB2};          // 20 frames
	unsigned char const empty[8] = {0, 0, 7, 0, 8, 0, 1, 0};                         // 1 frame
	std::remove(OwnName);
	std::remove(GenericName);
	WriteFile(OwnName, own, 12);
	WriteFile(GenericName, shared, 10);

	static BuildingTypeClass type;
	std::strcpy(type.BuildupFile, "w8a_bup");
	world.Rules.BuildupTime = 0.0625;
	Forget(type);

	type.DemandLoadBuildup = false;
	Check("no demand loading: nothing is read", type.LoadBuildup() == nullptr && !type.BuildupLoaded);
	CheckIs("no demand loading: the frames are left alone", type.BuildingAnimFrame[0].Count, 77);

	type.DemandLoadBuildup = true;
	SHPStruct * const first = type.LoadBuildup();
	Check("the theater's own file is read", first != nullptr && type.Buildup == first && std::memcmp(first, own, 12) == 0);
	Check("and marked as loaded", type.BuildupLoaded);
	// 13 frames: 6 of build-up; 0.0625 * 900 / 6 = 9.375: 9 frames each.
	CheckIs("build-up starts at frame 0", type.BuildingAnimFrame[0].Start, 0);
	CheckIs("half the frames, toward zero", type.BuildingAnimFrame[0].Count, 6);
	CheckIs("the frame rate", type.BuildingAnimFrame[0].Duration, 9);
	// A shape once had is answered without reading or computing again.
	std::remove(OwnName);
	type.BuildingAnimFrame[0].Count = 55;
	Check("a shape once had is answered as it is", type.LoadBuildup() == first);
	CheckIs("without touching the frames", type.BuildingAnimFrame[0].Count, 55);

	// Without the theater's file the generic one: 20 frames, 10 of
	// build-up; 56.25 / 10 is cut to 5.
	Forget(type);
	SHPStruct * const second = type.LoadBuildup();
	Check("the generic file is read", second != nullptr && std::memcmp(second, shared, 10) == 0 && type.BuildupLoaded);
	CheckIs("generic: frames", type.BuildingAnimFrame[0].Count, 10);
	CheckIs("generic: rate cut to whole frames", type.BuildingAnimFrame[0].Duration, 5);
	Check("the type's file name is left alone", std::strcmp(type.BuildupFile, "w8a_bup") == 0);

	// A gate counts its stages.
	Forget(type);
	type.Gate = true;
	type.GateStages = 2;
	type.LoadBuildup();
	CheckIs("gate: stages + 1", type.BuildingAnimFrame[0].Count, 3);
	CheckIs("gate: rate", type.BuildingAnimFrame[0].Duration, 18);
	// The game's arithmetic rounds toward zero: the double nearest 0.06
	// lies below it, so 0.06 * 900 stays just under 54 (rounding to
	// nearest would give 54 exactly) and 54 / 3 comes out as 17.
	Forget(type);
	world.Rules.BuildupTime = 0.06;
	type.LoadBuildup();
	CheckIs("gate: 0.06 * 900 / 3 under the game's rounding", type.BuildingAnimFrame[0].Duration, 17);
	world.Rules.BuildupTime = 0.0625;
	type.Gate = false;

	// A shape of one frame has no build-up frame: rate 1.
	Forget(type);
	std::remove(GenericName);
	WriteFile(GenericName, empty, 8);
	type.LoadBuildup();
	CheckIs("one frame: none of build-up", type.BuildingAnimFrame[0].Count, 0);
	CheckIs("one frame: rate 1", type.BuildingAnimFrame[0].Duration, 1);
	CheckIs("one frame: start", type.BuildingAnimFrame[0].Start, 0);

	// Neither file: nothing, and nothing marked.
	Forget(type);
	std::remove(GenericName);
	Check("neither file", type.LoadBuildup() == nullptr && !type.BuildupLoaded);
	CheckIs("neither file: the frames are left alone", type.BuildingAnimFrame[0].Count, 77);

	// No file name: nothing is read.
	WriteFile(".SHP", own, 12);
	type.BuildupFile[0] = '\0';
	Check("no file name", type.LoadBuildup() == nullptr && !type.BuildupLoaded);
	std::remove(".SHP");
	std::strcpy(type.BuildupFile, "w8a_bup");
	type.DemandLoadBuildup = false;
}

void TestBuildingImage()
{
	static BuildingTypeClass type;
	static FakeBuilding building;
	building.Type = &type;
	// Stand-ins for the two shapes: only the pointers are compared.
	static unsigned char imageBytes[8];
	static unsigned char buildupBytes[8];
	SHPStruct * const image = reinterpret_cast<SHPStruct *>(imageBytes);
	SHPStruct * const buildup = reinterpret_cast<SHPStruct *>(buildupBytes);
	type.Image = image;
	type.Buildup = buildup;

	building.BState = 0;
	building.ActuallyPlacedOnMap = true;
	Check("building: in the build-up state", building.BuildingClass::GetImage() == buildup);
	building.BState = 2;
	Check("building: past it and placed", building.BuildingClass::GetImage() == image);
	building.ActuallyPlacedOnMap = false;
	Check("building: not placed yet", building.BuildingClass::GetImage() == buildup);
	building.BState = 0;
	Check("building: neither", building.BuildingClass::GetImage() == buildup);
	type.Image = nullptr;
	type.Buildup = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestLoadBuildup();
	TestBuildingImage();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
