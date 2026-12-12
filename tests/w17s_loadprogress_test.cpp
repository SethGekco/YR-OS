// The loading screen's manager and the player's loading screen palette
// (wave 17a, shell pass).
// VERIFIES 0x552A40
// VERIFIES 0x552AA0
// VERIFIES 0x554370
// VERIFIES 0x552B10
// VERIFIES 0x552BE0
// VERIFIES 0x552C90
// VERIFIES 0x552CC0
// VERIFIES 0x554100
// VERIFIES 0x554150
// VERIFIES 0x5541C0
// VERIFIES 0x554280
// VERIFIES 0x72B530
// VERIFIES 0x72A9C0
// VERIFIES 0x72A9E0
//
// Expected values by hand from the disassembly. The palette files are 768
// bytes written here (byte 0 a tag per file: the palette's entry 0 red is
// the tag times 4, as in tests/w17s_art_test.cpp). The font has no data,
// so every text measures 0 by 0 (GetTextDimension's answer without data).
#include "game/globals.h"
#include "ui/loadprogressmanager.h"

#include "bitfont/bitfont.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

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

// A surface that records whole copies onto it.
struct Target : BSurface
{
	Target() : BSurface(4, 4) {}
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		++Copies;
		Source = source;
		Flags = (unknown1 ? 10 : 0) + (unknown2 ? 1 : 0);
		return true;
	}
	int Copies = 0;
	Surface * Source = nullptr;
	int Flags = -1;
};

// A surface that counts its destruction.
int surfacesGone = 0;
struct Counted : BSurface
{
	Counted() : BSurface(2, 2) {}
	~Counted() override { ++surfacesGone; }
};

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

int Tag(BytePalette const * palette)
{
	return palette == nullptr ? -1 : palette->Entries[0].R / 4;
}

char const * const PlayerFiles[11] = {
	"MPLSU.PAL", "MPLSK.PAL", "MPLSF.PAL", "MPLSG.PAL", "MPLSUK.PAL", "MPLSL.PAL", "MPLSI.PAL", "MPLSC.PAL",
	"MPLSR.PAL", "MPYLS.PAL", "MPLSOBS.PAL",
};

void ResetPlayer()
{
	OwnerDraw::ReleaseLoadScreenPlayerPalettes();
	OwnerDraw::LoadScreenPlayerPaletteKind = 0;
	Game::ObserverMode = 0;
}

void TestPlayerPalette()
{
	using namespace OwnerDraw;
	// Tags 40 to 49 for the countries, 50 for the observers.
	for (int i = 0; i < 11; ++i) {
		WritePalette(PlayerFiles[i], static_cast<unsigned char>(40 + i));
	}
	WritePalette("W17SCUST.PAL", 60);

	// Each country's file, kind 1.
	for (int country = 0; country < 10; ++country) {
		ResetPlayer();
		LoadLoadScreenPlayerPalette(country);
		Check("country " + std::to_string(country), Tag(LoadScreenPlayerPalette) == 40 + country
			&& LoadScreenPlayerConvert != nullptr && LoadScreenPlayerPaletteKind == 1);
	}
	// Another country: nothing loaded, kind 1 all the same.
	for (int country : {10, -1, 0x100}) {
		ResetPlayer();
		LoadLoadScreenPlayerPalette(country);
		Check("no country " + std::to_string(country), LoadScreenPlayerPalette == nullptr
			&& LoadScreenPlayerConvert == nullptr && LoadScreenPlayerPaletteKind == 1);
	}
	// Kind 1 without a convert: loaded again (kind 0 first).
	LoadLoadScreenPlayerPalette(3);
	Check("kind 1, no convert: loaded", Tag(LoadScreenPlayerPalette) == 43 && LoadScreenPlayerPaletteKind == 1);

	// Loaded: another country keeps the first one's palette.
	ConvertClass * const kept = LoadScreenPlayerConvert;
	int const converts = ConvertClass::Array.Count;
	LoadLoadScreenPlayerPalette(5);
	Check("loaded: kept", LoadScreenPlayerConvert == kept && Tag(LoadScreenPlayerPalette) == 43
		&& ConvertClass::Array.Count == converts);

	// Observer mode with a country's loaded: the four go (the custom pair
	// too), then the observers' palette, kind 2.
	ReloadLoadScreenCustomPalette("W17SCUST.PAL");
	Check("custom there", LoadScreenCustomConvert != nullptr);
	int const withCustom = ConvertClass::Array.Count;
	Game::ObserverMode = 1;
	LoadLoadScreenPlayerPalette(5);
	Check("observer: its palette", Tag(LoadScreenPlayerPalette) == 50 && LoadScreenPlayerPaletteKind == 2
		&& LoadScreenCustomConvert == nullptr && LoadScreenCustomPalette == nullptr
		&& ConvertClass::Array.Count == withCustom - 1);
	// Again: kept.
	ConvertClass * const observers = LoadScreenPlayerConvert;
	LoadLoadScreenPlayerPalette(0);
	Check("observer again: kept", LoadScreenPlayerConvert == observers && LoadScreenPlayerPaletteKind == 2);

	// Out of observer mode: released, the country's loaded.
	ReloadLoadScreenCustomPalette("W17SCUST.PAL");
	Game::ObserverMode = 0;
	LoadLoadScreenPlayerPalette(8);
	Check("player again: the country's", Tag(LoadScreenPlayerPalette) == 48 && LoadScreenPlayerPaletteKind == 1
		&& LoadScreenCustomConvert == nullptr);

	// Kind 0 with a convert there: loaded over it (the old pair not freed).
	BytePalette * const oldPalette = LoadScreenPlayerPalette;
	ConvertClass * const oldConvert = LoadScreenPlayerConvert;
	LoadScreenPlayerPaletteKind = 0;
	int const before = ConvertClass::Array.Count;
	LoadLoadScreenPlayerPalette(9);
	Check("kind 0, a convert: loaded over it", Tag(LoadScreenPlayerPalette) == 49 && LoadScreenPlayerConvert != oldConvert
		&& ConvertClass::Array.Count == before + 1 && LoadScreenPlayerPaletteKind == 1);
	delete oldConvert;
	::operator delete(oldPalette);

	// Observer mode with the observers' kind but no convert: loaded.
	ResetPlayer();
	LoadScreenPlayerPaletteKind = 2;
	Game::ObserverMode = 1;
	LoadLoadScreenPlayerPalette(1);
	Check("kind 2, no convert: loaded", Tag(LoadScreenPlayerPalette) == 50 && LoadScreenPlayerPaletteKind == 2);
	ResetPlayer();
}

void TestHelpers()
{
	Point2D to{1, 2};
	Point2D const from{-7, 9};
	Check("copy point", OwnerDraw::CopyPoint(&to, &from) == &to && to.X == -7 && to.Y == 9);
	RectangleStruct rect{10, 20, 30, 40};
	OwnerDraw::InsetRect(&rect, 3);
	Check("inset", rect.X == 13 && rect.Y == 23 && rect.Width == 24 && rect.Height == 34);
	OwnerDraw::InsetRect(&rect, -4);
	Check("outset", rect.X == 9 && rect.Y == 19 && rect.Width == 32 && rect.Height == 42);
}

bool Same(RectangleStruct const & rect, int x, int y, int w, int h)
{
	return rect.X == x && rect.Y == y && rect.Width == w && rect.Height == h;
}

void Screen(int width, int height)
{
	Drawing::RenderWidth = width;
	Drawing::RenderHeight = height;
}

void TestLayout()
{
	LoadProgressManager manager;
	RectangleStruct const mark{-9, -9, -9, -9};

	// A campaign: the three bands.
	SessionClass::Instance.GameMode = 0;
	Screen(640, 480);
	manager.Layout();
	Check("campaign 640", Same(manager.TitleBarRect, 0, 0, 640, 40) && Same(manager.LoadBarSHPRect, 0, 40, 640, 400)
		&& Same(manager.LoadScreenSHPRect, 0, 440, 640, 40));
	Screen(1024, 768);
	manager.Layout();
	Check("campaign 1024", Same(manager.TitleBarRect, 112, 84, 800, 40)
		&& Same(manager.LoadBarSHPRect, 112, 124, 800, 520) && Same(manager.LoadScreenSHPRect, 112, 644, 800, 40));
	// Smaller than the frame: the halves toward zero.
	Screen(701, 501);
	manager.Layout();
	Check("campaign 701", Same(manager.TitleBarRect, -49, -49, 800, 40)
		&& Same(manager.LoadBarSHPRect, -49, -9, 800, 520) && Same(manager.LoadScreenSHPRect, -49, 511, 800, 40));

	// Otherwise only the whole frame.
	SessionClass::Instance.GameMode = 3;
	manager.TitleBarRect = mark;
	manager.LoadScreenSHPRect = mark;
	Screen(640, 480);
	manager.Layout();
	Check("skirmish 640", Same(manager.LoadBarSHPRect, 0, 0, 640, 480) && Same(manager.TitleBarRect, -9, -9, -9, -9)
		&& Same(manager.LoadScreenSHPRect, -9, -9, -9, -9));
	Screen(1025, 769);
	manager.Layout();
	Check("skirmish 1025", Same(manager.LoadBarSHPRect, 112, 84, 800, 600));
	Screen(639, 479);
	manager.Layout();
	Check("skirmish 639", Same(manager.LoadBarSHPRect, -80, -60, 800, 600));

	// The bar's position and limit.
	manager.LoadBarSHPRect = RectangleStruct{100, 200, 1, 1};
	manager.LoadScreenSHPRect = RectangleStruct{300, 400, 1, 1};
	Point2D at{0, 0};
	Screen(640, 480);
	Check("bar, skirmish 640", manager.BarPosition(&at) == &at && at.X == 0x70 && at.Y == 0x1C8);
	Check("limit, skirmish 640", manager.BarLimit() == 0x146);
	Screen(800, 600);
	manager.BarPosition(&at);
	Check("bar, skirmish 800", at.X == 0x74 && at.Y == 200 + 0x141);
	Check("limit, skirmish 800", manager.BarLimit() == 0x196);
	SessionClass::Instance.GameMode = 0;
	manager.BarPosition(&at);
	Check("bar, campaign 800", at.X == 300 + 0xA4 && at.Y == 407);
	Screen(640, 480);
	manager.BarPosition(&at);
	Check("bar, campaign 640", at.X == 300 + 0x54 && at.Y == 407);
	Check("limit, campaign", manager.BarLimit() == -1);

	// The centred point and the text box.
	Point2D point{5, 6};
	Screen(799, 2000);
	LoadProgressManager::CentrePoint(&point);
	Check("centre: narrow", point.X == 5 && point.Y == 6);
	Screen(1024, 768);
	LoadProgressManager::CentrePoint(&point);
	Check("centre: wide", point.X == 117 && point.Y == 90);
	Screen(801, 599);
	LoadProgressManager::CentrePoint(&point);
	Check("centre: toward zero", point.X == 117 && point.Y == 90);
	RectangleStruct box{};
	Screen(640, 480);
	Check("text box 640", LoadProgressManager::TextBoxRect(&box) == &box && Same(box, 0x10, 0xEB, 200, 20));
	Screen(700, 480);
	LoadProgressManager::TextBoxRect(&box);
	Check("text box 700", Same(box, 0x14, 0x12C, 200, 20));
	Screen(1024, 768);
	LoadProgressManager::TextBoxRect(&box);
	Check("text box 1024", Same(box, 0x14 + 112, 0x12C + 84, 200, 20));
}

unsigned short PixelAt(BSurface & surface, int x, int y)
{
	unsigned short value;
	std::memcpy(&value, static_cast<char *>(surface.Buffer.Block) + (y * surface.Width + x) * 2, 2);
	return value;
}

void Fill(BSurface & surface, unsigned short value)
{
	for (int y = 0; y < surface.Height; ++y) {
		for (int x = 0; x < surface.Width; ++x) {
			std::memcpy(static_cast<char *>(surface.Buffer.Block) + (y * surface.Width + x) * 2, &value, 2);
		}
	}
}

// Whether exactly the pixels of `rect` (clipped to the surface) changed.
bool Darkened(BSurface & surface, RectangleStruct const & rect)
{
	for (int y = 0; y < surface.Height; ++y) {
		for (int x = 0; x < surface.Width; ++x) {
			bool const inside = x >= rect.X && x < rect.X + rect.Width && y >= rect.Y && y < rect.Y + rect.Height;
			if ((PixelAt(surface, x, y) != 0xFFFF) != inside) {
				return false;
			}
		}
	}
	return true;
}

void TestText()
{
	BitFont * const savedFont = BitFont::Instance;
	static BitFont font;
	BitFont::Instance = &font;
	BSurface surface(40, 30);
	struct Case
	{
		int Align;
		bool Full;
		RectangleStruct Expected;
	};
	// x 10, y 12, width 16; the text 0 by 0, grown by 4.
	Case const cases[] = {
		{0, false, {6, 8, 8, 8}},
		{1, false, {14, 8, 8, 8}},  // centred: 16 / 2 + 10
		{2, false, {22, 8, 8, 8}},  // ending at 26
		{3, false, {14, 8, 8, 8}},  // bit 0 first
		{0, true, {6, 8, 24, 8}},
		{1, true, {6, 8, 24, 8}},
		{2, true, {6, 8, 24, 8}},
	};
	for (Case const & one : cases) {
		Fill(surface, 0xFFFF);
		LoadProgressManager::DrawTextBackdrop(u"abc", &surface, 10, 12, 16, one.Align, one.Full);
		Check("backdrop " + std::to_string(one.Align) + (one.Full ? " full" : ""), Darkened(surface, one.Expected));
	}

	// The text: the font's bounds the box, its colour the pixel, field_41
	// set. By hand under 565: the low word 0xC345 gives red 0x18 << 3 =
	// 0xC0, green (0x61A << 2) & 0xFF = 0x68, blue 5 << 3 = 0x28, the
	// COLORREF 0x2868C0; DrawWideText makes it the pixel 0xC345 again (the
	// high word 0x1 is dropped).
	RectangleStruct const rect{3, 4, 20, 10};
	font.Bounds = LTRBStruct{};
	font.Color = 0;
	font.field_41 = false;
	LoadProgressManager::DrawText(nullptr, &surface, &rect, 0x1C345u, 0);
	Check("text: the box", font.Bounds.Left == 3 && font.Bounds.Top == 4 && font.Bounds.Right == 23
		&& font.Bounds.Bottom == 14);
	Check("text: the colour", font.Color == 0xC345 && font.field_41);
	// Under 555 (shifts 10/3, 5/3, 0/3), by hand: 0x4210 gives red 0x10 <<
	// 3 = 0x80, green (0x210 << 3) & 0xFF = 0x80, blue 0x80, back to 0x4210.
	Drawing::RedShiftLeft = 10;
	Drawing::GreenShiftRight = 3;
	LoadProgressManager::DrawText(nullptr, &surface, &rect, 0x4210u, 0);
	Check("text: 555", font.Color == 0x4210);
	Set565();
	BitFont::Instance = savedFont;
}

void TestInstance()
{
	// Made once.
	LoadProgressManager::Instance = nullptr;
	LoadProgressManager::Make_Instance();
	LoadProgressManager * const made = LoadProgressManager::Instance;
	Check("made", made != nullptr && made->field_4 == nullptr && made->field_8 == nullptr && made->LoadMessage == nullptr
		&& made->TitleBarSHP == nullptr && !made->TitleBarSHP_loaded && made->ProgressSurface == nullptr);
	LoadProgressManager::Make_Instance();
	Check("made once", LoadProgressManager::Instance == made);

	// Slot 0: message 0x11AE copies the progress surface to the hidden one.
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Check("slot 0: no surface", made->Receive_Notice(0x11AE, 7) && hidden.Copies == 0);
	auto * const progress = new Counted;
	made->ProgressSurface = progress;
	Check("slot 0: another message", !made->Receive_Notice(0x11AF, 0) && hidden.Copies == 0);
	Check("slot 0: copied", made->Receive_Notice(0x11AE, 0) && hidden.Copies == 1 && hidden.Source == progress
		&& hidden.Flags == 1);
	DSurface::Hidden = savedHidden;

	// Deleted: the shapes it loaded freed, the palettes released, the
	// surface deleted.
	made->TitleBarSHP = static_cast<SHPStruct *>(::operator new(16));
	made->TitleBarSHP_loaded = true;
	made->LoadBarSHP = static_cast<SHPStruct *>(::operator new(16));
	made->LoadBarSHP_loaded = true;
	OwnerDraw::LoadScreenPalette = static_cast<BytePalette *>(::operator new(sizeof(BytePalette)));
	OwnerDraw::LoadScreenPlayerPalette = static_cast<BytePalette *>(::operator new(sizeof(BytePalette)));
	surfacesGone = 0;
	LoadProgressManager::Delete_Instance();
	Check("deleted", LoadProgressManager::Instance == nullptr && surfacesGone == 1);
	Check("deleted: palettes released", OwnerDraw::LoadScreenPalette == nullptr
		&& OwnerDraw::LoadScreenPlayerPalette == nullptr);
	LoadProgressManager::Delete_Instance();
	Check("deleted: none", LoadProgressManager::Instance == nullptr);

	// The destructor on its own: a shape it did not load (a static here,
	// which freeing would abort on) is left alone, a flag with no shape is
	// harmless, the surface goes. The pointers it clears are not read
	// after it (the object is gone; the clearing is unobservable in C++).
	{
		LoadProgressManager manager;
		static unsigned char borrowed[16];
		manager.LoadScreenSHP = reinterpret_cast<SHPStruct *>(borrowed);
		manager.LoadScreenSHP_loaded = false;
		manager.LoadBarSHP = static_cast<SHPStruct *>(::operator new(16));
		manager.LoadBarSHP_loaded = true;
		manager.TitleBarSHP_loaded = true; // with no shape
		manager.ProgressSurface = new Counted;
		surfacesGone = 0;
	}
	Check("destructor: the surface", surfacesGone == 1);
}

void TestArchives()
{
	WritePalette("LDSCRN.PAL", 21);
	WritePalette("LDSCRNA.PAL", 22);
	WritePalette("LDSCRNS.PAL", 23);
	WritePalette("SPLDBR.PAL", 24);
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;

	// A campaign: both archives (missing here, named), the side's palettes.
	SessionClass::Instance.GameMode = 0;
	scenario.PlayerSideIndex = 1;
	auto * manager = new LoadProgressManager;
	manager->LoadArchives();
	Check("archives made", manager->field_8 != nullptr && manager->field_4 != nullptr
		&& std::strcmp(manager->field_8->FileName, "LOADMD.MIX") == 0
		&& std::strcmp(manager->field_4->FileName, "LOAD.MIX") == 0);
	Check("campaign: the side's palettes", Tag(OwnerDraw::LoadScreenSidePalette) == 23
		&& Tag(OwnerDraw::LoadScreenPalette) == 21 && Tag(OwnerDraw::SplashBarPalette) == 24
		&& OwnerDraw::LoadScreenPlayerConvert == nullptr);
	MixFileClass * const md = manager->field_8;
	MixFileClass * const plain = manager->field_4;
	manager->LoadArchives();
	Check("archives kept", manager->field_8 == md && manager->field_4 == plain);
	delete manager;
	Check("deleted: palettes released", OwnerDraw::LoadScreenPalette == nullptr
		&& OwnerDraw::LoadScreenSideConvert == nullptr);

	// Otherwise the first player's country.
	SessionClass::Instance.GameMode = 3;
	static NodeNameType node = {};
	node.SetCountry(4);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&node);
	Game::ObserverMode = 0;
	OwnerDraw::LoadScreenPlayerPaletteKind = 0;
	manager = new LoadProgressManager;
	manager->LoadArchives();
	Check("skirmish: the country's palette", Tag(OwnerDraw::LoadScreenPlayerPalette) == 44
		&& OwnerDraw::LoadScreenPlayerPaletteKind == 1 && OwnerDraw::LoadScreenConvert == nullptr);
	delete manager;
	Check("skirmish: released", OwnerDraw::LoadScreenPlayerConvert == nullptr);
	NodeNameType::Array.Clear();
	OwnerDraw::LoadScreenPlayerPaletteKind = 0;
	ScenarioClass::Instance = savedScenario;
	SessionClass::Instance.GameMode = 0;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	// Every file the test writes (W17SCUST.PAL, the load screen palettes,
	// the players' files) goes into a directory of its own, so parallel
	// runs of other tests do not see them (wave 24a).
	::mkdir("w17s_loadprogress.d", 0755);
	if (::chdir("w17s_loadprogress.d") != 0) {
		std::printf("FAIL the test's directory\n");
		return 1;
	}
	static FakeSurface alternate;
	Set565();
	ScreenSurface::Alternate = &alternate;
	TestPlayerPalette();
	TestHelpers();
	TestLayout();
	TestText();
	TestInstance();
	TestArchives();
	ScreenSurface::Alternate = nullptr;
	for (char const * name : PlayerFiles) {
		std::remove(name);
	}
	for (char const * name : {"W17SCUST.PAL", "LDSCRN.PAL", "LDSCRNA.PAL", "LDSCRNS.PAL", "SPLDBR.PAL"}) {
		std::remove(name);
	}
	Drawing::RenderWidth = 0;
	Drawing::RenderHeight = 0;
	if (::chdir("..") == 0) {
		::rmdir("w17s_loadprogress.d");
	}
	if (failures == 0) {
		std::printf("w17s_loadprogress_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
