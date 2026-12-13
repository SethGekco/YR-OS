#include "library/alpha8.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/beta2.h"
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

// PUDLGBK04.SHP and DIALOG04.PAL, the fourth side's message dialog, as the
// executable keeps its own four (OwnerDraw::LoadDialogArt).
SHPStruct * DialogShape = nullptr;
bool DialogShapeAllocated = false;
BytePalette * DialogPalette = nullptr;
ConvertClass * DialogConvert = nullptr;

// The fourth side's multiplayer score bars: MP04SCRN01.PCX to
// MP04SCRN10.PCX; with Beta 2 MP04SCRNLBAR01.PCX to MP04SCRNLBAR10.PCX
// (the SE MDK's Update 1, "Adding new side fixed file names": gamemd's
// own spelling, mpascrnlbar01.pcx and on).
void Bar_File(int bar, char * name, int size)
{
	if (Beta2::In_Series()) {
		std::snprintf(name, size, "MP04SCRNLBAR%02d.PCX", bar + 1);
	} else {
		std::snprintf(name, size, "MP04SCRN%02d.PCX", bar + 1);
	}
}

} // namespace

bool Fourth_Ui(int side)
{
	return In_Series() && side == 3 && !StillUseYuriUI;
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
		return "S04SCRBK.SHP";
	case 1:
		return "S04SCRT.SHP";
	case 2:
		return "S04SCRA.SHP";
	default:
		return nullptr;
	}
}

char const * Score_Palette_Name(int side)
{
	return Fourth_Ui(side) ? "S04SCORE.PAL" : nullptr;
}

char const * End_Score_Shape_Name(int side)
{
	return Fourth_Ui(side) ? "MP04SCRN.SHP" : nullptr;
}

char const * End_Score_Palette_Name(int side)
{
	return Fourth_Ui(side) ? "MP04SCRN.PAL" : nullptr;
}

void Load_Fourth_Bars()
{
	if (!In_Series()) {
		return;
	}
	char name[32];
	for (int bar = 0; bar < 10; ++bar) {
		Bar_File(bar, name, sizeof(name));
		PCX::Instance.ForceLoadFile(name, 2, 0);
	}
}

BSurface * Fourth_Bar(int side, int bar)
{
	if (!Fourth_Ui(side) || bar < 0 || bar > 9) {
		return nullptr;
	}
	char name[32];
	Bar_File(bar, name, sizeof(name));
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
	char const * const dialog = Beta2::In_Series() ? "PUDLGBG04.SHP" : "PUDLGBK04.SHP";
	DialogShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(dialog, DialogShapeAllocated));
	ConvertClass::CreateFromFile("DIALOG04.PAL", DialogPalette, DialogConvert);
}

void Release_Dialog_Art()
{
	if (DialogShapeAllocated) {
		if (DialogShape != nullptr) {
			DialogShape->~SHPStruct();
			::operator delete(DialogShape);
		}
		DialogShapeAllocated = false;
	}
	DialogShape = nullptr;
	if (DialogPalette != nullptr) {
		::operator delete(DialogPalette);
		DialogPalette = nullptr;
	}
	if (DialogConvert != nullptr) {
		delete DialogConvert;
		DialogConvert = nullptr;
	}
}

bool Fourth_Dialog(int side, SHPStruct *& shape, ConvertClass *& convert)
{
	if (!Fourth_Ui(side)) {
		return false;
	}
	shape = DialogShape;
	convert = DialogConvert;
	return true;
}

void Reset_UI()
{
	StillUseYuriUI = false;
}

} // namespace Alpha8
} // namespace Library
