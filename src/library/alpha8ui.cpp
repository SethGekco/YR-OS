#include "library/alpha8.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/beta2.h"
#include "library/beta3.h"
#include "library/library.h"
#include "ui/pcx.h"

#include <cstdio>
#include <new>

// Not game functions: library Alpha 8's fourth-side UI
// (RockPatch_Docs_Adding_a_new_Side.htm, "The UI of fourth side";
// alpha8.h).

namespace Library {
namespace Alpha8 {

namespace {

// [Maximums] _StillUseYuriUI=.
bool StillUseYuriUI = false;

// The sides with their own UI: the fourth (side 3), and with Beta 3 the
// fifth and sixth (sides 4 and 5).
constexpr int UiSides = Beta3::MaxSides - 3;

// The last side with its own UI in the series.
int Last_Ui_Side()
{
	return Beta3::In_Series() ? Beta3::MaxSides - 1 : 3;
}

// PUDLGBK04.SHP and DIALOG04.PAL, the fourth side's message dialog (and
// Beta 3's fifth and sixth sides'), as the executable keeps its own four
// (OwnerDraw::LoadDialogArt).
SHPStruct * DialogShape[UiSides] = {};
bool DialogShapeAllocated[UiSides] = {};
BytePalette * DialogPalette[UiSides] = {};
ConvertClass * DialogConvert[UiSides] = {};

// A side's file: `format` with the side's one-based number (04 for side 3),
// kept in its own place (`slot`) for each side.
char const * Side_File(char const * format, int side, int slot)
{
	static char names[6][UiSides][0x20];
	char * const name = names[slot][side - 3];
	std::snprintf(name, sizeof(names[slot][side - 3]), format, side + 1);
	return name;
}

// A side's multiplayer score bars: MP04SCRN01.PCX to MP04SCRN10.PCX for
// the fourth; with Beta 2 MP04SCRNLBAR01.PCX to MP04SCRNLBAR10.PCX (the SE
// MDK's Update 1, "Adding new side fixed file names": gamemd's own
// spelling, mpascrnlbar01.pcx and on).
void Bar_File(int side, int bar, char * name, int size)
{
	if (Beta2::In_Series()) {
		std::snprintf(name, size, "MP%02dSCRNLBAR%02d.PCX", side + 1, bar + 1);
	} else {
		std::snprintf(name, size, "MP%02dSCRN%02d.PCX", side + 1, bar + 1);
	}
}

} // namespace

bool Fourth_Ui(int side)
{
	return In_Series() && (side == 3 || Beta3::New_Side(side)) && !StillUseYuriUI;
}

void Read_Maximums(CCINIClass * ini)
{
	if (ini->GetSection("Maximums") != nullptr) {
		StillUseYuriUI = ini->ReadBool("Maximums", "_StillUseYuriUI", StillUseYuriUI);
	}
}

char const * Score_Shape_Name(int side, int piece)
{
	if (!Fourth_Ui(side)) {
		return nullptr;
	}
	switch (piece) {
	case 0:
		return Side_File("S%02dSCRBK.SHP", side, 0);
	case 1:
		return Side_File("S%02dSCRT.SHP", side, 1);
	case 2:
		return Side_File("S%02dSCRA.SHP", side, 2);
	default:
		return nullptr;
	}
}

char const * Score_Palette_Name(int side)
{
	return Fourth_Ui(side) ? Side_File("S%02dSCORE.PAL", side, 3) : nullptr;
}

char const * End_Score_Shape_Name(int side)
{
	return Fourth_Ui(side) ? Side_File("MP%02dSCRN.SHP", side, 4) : nullptr;
}

char const * End_Score_Palette_Name(int side)
{
	return Fourth_Ui(side) ? Side_File("MP%02dSCRN.PAL", side, 5) : nullptr;
}

void Load_Fourth_Bars()
{
	if (!In_Series()) {
		return;
	}
	char name[32];
	for (int side = 3; side <= Last_Ui_Side(); ++side) {
		for (int bar = 0; bar < 10; ++bar) {
			Bar_File(side, bar, name, sizeof(name));
			PCX::Instance.ForceLoadFile(name, 2, 0);
		}
	}
}

BSurface * Fourth_Bar(int side, int bar)
{
	if (!Fourth_Ui(side) || bar < 0 || bar > 9) {
		return nullptr;
	}
	char name[32];
	Bar_File(side, bar, name, sizeof(name));
	return PCX::Instance.GetSurface(name, nullptr);
}

void Load_Dialog_Art()
{
	Release_Dialog_Art();
	if (!In_Series()) {
		return;
	}
	// With Beta 2 PUDLGBG04.SHP (Update 1's fixed name; gamemd's own are
	// PUDLGBGN, PUDLGBGA, PUDLGBGS and PUDLGBGY.SHP).
	for (int side = 3; side <= Last_Ui_Side(); ++side) {
		char dialog[0x20];
		std::snprintf(dialog, sizeof(dialog), Beta2::In_Series() ? "PUDLGBG%02d.SHP" : "PUDLGBK%02d.SHP", side + 1);
		char palette[0x20];
		std::snprintf(palette, sizeof(palette), "DIALOG%02d.PAL", side + 1);
		int const at = side - 3;
		DialogShape[at] = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(dialog, DialogShapeAllocated[at]));
		ConvertClass::CreateFromFile(palette, DialogPalette[at], DialogConvert[at]);
	}
}

void Release_Dialog_Art()
{
	for (int at = 0; at < UiSides; ++at) {
		if (DialogShapeAllocated[at]) {
			if (DialogShape[at] != nullptr) {
				DialogShape[at]->~SHPStruct();
				::operator delete(DialogShape[at]);
			}
			DialogShapeAllocated[at] = false;
		}
		DialogShape[at] = nullptr;
		if (DialogPalette[at] != nullptr) {
			::operator delete(DialogPalette[at]);
			DialogPalette[at] = nullptr;
		}
		if (DialogConvert[at] != nullptr) {
			delete DialogConvert[at];
			DialogConvert[at] = nullptr;
		}
	}
}

bool Fourth_Dialog(int side, SHPStruct *& shape, ConvertClass *& convert)
{
	if (!Fourth_Ui(side)) {
		return false;
	}
	shape = DialogShape[side - 3];
	convert = DialogConvert[side - 3];
	return true;
}

void Reset_UI()
{
	StillUseYuriUI = false;
}

} // namespace Alpha8
} // namespace Library
