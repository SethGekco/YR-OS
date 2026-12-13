// Library Alpha 8's fourth-side UI (RockPatch 1.10,
// RockPatch_Docs_Adding_a_new_Side.htm, "The UI of fourth side"): side 3's
// own score screens and message dialog unless [Maximums]
// _StillUseYuriUI=true, through the executable's loaders
// (OwnerDraw::LoadScoreShapes, LoadScorePalette, LoadEndScoreShape,
// LoadEndScorePalette, LoadDialogArt and the dialog's painter's pick).

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <cstring>
#include <string>

#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

void WritePalette(char const * name, unsigned char tag)
{
	unsigned char data[768] = {};
	data[0] = tag;
	std::FILE * const out = std::fopen(name, "wb");
	Check(std::string("written ") + name, out != nullptr && std::fwrite(data, 1, sizeof(data), out) == sizeof(data));
	if (out != nullptr) {
		std::fclose(out);
	}
}

void WriteShape(char const * name, unsigned char width)
{
	unsigned char data[16] = {0, 0, width, 0, 5, 0, 1, 0};
	std::FILE * const out = std::fopen(name, "wb");
	Check(std::string("written ") + name, out != nullptr && std::fwrite(data, 1, sizeof(data), out) == sizeof(data));
	if (out != nullptr) {
		std::fclose(out);
	}
}

int Tag(BytePalette const * palette)
{
	return palette == nullptr ? -1 : palette->Entries[0].R / 4;
}

int Width(SHPStruct const * shape)
{
	return shape == nullptr ? -1 : shape->Width;
}

void Choose(Library::Id id, char const * rules)
{
	Library::Clear();
	Library::Select(id);
	CCINIClass ini;
	if (rules != nullptr) {
		ini.WriteString("Maximums", "_StillUseYuriUI", rules);
	}
	Library::Read_General(&ini);
}

void TestChoice()
{
	Library::Clear();
	Check("no library: gamemd's", !Library::Alpha8::Fourth_Ui(3) && Library::Alpha8::Score_Palette_Name(3) == nullptr);
	Choose(Library::Id::Alpha7, nullptr);
	Check("alpha7: gamemd's (Yuri's) for side 3", !Library::Alpha8::Fourth_Ui(3)
		&& Library::Alpha8::End_Score_Shape_Name(3) == nullptr);
	Choose(Library::Id::Alpha8, nullptr);
	Check("alpha8: side 3's own", Library::Alpha8::Fourth_Ui(3)
		&& std::strcmp(Library::Alpha8::Score_Shape_Name(3, 0), "S04SCRBK.SHP") == 0
		&& std::strcmp(Library::Alpha8::Score_Shape_Name(3, 1), "S04SCRT.SHP") == 0
		&& std::strcmp(Library::Alpha8::Score_Shape_Name(3, 2), "S04SCRA.SHP") == 0
		&& Library::Alpha8::Score_Shape_Name(3, 3) == nullptr
		&& std::strcmp(Library::Alpha8::Score_Palette_Name(3), "S04SCORE.PAL") == 0
		&& std::strcmp(Library::Alpha8::End_Score_Shape_Name(3), "MP04SCRN.SHP") == 0
		&& std::strcmp(Library::Alpha8::End_Score_Palette_Name(3), "MP04SCRN.PAL") == 0);
	Check("alpha8: the other sides keep gamemd's", !Library::Alpha8::Fourth_Ui(0) && !Library::Alpha8::Fourth_Ui(1)
		&& !Library::Alpha8::Fourth_Ui(2) && !Library::Alpha8::Fourth_Ui(4)
		&& Library::Alpha8::Score_Shape_Name(2, 0) == nullptr);
	Choose(Library::Id::Alpha8, "yes");
	Check("alpha8 _StillUseYuriUI=yes: Yuri's", !Library::Alpha8::Fourth_Ui(3));
	CCINIClass none;
	Library::Read_General(&none);
	Check("a later read without the key keeps it", !Library::Alpha8::Fourth_Ui(3));
	Choose(Library::Id::Alpha8, "no");
	Check("alpha8 _StillUseYuriUI=no: its own", Library::Alpha8::Fourth_Ui(3));
	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Check("cleared: its own again", Library::Alpha8::Fourth_Ui(3));
	Check("no bars read: none", Library::Alpha8::Fourth_Bar(3, 0) == nullptr && Library::Alpha8::Fourth_Bar(2, 0) == nullptr
		&& Library::Alpha8::Fourth_Bar(3, 10) == nullptr);
	Library::Clear();
}

void TestScoreArt()
{
	WritePalette("S04SCORE.PAL", 5);
	WritePalette("YSCORE.PAL", 6);
	WritePalette("MP04SCRN.PAL", 7);
	WritePalette("MPYSCRN.PAL", 8);
	WriteShape("S04SCRBK.SHP", 11);
	WriteShape("S04SCRT.SHP", 12);
	WriteShape("S04SCRA.SHP", 13);
	WriteShape("MP04SCRN.SHP", 14);

	Choose(Library::Id::Alpha8, nullptr);
	OwnerDraw::LoadScorePalette(3);
	Check("alpha8 side 3: S04SCORE.PAL", Tag(OwnerDraw::GetScorePalette()) == 5);
	OwnerDraw::FreeScorePalette();
	OwnerDraw::LoadEndScorePalette(3);
	Check("alpha8 side 3: MP04SCRN.PAL", Tag(OwnerDraw::GetEndScorePalette()) == 7);
	OwnerDraw::FreeEndScorePalette();
	OwnerDraw::LoadScoreShapes(3);
	Check("alpha8 side 3: S04SCRBK, S04SCRT, S04SCRA", Width(OwnerDraw::ScreenBackgroundShape) == 11
		&& Width(OwnerDraw::ScreenTopShape) == 12 && Width(OwnerDraw::ScreenAnimShape) == 13);
	OwnerDraw::FreeScoreShapes();
	OwnerDraw::LoadEndScoreShape(3);
	Check("alpha8 side 3: MP04SCRN.SHP", Width(OwnerDraw::MPScreenShape) == 14);
	OwnerDraw::FreeEndScoreShape();
	OwnerDraw::LoadScorePalette(2);
	Check("alpha8 side 2: YSCORE.PAL", Tag(OwnerDraw::GetScorePalette()) == 6);
	OwnerDraw::FreeScorePalette();

	Choose(Library::Id::Alpha8, "true");
	OwnerDraw::LoadScorePalette(3);
	Check("alpha8 _StillUseYuriUI: YSCORE.PAL", Tag(OwnerDraw::GetScorePalette()) == 6);
	OwnerDraw::FreeScorePalette();
	OwnerDraw::LoadEndScorePalette(3);
	Check("alpha8 _StillUseYuriUI: MPYSCRN.PAL", Tag(OwnerDraw::GetEndScorePalette()) == 8);
	OwnerDraw::FreeEndScorePalette();
	OwnerDraw::LoadScoreShapes(3);
	Check("alpha8 _StillUseYuriUI: Yuri's shapes (none here)", OwnerDraw::ScreenBackgroundShape == nullptr
		&& OwnerDraw::ScreenTopShape == nullptr && OwnerDraw::ScreenAnimShape == nullptr);
	OwnerDraw::FreeScoreShapes();

	Choose(Library::Id::Alpha7, nullptr);
	OwnerDraw::LoadScorePalette(3);
	Check("alpha7 side 3: YSCORE.PAL", Tag(OwnerDraw::GetScorePalette()) == 6);
	OwnerDraw::FreeScorePalette();
	OwnerDraw::LoadEndScoreShape(3);
	Check("alpha7 side 3: Yuri's end shape (none here)", OwnerDraw::MPScreenShape == nullptr);
	OwnerDraw::FreeEndScoreShape();
	Library::Clear();
	char const * const files[8] = {"S04SCORE.PAL", "YSCORE.PAL", "MP04SCRN.PAL", "MPYSCRN.PAL", "S04SCRBK.SHP",
		"S04SCRT.SHP", "S04SCRA.SHP", "MP04SCRN.SHP"};
	for (char const * file : files) {
		std::remove(file);
	}
}

void TestDialog()
{
	// Only the fourth side's files: the executable's own four are not
	// read here (nothing stored for them).
	WriteShape("PUDLGBK04.SHP", 21);
	WritePalette("DIALOG04.PAL", 9);
	SHPStruct marker{};
	SHPStruct * shape = &marker;
	ConvertClass * convert = nullptr;

	Choose(Library::Id::Alpha7, nullptr);
	int const converts = ConvertClass::Array.Count;
	OwnerDraw::LoadDialogArt();
	Check("alpha7: no fourth dialog read", ConvertClass::Array.Count == converts
		&& !Library::Alpha8::Fourth_Dialog(3, shape, convert) && shape == &marker && convert == nullptr);
	OwnerDraw::ReleaseDialogArt();

	Choose(Library::Id::Alpha8, nullptr);
	OwnerDraw::LoadDialogArt();
	Check("alpha8: PUDLGBK04.SHP and DIALOG04.PAL read", ConvertClass::Array.Count == converts + 1
		&& Library::Alpha8::Fourth_Dialog(3, shape, convert) && Width(shape) == 21 && convert != nullptr);
	shape = &marker;
	convert = nullptr;
	Check("alpha8 side 2: Yuri's", !Library::Alpha8::Fourth_Dialog(2, shape, convert) && shape == &marker);
	Choose(Library::Id::Alpha8, "yes");
	Check("alpha8 _StillUseYuriUI: Yuri's", !Library::Alpha8::Fourth_Dialog(3, shape, convert) && shape == &marker);
	Choose(Library::Id::Alpha8, nullptr);
	OwnerDraw::ReleaseDialogArt();
	Check("released with the executable's", ConvertClass::Array.Count == converts
		&& Library::Alpha8::Fourth_Dialog(3, shape, convert) && shape == nullptr && convert == nullptr);
	Library::Alpha8::Load_Dialog_Art();
	Library::Alpha8::Load_Dialog_Art();
	Check("read again: the first released", ConvertClass::Array.Count == converts + 1);
	Library::Alpha8::Release_Dialog_Art();
	Check("released", ConvertClass::Array.Count == converts);
	Library::Clear();
	std::remove("PUDLGBK04.SHP");
	std::remove("DIALOG04.PAL");
}

} // namespace

int main()
{
	// Files of fixed names that other tests write too: a directory of its own.
	mkdir("alpha8_ui.d", 0755);
	if (chdir("alpha8_ui.d") != 0) {
		std::printf("FAIL cannot enter alpha8_ui.d\n");
		return 1;
	}
	static FakeSurface alternate;
	ScreenSurface::Alternate = &alternate;
	TestChoice();
	TestScoreArt();
	TestDialog();
	ScreenSurface::Alternate = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave alpha8_ui.d\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
