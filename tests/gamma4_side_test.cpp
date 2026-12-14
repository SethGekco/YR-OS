// Library Gamma 4 (Ares 0.4), part C (gamma4side.cpp): EVA types and the
// sides' EVA.Tag=, ToolTipColor= and MessageTextColor=. VoxClass's
// LoadFromINI and GetFilename are run through their hooks here; the other
// hooks (OwnerDraw::Set_Side_Color, TActionClass::PrintMessage) are
// checked by the code review.
#include "w10a_world.h"

#include "audio/voxclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "runtime/structures.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

char const * const Names[4] = {"GDI", "Nod", "ThirdSide", "G4Fourth"};

bool Same(ColorStruct const & a, int r, int g, int b)
{
	return a.R == r && a.G == g && a.B == b;
}

void TestEva()
{
	SideClass sides[4];
	SideClass * items[4];
	for (int index = 0; index < 4; ++index) {
		std::strcpy(sides[index].ID, Names[index]);
		items[index] = &sides[index];
	}
	LentArray<SideClass *> lent(SideClass::Array, items, 4);
	VoxClass * const line = new VoxClass("G4EVA_LINE");
	VoxClass * const bare = new VoxClass("G4EVA_BARE");
	CCINIClass eva;
	eva.WriteString("EVATypes", "0", "GDI");
	eva.WriteString("EVATypes", "1", "Cabal");
	eva.WriteString("EVATypes", "2", "allied");
	eva.WriteString("G4EVA_LINE", "Allied", "ceva001");
	eva.WriteString("G4EVA_LINE", "Russian", "csof001");
	eva.WriteString("G4EVA_LINE", "Yuri", "cyur001");
	eva.WriteString("G4EVA_LINE", "GDI", "cgdi0530x");
	eva.WriteString("G4EVA_LINE", "Cabal", "ccab053");
	eva.WriteString("G4EVA_BARE", "Allied", "ceva002");
	CCINIClass rules;
	rules.WriteString("G4Fourth", "EVA.Tag", "Cabal");
	rules.WriteString("ThirdSide", "EVA.Tag", "gdi");
	rules.WriteString("Nod", "EVA.Tag", "none");
	int const saved = VoxClass::EVAIndex;

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	line->LoadFromINI(&eva);
	bare->LoadFromINI(&eva);
	Library::Gamma4::Read_Side_Keys(&rules);
	VoxClass::EVAIndex = 3;
	Check("gamma3: a fourth side hears Yuri's", std::strcmp(line->GetFilename(), "cyur001") == 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	line->LoadFromINI(&eva);
	bare->LoadFromINI(&eva);
	Check("gamma4: no tag, by the name (Allied)", std::strcmp(line->GetFilename(), "ceva001") == 0);
	VoxClass::EVAIndex = 1;
	Check("gamma4: no tag, Nod Russian", std::strcmp(line->GetFilename(), "csof001") == 0);
	Library::Gamma4::Read_Side_Keys(&rules);
	VoxClass::EVAIndex = 3;
	Check("gamma4: the side's Cabal", std::strcmp(line->GetFilename(), "ccab053") == 0);
	Check("gamma4: a line without it, none", bare->GetFilename()[0] == '\0');
	VoxClass::EVAIndex = 2;
	Check("gamma4: GDI's, eight characters", std::strcmp(line->GetFilename(), "cgdi0530") == 0);
	VoxClass::EVAIndex = 1;
	Check("gamma4: none", line->GetFilename()[0] == '\0' && Library::Gamma4::Eva_Type(1) == -2);
	VoxClass::EVAIndex = 0;
	Check("gamma4: GDI's side, Allied", std::strcmp(line->GetFilename(), "ceva001") == 0);
	Check("gamma4: each type once, in order", Library::Gamma4::Eva_Type(3) == 4 && Library::Gamma4::Eva_Type(2) == 3);
	VoxClass::EVAIndex = saved;
	Library::Clear();
	delete line;
	delete bare;
}

void TestColors()
{
	SideClass sides[4];
	SideClass * items[4];
	for (int index = 0; index < 4; ++index) {
		std::strcpy(sides[index].ID, Names[index]);
		items[index] = &sides[index];
	}
	LentArray<SideClass *> lent(SideClass::Array, items, 4);
	BSurface screen(1, 1, 2, nullptr);
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &screen;
	int const before = ColorScheme::Array.Count;
	char name[16];
	for (int index = 0; index < 13; ++index) {
		std::snprintf(name, sizeof(name), "G4S%d", index);
		ColorStruct const base{100, 200, 200};
		ColorScheme::FindByName(name, base, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 53);
	}
	CCINIClass rules;
	rules.WriteString("GDI", "ToolTipColor", "10,20,30");
	rules.WriteString("GDI", "MessageTextColor", "G4S7");
	rules.WriteString("Nod", "MessageTextColor", "G4NOSUCH");
	ColorStruct const stock{1, 2, 3};

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Gamma4::Read_Side_Keys(&rules);
	Check("gamma3: gamemd's colour", Same(Library::Gamma4::Side_Text_Color(0, stock), 1, 2, 3));
	Check("gamma3: gamemd's scheme", Library::Gamma4::Message_Scheme(0, 77) == 77);

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Check("gamma4: Nod's default", Same(Library::Gamma4::Side_Text_Color(1, stock), 255, 255, 0));
	Check("gamma4: ThirdSide's default", Same(Library::Gamma4::Side_Text_Color(2, stock), 255, 255, 0));
	Check("gamma4: any other side's", Same(Library::Gamma4::Side_Text_Color(3, stock), 164, 210, 255)
		&& Same(Library::Gamma4::Side_Text_Color(0, stock), 164, 210, 255));
	Library::Gamma4::Read_Side_Keys(&rules);
	Check("gamma4: ToolTipColor=", Same(Library::Gamma4::Side_Text_Color(0, stock), 10, 20, 30));
	bool const listed = ColorScheme::Array.Count - before == 13 && before == 0;
	Check("gamma4: MessageTextColor= by name", Library::Gamma4::Message_Scheme(0, 77) == ColorScheme::FindIndex("G4S7", 53));
	Check("gamma4: defaults, the 6th, 13th and 11th", !listed || (Library::Gamma4::Message_Scheme(1, 77) == 5
		&& Library::Gamma4::Message_Scheme(2, 77) == 12 && Library::Gamma4::Message_Scheme(3, 77) == 10));
	Library::Clear();
	ScreenSurface::Primary = savedPrimary;
}

} // namespace

int main()
{
	static World world;
	TestEva();
	TestColors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
