// Library Delta 1's media (Phobos 0.1 and 0.1.1): -icon (the file's icon
// for the window, gamemd's when there is none or it cannot be loaded), a
// four-plane PCX read as 16-bit pixels and kept so by the PCX cache's
// mode 2, and a PCX loading screen drawn centred on its area, cropped to
// it, the picture let go afterwards. MainWindow::Create's and the loading
// screen's hooks are checked by the code review.

#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "library/delta1.h"
#include "library/library.h"
#include "platform/mainwindowshims.h"
#include "ui/pcx.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string iconFile;
int iconId = 0;
int fileIcon = 0;
int resourceIcon = 0;
bool fileLoads = true;

void * Icon_From_File(char const * path)
{
	iconFile = path;
	return fileLoads ? &fileIcon : nullptr;
}

void * Icon_From_Resource(void *, unsigned id)
{
	iconId = static_cast<int>(id);
	return &resourceIcon;
}

int const Width = 6;
int const Height = 4;

// Column `c`, row `r`: red 16 a column, green 0x40, blue 0x20 + 8 a row.
unsigned short Expected(int c, int r)
{
	return static_cast<unsigned short>(((0x20 + r * 8) >> 3) | ((0x40 >> 2) << 5) | (((c * 0x10) >> 3) << 11));
}

// A PCX of four 8-bit planes (red, green, blue, alpha), all literals.
void Write_Full_Colour(char const * name)
{
	std::vector<unsigned char> bytes(128, 0);
	bytes[0] = 10;
	bytes[1] = 5;
	bytes[2] = 1;
	bytes[3] = 8;
	bytes[8] = Width - 1;
	bytes[10] = Height - 1;
	bytes[0x41] = 4;
	bytes[0x42] = Width;
	for (int r = 0; r < Height; ++r) {
		for (int c = 0; c < Width; ++c) {
			bytes.push_back(static_cast<unsigned char>(c * 0x10));
		}
		for (int c = 0; c < Width; ++c) {
			bytes.push_back(0x40);
		}
		for (int c = 0; c < Width; ++c) {
			bytes.push_back(static_cast<unsigned char>(0x20 + r * 8));
		}
		for (int c = 0; c < Width; ++c) {
			bytes.push_back(0x10);
		}
	}
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes.data(), static_cast<int>(bytes.size()));
	file.Close();
}

unsigned short At(Surface * surface, int x, int y)
{
	auto const * const base = static_cast<unsigned char const *>(surface->Lock(0, 0));
	unsigned short value = 0;
	std::memcpy(&value, base + y * surface->GetPitch() + x * 2, 2);
	surface->Unlock();
	return value;
}

void Clear(Surface * surface)
{
	auto * const base = static_cast<unsigned char *>(surface->Lock(0, 0));
	std::memset(base, 0, static_cast<std::size_t>(surface->GetPitch() * surface->GetHeight()));
	surface->Unlock();
}

void TestIcon()
{
	Platform::LoadIconFileHandler = &Icon_From_File;
	Platform::LoadIconHandler = &Icon_From_Resource;
	char const * const argv[] = {"gamemd.exe", "-SPEEDCONTROL", "-ICON", "Resources/clienticon.ico"};

	Library::Clear();
	Library::Delta1::Start_Up(4, argv);
	Check("not chosen: gamemd's icon", Library::Delta1::Window_Icon(nullptr) == &resourceIcon && iconId == 0x5D
		&& iconFile.empty());

	Library::Select(Library::Id::Delta1);
	Library::Delta1::Start_Up(4, argv);
	Check("-icon: the file's icon", Library::Delta1::Window_Icon(nullptr) == &fileIcon
		&& iconFile == "Resources/clienticon.ico");
	fileLoads = false;
	iconId = 0;
	Check("-icon not loaded: gamemd's", Library::Delta1::Window_Icon(nullptr) == &resourceIcon && iconId == 0x5D);
	fileLoads = true;

	Library::Clear();
	Library::Select(Library::Id::Delta1);
	char const * const plain[] = {"gamemd.exe", "-icon"};
	iconFile.clear();
	Library::Delta1::Start_Up(2, plain);
	Check("-icon with no file after it: gamemd's", Library::Delta1::Window_Icon(nullptr) == &resourceIcon
		&& iconFile.empty());
	Platform::LoadIconFileHandler = nullptr;
	Platform::LoadIconHandler = nullptr;
}

void TestPictures()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Write_Full_Colour("d1full.pcx");

	Library::Clear();
	Check("not chosen: four planes as gamemd reads them", !Library::Delta1::Full_Colour_Planes(4));
	Check("not chosen: no PCX loading screen", !Library::Delta1::Is_PCX("ls.pcx"));
	Library::Select(Library::Id::Delta1);
	Check("planes: 4 only", Library::Delta1::Full_Colour_Planes(4) && !Library::Delta1::Full_Colour_Planes(3)
		&& !Library::Delta1::Full_Colour_Planes(1));
	Check("PCX names", Library::Delta1::Is_PCX("LSCUSTOM.PCX") && Library::Delta1::Is_PCX("a.pcx")
		&& !Library::Delta1::Is_PCX("ls800obs.shp") && !Library::Delta1::Is_PCX("pcx") && !Library::Delta1::Is_PCX(nullptr));

	// Mode 2 keeps the reader's 16-bit pixels.
	PCX cache;
	Check("mode 2: read", cache.ForceLoadFile("d1full.pcx", 2, 0));
	BSurface * const read = cache.GetSurface("d1full.pcx", nullptr);
	Check("mode 2: 6 x 4, 16-bit", read != nullptr && read->GetWidth() == Width && read->GetHeight() == Height
		&& read->GetBytesPerPixel() == 2 && Library::Delta1::Full_Colour_Surface(read));
	if (read != nullptr) {
		bool same = true;
		for (int r = 0; r < Height; ++r) {
			for (int c = 0; c < Width; ++c) {
				same = same && At(read, c, r) == Expected(c, r);
			}
		}
		Check("mode 2: the full-colour pixels", same);
	}
	BSurface narrow(2, 2, 1, nullptr);
	Check("an 8-bit picture is not full colour", !Library::Delta1::Full_Colour_Surface(&narrow));

	// A loading screen wider than its area: centred and cropped.
	BSurface screen(8, 8, 2, nullptr);
	Clear(&screen);
	RectangleStruct const area{1, 1, 4, 4};
	Check("loading screen: drawn", Library::Delta1::Draw_Load_Screen(&screen, area, "D1FULL.PCX"));
	Check("loading screen: cropped to the middle columns", At(&screen, 1, 1) == Expected(1, 0)
		&& At(&screen, 4, 4) == Expected(4, 3) && At(&screen, 0, 0) == 0 && At(&screen, 5, 1) == 0
		&& At(&screen, 1, 5) == 0);
	Check("loading screen: let go", PCX::Instance.GetSurface("d1full.pcx", nullptr) == nullptr);

	// Smaller than its area: centred.
	Clear(&screen);
	RectangleStruct const whole{0, 0, 8, 8};
	Check("small screen: drawn", Library::Delta1::Draw_Load_Screen(&screen, whole, "d1full.pcx"));
	Check("small screen: centred", At(&screen, 1, 2) == Expected(0, 0) && At(&screen, 6, 5) == Expected(5, 3)
		&& At(&screen, 0, 2) == 0 && At(&screen, 7, 5) == 0 && At(&screen, 1, 1) == 0 && At(&screen, 1, 6) == 0);
	Check("a shape name is not drawn", !Library::Delta1::Draw_Load_Screen(&screen, whole, "ls800obs.shp"));
	Check("a missing picture is not drawn", !Library::Delta1::Draw_Load_Screen(&screen, whole, "d1none.pcx"));

	RawFileClass("d1full.pcx").DeleteFile();
	Library::Clear();
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
}

} // namespace

int main()
{
	TestIcon();
	TestPictures();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
