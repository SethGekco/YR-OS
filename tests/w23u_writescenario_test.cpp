// The scenario writer (wave 23b, upper range): ScenarioClass::
// Write_Scenario_INI 0x687CE0 and the smudge writer SmudgeClass::Write_INI
// 0x6B4DD0, on the W10a world (cells 0 .. 15 square). The tubes' writer
// (TubeClass::Write_INI 0x728280, converted in wave 24a) runs for real
// over one tube at a tunnel cell, whose line must reach the file. The
// writers already converted run for real; the file is read back
// (CCINIClass::ReadCCFile with the digest) and its sections looked at.
// Expected values by hand from the disassembly. The files are written in
// the test's own directory, w23u_writescenario.d.
//
// Not pinned: the preview made for the occasion (a multiplayer write
// without the map seed's picture): GeneratePreviewImage needs the map's
// tile types (tests/w18a_genpreview_test.cpp covers it).
#include "w10a_world.h"

#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "mapseed/mapseedclass.h"
#include "movie/movie.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "smudge/smudgeclass.h"
#include "smudge/smudgetypeclass.h"
#include "team/taskforceclass.h"
#include "tube/tubeclass.h"
#include "w13s_ddraw.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

using W10a::Check;

std::string Get(CCINIClass & ini, char const * section, char const * key)
{
	char buffer[256] = {};
	ini.ReadString(section, key, "<absent>", buffer, sizeof(buffer));
	return buffer;
}

bool Is(CCINIClass & ini, char const * section, char const * key, char const * expected)
{
	std::string const got = Get(ini, section, key);
	if (got != expected) {
		std::printf("  [%s] %s = '%s', expected '%s'\n", section, key, got.c_str(), expected);
		return false;
	}
	return true;
}

// The tube's line read back whole (it is longer than Get's buffer).
bool Is_Tube_Line(CCINIClass & ini, std::string const & expected)
{
	char buffer[1024] = {};
	ini.ReadString("Tubes", "0", "<absent>", buffer, sizeof(buffer));
	if (expected != buffer) {
		std::printf("  [Tubes] 0 = '%s', expected '%s'\n", buffer, expected.c_str());
		return false;
	}
	return true;
}

// The tube's line: its cells and facing, its one step and 99 unused.
std::string TubeLine()
{
	std::string line = "8,8,3,9,9,5";
	for (int step = 1; step < 100; ++step) {
		line += ",-1";
	}
	return line;
}

// The file read back with the digest; false when it does not read.
bool Read_Back(char const * name, CCINIClass & ini)
{
	RawFileClass file(name);
	if (!file.Exists(false)) {
		return false;
	}
	return ini.ReadCCFile(&file, true, false) != 0;
}

void Write_Old(char const * name)
{
	CCINIClass old;
	old.WriteString("Keep", "a", "1");
	old.WriteString("Smudge", "7", "OLD,1,1,0");
	old.WriteString("TaskForces", "5", "OLDTF");
	old.WriteString("OLDTF", "Group", "3");
	RawFileClass file(name);
	old.WriteCCFile(&file, true);
}

struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

MakingDirectDraw directDraw;


// VERIFIES 0x6B4DD0
void TestSmudges(W10a::World & world)
{
	// (9, 2) and (3, 4) are first pieces (data 0); (4, 4) a later piece.
	// Row by row: (9, 2) is 0.
	CCINIClass ini;
	ini.WriteString("Smudge", "5", "stale");
	SmudgeClass::Write_INI(ini);
	Check("smudge: emptied", !ini.Exists("Smudge", "5"));
	Check("smudge: the first pieces in row order", Is(ini, "Smudge", "0", "CR1,9,2,0") && Is(ini, "Smudge", "1", "CR1,3,4,0")
		&& !ini.Exists("Smudge", "2"));
	(void)world;
}

// VERIFIES 0x687CE0
void TestWrite()
{
	// A campaign map, no Armageddon: the player and the houses, no
	// preview; the local lists; the tube.
	Unsorted::ArmageddonMode = false;
	ScenarioClass::Write_Scenario_INI("ONE.MAP", false);
	{
		CCINIClass back;
		Check("one: read back with the digest", Read_Back("ONE.MAP", back));
		Check("one: [Basic] with the player", Is(back, "Basic", "Player", "Hero") && back.Exists("Basic", "Percent"));
		Check("one: the map", back.Exists("Map", "Size") && back.Exists("Map", "Theater"));
		Check("one: no preview", !back.Exists("Preview", "Size"));
		Check("one: the smudges", Is(back, "Smudge", "0", "CR1,9,2,0") && Is(back, "Smudge", "1", "CR1,3,4,0"));
		Check("one: the local task force", Is(back, "TaskForces", "0", "TF9") && Is(back, "TF9", "Group", "-1"));
		Check("one: the tube", Is_Tube_Line(back, TubeLine()));
	}

	// A multiplayer map: the map seed's picture packed in, no player, no
	// local lists.
	PreviewClass * const seeded = new PreviewClass;
	seeded->ImageSurface = new DSurface(3, 2, true, false);
	MapSeedClass::Instance.Preview = seeded;
	ScenarioClass::Write_Scenario_INI("TWO.MAP", true);
	{
		CCINIClass back;
		Check("two: read back", Read_Back("TWO.MAP", back));
		Check("two: the seed's picture", Is(back, "Preview", "Size", "0,0,3,2") && back.Exists("PreviewPack", "1"));
		Check("two: the picture kept", MapSeedClass::Instance.Preview == seeded && seeded->ImageSurface != nullptr);
		Check("two: no player", !back.Exists("Basic", "Player") && back.Exists("Basic", "Percent"));
		Check("two: no local lists", !back.Exists("TaskForces", "0") && !back.Exists("TF9", "Group"));
		Check("two: the smudges and the tubes all the same", Is(back, "Smudge", "1", "CR1,3,4,0")
			&& Is_Tube_Line(back, TubeLine()));
	}

	// Armageddon, multiplayer, an old file: read in first. What no writer
	// empties stays; [Smudge] and [TaskForces] (with the section it
	// named) are written afresh; the local lists run again.
	Write_Old("THREE.MAP");
	Unsorted::ArmageddonMode = true;
	ScenarioClass::Write_Scenario_INI("THREE.MAP", true);
	{
		CCINIClass back;
		Check("three: read back", Read_Back("THREE.MAP", back));
		Check("three: the old section kept", Is(back, "Keep", "a", "1"));
		Check("three: the old smudge gone", !back.Exists("Smudge", "7") && Is(back, "Smudge", "0", "CR1,9,2,0"));
		Check("three: the old task forces gone, the local one written", !back.Exists("TaskForces", "5")
			&& !back.Exists("OLDTF", "Group") && Is(back, "TaskForces", "0", "TF9"));
		Check("three: the picture", Is(back, "Preview", "Size", "0,0,3,2"));
	}

	// Armageddon with no old file: written all the same.
	ScenarioClass::Write_Scenario_INI("FOUR.MAP", false);
	{
		CCINIClass back;
		Check("four: written", Read_Back("FOUR.MAP", back) && Is(back, "Basic", "Player", "Hero"));
	}

	// No Armageddon: the old file is not read, its section is gone.
	Write_Old("FIVE.MAP");
	Unsorted::ArmageddonMode = false;
	MapSeedClass::Instance.Preview = nullptr;
	ScenarioClass::Write_Scenario_INI("FIVE.MAP", false);
	{
		CCINIClass back;
		Check("five: read back", Read_Back("FIVE.MAP", back));
		Check("five: the old file not read", !back.Exists("Keep", "a") && !back.Exists("TaskForces", "5"));
	}
	delete seeded;
}

} // namespace

int main()
{
	static W10a::World world;
	mkdir("w23u_writescenario.d", 0755);
	if (chdir("w23u_writescenario.d") != 0) {
		std::printf("FAIL own directory\n");
		return 1;
	}
	Platform::DirectDraw = &directDraw;
	DSurface::WindowedMode = true;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	BSurface alternate(640, 400);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &alternate;

	HouseClass & player = *new HouseClass; // never deleted
	std::strcpy(player.PlainName, "Hero");
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	char const * movies[2] = {"A0", "B1"};
	W10a::LentArray<char const *> lentMovies(MovieInfo::Array, movies, 2);

	// One smudge type (made with the loading constructor: no array of its
	// own), lent as the types' list; never deleted.
	SmudgeTypeClass * const crater = new SmudgeTypeClass;
	std::strcpy(crater->ID, "CR1");
	SmudgeTypeClass * smudgeTypes[1] = {crater};
	W10a::LentArray<SmudgeTypeClass *> lentSmudges(SmudgeTypeClass::Array, smudgeTypes, 1);
	world.At(3, 4).SmudgeTypeIndex = 0;
	world.At(3, 4).SmudgeData = 0;
	world.At(4, 4).SmudgeTypeIndex = 0;
	world.At(4, 4).SmudgeData = 1;
	world.At(9, 2).SmudgeTypeIndex = 0;
	world.At(9, 2).SmudgeData = 0;
	MapClass::InvalidCell.SmudgeTypeIndex = -1;

	// One local task force, lent likewise; never deleted.
	TaskForceClass * const force = new TaskForceClass;
	std::strcpy(force->ID, "TF9");
	force->IsGlobal = 0;
	TaskForceClass * forces[1] = {force};
	W10a::LentArray<TaskForceClass *> lentForces(TaskForceClass::Array, forces, 1);

	// One tube at the tunnel cell (8, 8), exit (9, 9) facing 3, one step.
	world.At(8, 8).Land = LandType::Tunnel;
	CellStruct const mouth{8, 8};
	TubeClass * const tube = new TubeClass(&mouth, 3);
	tube->ExitCell = CellStruct{9, 9};
	tube->Faces[0] = 5;
	tube->FaceCount = 1;

	TestSmudges(world);
	TestWrite();
	delete tube;
	world.At(8, 8).TubeIndex = -1;
	world.At(8, 8).Land = LandType::Clear;

	for (int y = 0; y < W10a::World::Side; ++y) {
		for (int x = 0; x < W10a::World::Side; ++x) {
			world.At(x, y).SmudgeTypeIndex = -1;
			world.At(x, y).SmudgeData = 0;
		}
	}
	HouseClass::CurrentPlayer = savedPlayer;
	DSurface::Alternate = savedAlternate;
	DSurface::WindowedMode = false;
	Platform::DirectDraw = nullptr;
	Unsorted::ArmageddonMode = false;
	if (chdir("..") != 0) {
		return 1;
	}
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w23u_writescenario: all passed\n");
	return 0;
}
