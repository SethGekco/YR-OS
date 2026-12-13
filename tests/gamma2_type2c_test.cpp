// Library Gamma 2 (Ares 0.2), part c: Type 2 fixes. Theater art for any
// first letter, cloakable aircraft and buildings, the Mirage's turret
// under its disguise, and destroyable cliffs under any weapon.

#include "w10a_world.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "object/imagename.h"
#include "theater/theater.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestTheaterLetter()
{
	char const letter = Theater::Array[0].Letter[0];
	char name[16];
	Library::Clear();
	Check("gamemd: g, n, c, y only", Library::Gamma2::Theater_First_Letter('x') == 'x');
	std::strcpy(name, "XAWEAP");
	ImageName_SetTheaterLetter(name, 0);
	Check("gamemd: XAWEAP as it is", std::strcmp(name, "XAWEAP") == 0);
	Library::Select(Library::Id::Gamma2);
	Check("any letter counts as g", Library::Gamma2::Theater_First_Letter('x') == 'g'
		&& Library::Gamma2::Theater_First_Letter('a') == 'g' && Library::Gamma2::Theater_First_Letter('g') == 'g');
	Check("not a letter: as it is", Library::Gamma2::Theater_First_Letter('1') == '1'
		&& Library::Gamma2::Theater_First_Letter('_') == '_');
	std::strcpy(name, "XAWEAP");
	ImageName_SetTheaterLetter(name, 0);
	Check("XAWEAP takes the theater's letter", name[1] == letter && std::strcmp(name + 2, "WEAP") == 0);
	std::strcpy(name, "XBWEAP");
	ImageName_SetTheaterLetter(name, 0);
	Check("a second letter other than a or t: as it is", std::strcmp(name, "XBWEAP") == 0);
	std::strcpy(name, "1AWEAP");
	ImageName_SetTheaterLetter(name, 0);
	Check("a digit first: as it is", std::strcmp(name, "1AWEAP") == 0);
	Library::Clear();
}

void TestCloakable()
{
	Library::Clear();
	Check("gamemd: vehicles and soldiers only", !Library::Gamma2::Cloakable_Any());
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: as gamemd", !Library::Gamma2::Cloakable_Any());
	Library::Select(Library::Id::Gamma2);
	Check("aircraft and buildings too", Library::Gamma2::Cloakable_Any());
	Library::Clear();
}

void TestMirage()
{
	Library::Clear();
	Check("gamemd: no unit", !Library::Gamma2::Turret_Disguised(nullptr));
	Library::Select(Library::Id::Gamma2);
	Check("no unit", !Library::Gamma2::Turret_Disguised(nullptr));
	Library::Clear();
}

void TestCliffs()
{
	CellClass cell;
	Library::Select(Library::Id::Gamma2);
	Library::Gamma2::Collapse_Cliff(nullptr, 100);
	Library::Gamma2::Collapse_Cliff(&cell, 100);
	Check("not a cliff: as it was", !cell.Tile_Is_DestroyableCliff());
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestTheaterLetter();
	TestCloakable();
	TestMirage();
	TestCliffs();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
