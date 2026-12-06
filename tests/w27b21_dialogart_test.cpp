// Wave 27, batch 21: the dialogs' art loaded and released together
// (OwnerDraw::LoadDialogArt 0x72AF10, ReleaseDialogArt 0x72AFD0). Expected
// values by hand from the disassembly: LoadDialogArt is 0x72B060's five
// loads (0x4A38D0 with the names at 0x844C44..0x844C54 and the flags
// 0xB0FC90..0xB0FC94; the answers into 0xB0FC80..0xB0FC8C and 0xB0FACC)
// then 0x72B0D0's four palettes (0x72ADE0 with the names at 0x844BA4,
// 0x844BA0, 0x844B9C, 0x844BA8 into DialogPalette / DialogConvert,
// DialogYPalette / DialogYConvert, DialogNPalette / DialogNConvert and
// MainButtonPalette / CloseButtonConvert), the same instructions in line;
// ReleaseDialogArt calls 0x72B130 (the shapes) and jumps to 0x72B230 (the
// palettes). The files are written here: each shape a 16-byte header of
// its own width (PUDLGBGN 7, PUDLGBGS 9, PUDLGBGY 10, MNBTTN 11;
// PUDLGBGA left out, so its pointer stays clear), each palette 768 bytes
// whose byte 0 is a tag (entry 0's red is the tag times 4). Loose files
// come through the mix cache: not the loader's own blocks (flags clear).
// VERIFIES 0x72AF10
// VERIFIES 0x72AFD0
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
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
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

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

char const * const ShapeFiles[5] = {"PUDLGBGN.SHP", "PUDLGBGA.SHP", "PUDLGBGS.SHP", "PUDLGBGY.SHP", "MNBTTN.SHP"};
char const * const PaletteFiles[4] = {"DIALOG.PAL", "DIALOGY.PAL", "DIALOGN.PAL", "MAINBTTN.PAL"};

void TestDialogArt()
{
	using namespace OwnerDraw;
	unsigned char const widths[5] = {7, 0, 9, 10, 11};
	for (int i = 0; i < 5; ++i) {
		if (widths[i] != 0) {
			WriteShape(ShapeFiles[i], widths[i]);
		}
	}
	for (int i = 0; i < 4; ++i) {
		WritePalette(PaletteFiles[i], static_cast<unsigned char>(i + 1));
	}
	// Stale flags: the loader writes each.
	for (bool & flag : DialogShapeAllocated) {
		flag = true;
	}
	int const converts = ConvertClass::Array.Count;
	LoadDialogArt();
	Check("load: N, S, Y backgrounds", Width(DialogBackgroundShapes[0]) == 7 && Width(DialogBackgroundShapes[2]) == 9
		&& Width(DialogBackgroundShapes[3]) == 10);
	Check("load: A missing, clear", DialogBackgroundShapes[1] == nullptr);
	Check("load: the main button", Width(MainButtonShape) == 11);
	bool flagsClear = true;
	for (bool const flag : DialogShapeAllocated) {
		flagsClear = flagsClear && !flag;
	}
	Check("load: no block the loader's own", flagsClear);
	Check("load: dialog palette", Tag(DialogPalette) == 1 && DialogConvert != nullptr);
	Check("load: dialog Y palette", Tag(DialogYPalette) == 2 && DialogYConvert != nullptr);
	Check("load: dialog N palette", Tag(DialogNPalette) == 3 && DialogNConvert != nullptr);
	Check("load: main button palette", Tag(MainButtonPalette) == 4 && CloseButtonConvert != nullptr);
	Check("load: four drawers made", ConvertClass::Array.Count == converts + 4);

	// A block of the loader's own is freed on release.
	DialogBackgroundShapes[1] = static_cast<SHPStruct *>(::operator new(16));
	std::memset(static_cast<void *>(DialogBackgroundShapes[1]), 0, 16);
	DialogShapeAllocated[1] = true;
	ReleaseDialogArt();
	bool shapesClear = MainButtonShape == nullptr && !DialogShapeAllocated[4];
	for (int i = 0; i < 4; ++i) {
		shapesClear = shapesClear && DialogBackgroundShapes[i] == nullptr && !DialogShapeAllocated[i];
	}
	Check("release: the shapes cleared", shapesClear);
	Check("release: the palettes cleared", DialogPalette == nullptr && DialogConvert == nullptr && DialogYPalette == nullptr
		&& DialogYConvert == nullptr && DialogNPalette == nullptr && DialogNConvert == nullptr
		&& MainButtonPalette == nullptr && CloseButtonConvert == nullptr);
	Check("release: the drawers deleted", ConvertClass::Array.Count == converts);
	// Released again: nothing left to free.
	ReleaseDialogArt();
	Check("release again: still clear", DialogPalette == nullptr && MainButtonShape == nullptr
		&& ConvertClass::Array.Count == converts);
	for (char const * name : ShapeFiles) {
		std::remove(name);
	}
	for (char const * name : PaletteFiles) {
		std::remove(name);
	}
}

} // namespace

int main()
{
	mkdir("w27b21_dialogart.d", 0755);
	if (chdir("w27b21_dialogart.d") != 0) {
		std::printf("FAIL cannot enter w27b21_dialogart.d\n");
		return 1;
	}
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;
	Set565();
	TestDialogArt();
	ScreenSurface::Alternate = savedAlternate;
	if (chdir("..") == 0) {
		rmdir("w27b21_dialogart.d");
	}
	if (failures == 0) {
		std::printf("w27b21 dialog art: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
