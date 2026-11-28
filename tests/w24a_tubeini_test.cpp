// VERIFIES 0x728280
//
// Wave 24a: TubeClass::Write_INI (0x728280) on the W10a world (cells 0 ..
// 15 square). [Tubes] is emptied; a tube whose entrance cell fails
// CellClass::Tile_Is_Tunnel (0x484AB0: a TubeIndex in 0 .. ArrayCount - 1
// and tunnel land) is deleted and its cell's TubeIndex set to -1, the
// others' cells numbered from 0; then each tube is written with all 100
// steps. Quirk pinned: a deletion leaves the later tubes' cells with
// their old, now too large TubeIndex, so the tube after a deleted one
// fails the test too and goes (the last tube always does once one went). Expected values by hand from the
// disassembly.
#include "w10a_world.h"

#include "ini/cciniclass.h"
#include "tube/tubeclass.h"

#include <cstdio>
#include <string>

namespace {

using W10a::Check;

std::string Get(CCINIClass & ini, char const * key)
{
	char buffer[2048] = {};
	ini.ReadString("Tubes", key, "<absent>", buffer, sizeof(buffer));
	return buffer;
}

// ",<face>" for each of the 100 steps: `faces` first, -1 for the rest.
std::string Steps(std::initializer_list<int> faces)
{
	std::string text;
	int count = 0;
	for (int face : faces) {
		text += "," + std::to_string(face);
		++count;
	}
	for (; count < 100; ++count) {
		text += ",-1";
	}
	return text;
}

void TestRenumbered(W10a::World & world)
{
	// A at (2, 2) on clear land, B (3, 4), C (4, 4) and D (5, 4) on
	// tunnels. A goes (Array holds 3); B (its cell 1) and C (2) pass and
	// are numbered 0 and 1; D's cell still says 3, not below 3: D goes
	// too, its cell -1.
	world.At(2, 2).Land = LandType::Clear;
	world.At(3, 4).Land = LandType::Tunnel;
	world.At(4, 4).Land = LandType::Tunnel;
	world.At(5, 4).Land = LandType::Tunnel;
	CellStruct const a{2, 2};
	CellStruct const b{3, 4};
	CellStruct const c{4, 4};
	CellStruct const d{5, 4};
	new TubeClass(&a, 1);
	TubeClass * const kept = new TubeClass(&b, 2);
	kept->ExitCell = CellStruct{7, 8};
	kept->Faces[0] = 2;
	kept->Faces[1] = 3;
	kept->FaceCount = 2;
	TubeClass * const second = new TubeClass(&c, 0);
	new TubeClass(&d, 5);
	Check("renumbered: the cells 0 .. 3", world.At(2, 2).TubeIndex == 0 && world.At(3, 4).TubeIndex == 1
		&& world.At(4, 4).TubeIndex == 2 && world.At(5, 4).TubeIndex == 3);

	CCINIClass ini;
	ini.WriteString("Tubes", "5", "stale");
	TubeClass::Write_INI(ini);
	Check("renumbered: B and C left", TubeClass::Array.Count == 2 && TubeClass::Array.Items[0] == kept
		&& TubeClass::Array.Items[1] == second);
	Check("renumbered: A -1, B 0, C 1, D -1", world.At(2, 2).TubeIndex == -1 && world.At(3, 4).TubeIndex == 0
		&& world.At(4, 4).TubeIndex == 1 && world.At(5, 4).TubeIndex == -1);
	Check("renumbered: the stale key gone", !ini.Exists("Tubes", "5"));
	Check("renumbered: B written as 0", Get(ini, "0") == "3,4,2,7,8" + Steps({2, 3}));
	Check("renumbered: C written as 1", Get(ini, "1") == "4,4,0,4,4" + Steps({}));
	Check("renumbered: nothing else", ini.GetKeyCount("Tubes") == 2);

	delete second;
	delete kept;
	for (CellStruct const & at : {a, b, c, d}) {
		world.At(at.X, at.Y).TubeIndex = -1;
		world.At(at.X, at.Y).Land = LandType::Clear;
	}
}

void TestCascade(W10a::World & world)
{
	// A at (5, 5) and C at (6, 6) on tunnels, B at (7, 7) on clear land
	// between them: A kept (0); B goes, so Array holds 2 and C's cell
	// still says 2: C fails and goes as well; its cell is set to -1.
	world.At(5, 5).Land = LandType::Tunnel;
	world.At(6, 6).Land = LandType::Tunnel;
	world.At(7, 7).Land = LandType::Clear;
	CellStruct const a{5, 5};
	CellStruct const b{7, 7};
	CellStruct const c{6, 6};
	TubeClass * const first = new TubeClass(&a, 4);
	first->ExitCell = CellStruct{1, 9};
	new TubeClass(&b, 0);
	new TubeClass(&c, 6);
	Check("cascade: the cells 0, 1, 2", world.At(5, 5).TubeIndex == 0 && world.At(7, 7).TubeIndex == 1
		&& world.At(6, 6).TubeIndex == 2);

	CCINIClass ini;
	TubeClass::Write_INI(ini);
	Check("cascade: only A left", TubeClass::Array.Count == 1 && TubeClass::Array.Items[0] == first);
	Check("cascade: A 0, B and C -1", world.At(5, 5).TubeIndex == 0 && world.At(7, 7).TubeIndex == -1
		&& world.At(6, 6).TubeIndex == -1);
	Check("cascade: A written with no steps", Get(ini, "0") == "5,5,4,1,9" + Steps({}));
	Check("cascade: one key", ini.GetKeyCount("Tubes") == 1);

	delete first;
	for (CellStruct const & at : {a, b, c}) {
		world.At(at.X, at.Y).TubeIndex = -1;
		world.At(at.X, at.Y).Land = LandType::Clear;
	}
}

void TestNone()
{
	// No tubes: the section emptied, nothing written.
	CCINIClass ini;
	ini.WriteString("Tubes", "0", "stale");
	TubeClass::Write_INI(ini);
	Check("none: emptied", ini.GetKeyCount("Tubes") == 0 && !ini.Exists("Tubes", "0"));
}

} // namespace

int main()
{
	W10a::World world;
	TestRenumbered(world);
	TestCascade(world);
	TestNone();
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w24a_tubeini: all passed\n");
	return 0;
}
