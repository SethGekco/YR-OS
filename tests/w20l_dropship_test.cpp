// The dropship loadout screen (wave 20b, lower range): the empty colour
// constructor, the money counter's draw, the unit information box and the
// whole screen driven through the input manager.
//
// The counter and the box are drawn on an 800 by 600 hidden surface of
// 16-bit pixels from a background surface of one byte a pixel whose
// indices tell the place they came from (each a distinct colour through
// the test's drawer, read back from its table). The expected picture is
// built by hand: the background's rectangle copied pixel by pixel, then
// the expected lines printed with Fancy_Text_Print_Wide itself (verified
// on its own) on a font whose glyph for character c is 1 + c % 7 pixels
// wide and two rows high, every bit set, so the texts show as runs of
// widths; the whole surface is compared.
//
// The screen runs in its own directory with the files it reads: the
// light strips, the LOADOUT title, the pilot, the empty cameo, the arrows,
// the backgrounds for one and two drop ships (index 9 everywhere) and the
// two palettes. The clock is the real one: the test's idle work
// (Game::CallBack, seen through tests/w19l_callbackprobe.h) feeds clicks
// into the input manager (press and release with their positions) 400 ms
// apart, past the screen's 300 ms block, and ends with space. The mouse
// is a stand-in whose position the test sets. Expected values by hand from
// the disassembly:
// - with an allowance (A max 1 cost 100, B unlimited 200, C max 3 cost
//   5000, D another house's, E max 0) the list is A, B, C; the clicks A,
//   A (used up), B, C (too dear), B, the first slot (A back), A leave the
//   picks B, B, A; A's last pick is dropped by the quirk (its count is 1
//   when the picks go in), so drop ship 0 holds B, B for 400, A's count
//   stays 1 and the counter shows 1000 - 500 = 500;
// - without one, the house's buildable infantry and vehicles (a civilian,
//   tech level 9, cost 10, tech level -1 and owner 0 left out) are I1 and
//   U4 to U12; the first cameo (I1), the down arrow and the first cameo
//   again (U5, two further) give I1, U5 for 200.
// VERIFIES 0x4B9BD0
// VERIFIES 0x4B96A0
// VERIFIES 0x4B9890
// VERIFIES 0x4B6C30
#include "w12a_typerules.h"
#include "w15a_ownedfont.h"
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"

#include "bitfont/bitfont.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "file/rawfileclass.h"
#include "graphics/abuffer.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mix/mixfileclass.h"
#include "platform/time.h"
#include "runtime/fixes.h"
#include "platform/windowops.h"
#include "scenario/dropshiploadout.h"
#include "scenario/scenarioclass.h"
#include "shell/msengine.h"
#include "types/weapontypeclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "unittype/unittypeclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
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

bool Same(WideChar const * a, char16_t const * b)
{
	for (int i = 0;; ++i) {
		if (a[i] != b[i]) {
			return false;
		}
		if (a[i] == 0) {
			return true;
		}
	}
}

// --- pixels -------------------------------------------------------------------

unsigned short Pixel(BSurface & surface, int x, int y)
{
	unsigned char const * const base = static_cast<unsigned char const *>(surface.Buffer.Block);
	unsigned short value;
	std::memcpy(&value, base + y * surface.GetPitch() + x * 2, 2);
	return value;
}

void SetPixel(BSurface & surface, int x, int y, unsigned short value)
{
	unsigned char * const base = static_cast<unsigned char *>(surface.Buffer.Block);
	std::memcpy(base + y * surface.GetPitch() + x * 2, &value, 2);
}

void Clear(BSurface & surface)
{
	std::memset(surface.Buffer.Block, 0, static_cast<std::size_t>(surface.GetPitch()) * surface.GetHeight());
}

// The background's index at (x, y): 1 to 60, so a pixel tells its place
// in both directions within a 60-pixel stretch.
unsigned char IndexAt(int x, int y)
{
	return static_cast<unsigned char>(1 + (x * 7 + y * 3) % 60);
}

void Fill_Back(BSurface & back)
{
	unsigned char * const base = static_cast<unsigned char *>(back.Buffer.Block);
	for (int y = 0; y < back.GetHeight(); ++y) {
		for (int x = 0; x < back.GetWidth(); ++x) {
			base[y * back.GetPitch() + x] = IndexAt(x, y);
		}
	}
}

// Whole surfaces compared; the first difference reported.
bool Equal(BSurface & a, BSurface & b, char const * what)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (Pixel(a, x, y) != Pixel(b, x, y)) {
				std::printf("  %s: first difference at %d,%d: %04X, expected %04X\n", what, x, y, Pixel(a, x, y),
					Pixel(b, x, y));
				return false;
			}
		}
	}
	return true;
}

// --- the font and the colour schemes -----------------------------------------

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char glyphs[7 * 3];

void Make_Font(BitFont & font)
{
	for (int c = 1; c < 0x10000; ++c) {
		symbols[c] = static_cast<unsigned short>(1 + c % 7);
	}
	for (int g = 0; g < 7; ++g) {
		glyphs[g * 3] = static_cast<unsigned char>(g + 1);
		glyphs[g * 3 + 1] = 0xFF;
		glyphs[g * 3 + 2] = 0xFF;
	}
	BitFont::InternalData data{};
	data.SymbolDataSize = 3;
	data.FontHeight = 2;
	data.SymbolTable = symbols.data();
	data.Bitmaps = glyphs;
	W15aFont::Own(font, data, sizeof glyphs);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 3;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

// Grey schemes of different values (saturation 0), so the colour tells
// the scheme. Kept: a scheme lists itself in ColorScheme::Array.
ColorScheme * Scheme(char const * name, unsigned char value)
{
	ColorScheme * const scheme = new ColorScheme;
	scheme->ID = static_cast<char *>(std::malloc(std::strlen(name) + 1));
	std::strcpy(scheme->ID, name);
	scheme->ShadeCount = 1;
	scheme->BaseColor = ColorStruct{0, 0, value};
	return scheme;
}

ColorScheme * yellow = nullptr;
ColorScheme * green = nullptr;
ColorScheme * red = nullptr;

// --- the empty colour ----------------------------------------------------------

void TestZeroColor()
{
	ColorStruct color{1, 2, 3};
	Check("Zero_Color: the colour answered", Zero_Color(&color) == &color);
	Check("Zero_Color: R, G and B zero", color.R == 0 && color.G == 0 && color.B == 0);
}

// --- the counter ---------------------------------------------------------------

// The drawer of the counter and box tests: palette entry i is green i * 4
// (16-bit green i), so each index has its own colour.
ConvertClass * Make_Drawer()
{
	BytePalette palette{};
	for (int i = 0; i < 256; ++i) {
		palette.Entries[i] = ColorStruct{0, static_cast<unsigned char>((i & 63) * 4), 0};
	}
	return new ConvertClass(palette, palette, DSurface::Primary, 1, false);
}

unsigned short Colour(ConvertClass * convert, int index)
{
	return static_cast<unsigned short const *>(convert->PaletteData)[index];
}

// The background's rectangle `rect` (hidden-surface coordinates) copied
// into `expected` from a background centred on it.
void Copy_Back(BSurface & expected, ConvertClass * convert, BSurface & back, RectangleStruct const & rect)
{
	int const left = (expected.GetWidth() - back.GetWidth()) / 2;
	int const top = (expected.GetHeight() - back.GetHeight()) / 2;
	for (int y = rect.Y; y < rect.Y + rect.Height; ++y) {
		for (int x = rect.X; x < rect.X + rect.Width; ++x) {
			SetPixel(expected, x, y, Colour(convert, IndexAt(x - left, y - top)));
		}
	}
}

void Print(BSurface & surface, char16_t const * text, Point2D where, ColorScheme * scheme, unsigned style)
{
	RectangleStruct bounds;
	Point2D printed;
	Fancy_Text_Print_Wide(&printed, reinterpret_cast<WideChar const *>(text), &surface, surface.GetRect(&bounds),
		&where, scheme, nullptr, style);
}

void TestCounter(ConvertClass * convert)
{
	BSurface hidden(800, 600);
	BSurface expected(800, 600);
	BSurface back(640, 400, 1, nullptr); // left 80, top 100 on the hidden surface
	Fill_Back(back);
	DSurface::Hidden = &hidden;
	Blitter * const blitter = convert->SelectPlainBlitter(BlitterFlags::None);
	Point2D const point{200, 300};
	WideChar const label[] = u"Credits: ";

	if constexpr (Fixes::Enabled) {
		// FIX TextPrintNoFont: without a font only the background, 110 by
		// 15 at the point; the two texts formatted (the executable
		// measures the text through the null font: a fault).
		BitFont::Instance = nullptr;
		Clear(hidden);
		Clear(expected);
		Dropship_DrawCounter(5, 7, &back, &point, label, false, convert, blitter);
		Copy_Back(expected, convert, back, RectangleStruct{200, 300, 110, 15});
		Check("counter: the texts",
			Same(Dropship_CounterText, u"Credits: 5") && Same(Dropship_PreviousText, u"Credits: 7"));
		Check("counter: 110 by 15 at the point, from the background's same place", Equal(hidden, expected, "counter"));
	}

	BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	// Widths by the font (verified on its own): the new text and the
	// previous one.
	int const longWidth = font.GetTextWidth(u"Credits: 12345", 0);
	int const shortWidth = font.GetTextWidth(u"Credits: 5", 0);

	// Plain, with a font: the text in Yellow at the point (style 0x46).
	Clear(hidden);
	Clear(expected);
	Dropship_DrawCounter(12345, 5, &back, &point, label, false, convert, blitter);
	Copy_Back(expected, convert, back, RectangleStruct{200, 300, 110, 15});
	Print(expected, u"Credits: 12345", point, yellow, 0x46);
	Check("counter: printed in Yellow at the point", Equal(hidden, expected, "counter, text"));

	// Centred, the new text longer: it starts further left; the rectangle
	// from its start reaches the previous text's start plus 111.
	{
		Clear(hidden);
		Clear(expected);
		Dropship_DrawCounter(12345, 5, &back, &point, label, true, convert, blitter);
		int const x = point.X - longWidth / 2;
		int const previousX = point.X - shortWidth / 2;
		Copy_Back(expected, convert, back, RectangleStruct{x, 300, previousX - x + 111, 15});
		Print(expected, u"Credits: 12345", point, yellow, 0x146);
		Check("counter: centred, longer: to the previous start plus 111", Equal(hidden, expected, "centred, longer"));
	}

	// Centred, the new text shorter: from the previous start to the new
	// start plus 110.
	{
		Clear(hidden);
		Clear(expected);
		Dropship_DrawCounter(5, 12345, &back, &point, label, true, convert, blitter);
		int const x = point.X - shortWidth / 2;
		int const previousX = point.X - longWidth / 2;
		Copy_Back(expected, convert, back, RectangleStruct{previousX, 300, x - previousX + 110, 15});
		Print(expected, u"Credits: 5", point, yellow, 0x146);
		Check("counter: centred, shorter: from the previous start", Equal(hidden, expected, "centred, shorter"));
	}
	BitFont::Instance = nullptr;
	DSurface::Hidden = nullptr;
}

// --- the information box -------------------------------------------------------

void TestUnitInfo(ConvertClass * convert)
{
	BSurface hidden(800, 600);
	BSurface expected(800, 600);
	BSurface back(640, 400, 1, nullptr);
	Fill_Back(back);
	DSurface::Hidden = &hidden;
	BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	RectangleStruct const box{80 + 0x1C2, 100 + 0x12C, 0xBE, 0x50};

	// No type: the box restored, nothing printed.
	Clear(hidden);
	Clear(expected);
	Dropship_DrawUnitInfo(&back, convert, nullptr, true);
	Copy_Back(expected, convert, back, box);
	Check("box: no type, the background only", Equal(hidden, expected, "box, no type"));

	// The narrow names read as wide strings, two bytes a character: "TANK"
	// is 0x4154 0x4B4E, "Gun" 0x7547 0x006E (its last byte with the
	// terminator), "light" 0x696C 0x6867 0x0074.
	WeaponTypeClass * const gun = new WeaponTypeClass; // kept: types announce their end to the rules
	std::strcpy(gun->Name, "Gun");
	UnitTypeClass * const tank = new UnitTypeClass;
	std::strcpy(tank->Name, "TANK");
	tank->Cost = 700;
	tank->Armor = 3;
	tank->Weapon[0].WeaponType = gun;
	auto Lines = [&](char16_t const * const lines[4], ColorScheme * scheme) {
		Clear(expected);
		Copy_Back(expected, convert, back, box);
		int const rows[4] = {0x12C, 0x13B, 0x14A, 0x159};
		for (int i = 0; i < 4; ++i) {
			Print(expected, lines[i], Point2D{80 + 0x1C2, 100 + rows[i]}, scheme, 0x46);
		}
	};

	Clear(hidden);
	Dropship_DrawUnitInfo(&back, convert, tank, true);
	char16_t const * const available[4] = {u"Name: 䅔䭎", u"Armament: 畇n", u"Armor: 楬桧t",
		u"Cost: 700"};
	Lines(available, green);
	Check("box: available, in Green with the cost", Equal(hidden, expected, "box, available"));

	Clear(hidden);
	Dropship_DrawUnitInfo(&back, convert, tank, false);
	char16_t const * const unavailable[4] = {u"Name: 䅔䭎", u"Armament: 畇n",
		u"Armor: 楬桧t", u"Cost: N/A"};
	Lines(unavailable, red);
	Check("box: not available, in Red, no cost", Equal(hidden, expected, "box, not available"));

	// No weapon: NONE. Armor 0 is "none" (0x6F6E 0x656E).
	tank->Weapon[0].WeaponType = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX DropshipArmorName: an armor past the table reads as no name
		// (the executable reads the word past the table as a pointer).
		tank->Armor = 11;
		Clear(hidden);
		Dropship_DrawUnitInfo(&back, convert, tank, true);
		char16_t const * const plain[4] = {u"Name: 䅔䭎", u"Armament: NONE", u"Armor: ", u"Cost: 700"};
		Lines(plain, green);
		Check("box: no weapon, armor past the table", Equal(hidden, expected, "box, no weapon"));
	}
	tank->Armor = 0;
	Clear(hidden);
	Dropship_DrawUnitInfo(&back, convert, tank, true);
	char16_t const * const none[4] = {u"Name: 䅔䭎", u"Armament: NONE", u"Armor: 潮敮", u"Cost: 700"};
	Lines(none, green);
	Check("box: armor 0", Equal(hidden, expected, "box, armor 0"));

	BitFont::Instance = nullptr;
	DSurface::Hidden = nullptr;
}

// --- the screen's files ---------------------------------------------------------

void Write(char const * name, std::vector<unsigned char> const & bytes)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes.data(), static_cast<int>(bytes.size()));
	file.Close();
}

void Put16(std::vector<unsigned char> & out, std::size_t at, int value)
{
	out[at] = static_cast<unsigned char>(value);
	out[at + 1] = static_cast<unsigned char>(value >> 8);
}

void Put32(std::vector<unsigned char> & out, std::size_t at, int value)
{
	for (int i = 0; i < 4; ++i) {
		out[at + i] = static_cast<unsigned char>(value >> (8 * i));
	}
}

// A shape of `frames` frames, each the whole width and height, its pixels
// stored plain (no compression) and all `index`.
std::vector<unsigned char> Shape(int width, int height, int frames, unsigned char index)
{
	std::size_t const pixels = static_cast<std::size_t>(width) * height;
	std::size_t const start = 8 + 0x18 * static_cast<std::size_t>(frames);
	std::vector<unsigned char> out(start + pixels * frames, 0);
	Put16(out, 2, width);
	Put16(out, 4, height);
	Put16(out, 6, frames);
	for (int f = 0; f < frames; ++f) {
		std::size_t const header = 8 + 0x18 * static_cast<std::size_t>(f);
		Put16(out, header + 4, width);
		Put16(out, header + 6, height);
		Put32(out, header + 0x14, static_cast<int>(start + pixels * f));
	}
	std::memset(out.data() + start, index, pixels * frames);
	return out;
}

char const * const Files[] = {"DGREEN1.SHP", "DGREEN2.SHP", "DGREEN3.SHP", "DGREEN4.SHP", "LOADOUT.SHP", "PILOTLIT.SHP",
	"XXICON.SHP", "DROPUP.SHP", "DROPDOWN.SHP", "DROP0001.SHP", "DROP0002.SHP", "DROPSHIP.PAL", "CAMEO.PAL"};

void WriteFiles()
{
	for (int i = 0; i < 4; ++i) {
		Write(Files[i], Shape(20, 40, 3, 4));
	}
	Write("LOADOUT.SHP", Shape(100, 30, 4, 5));
	Write("PILOTLIT.SHP", Shape(30, 20, 2, 6));
	Write("XXICON.SHP", Shape(60, 48, 2, 7));
	Write("DROPUP.SHP", Shape(16, 16, 2, 8));
	Write("DROPDOWN.SHP", Shape(16, 16, 2, 8));
	Write("DROP0001.SHP", Shape(640, 400, 1, 9));
	Write("DROP0002.SHP", Shape(640, 400, 1, 9));
	std::vector<unsigned char> palette(768);
	for (int i = 0; i < 256; ++i) {
		palette[i * 3] = static_cast<unsigned char>(i % 64);
		palette[i * 3 + 1] = static_cast<unsigned char>((i * 3) % 64);
		palette[i * 3 + 2] = static_cast<unsigned char>((i * 5) % 64);
	}
	Write("DROPSHIP.PAL", palette);
	Write("CAMEO.PAL", palette);
}

void RemoveFiles()
{
	for (char const * name : Files) {
		MixFileClass::Forget_Cached(name);
		RawFileClass file(name);
		file.DeleteFile();
	}
}

// --- the screen's world ----------------------------------------------------------

// The mouse: the position the test sets; the cursor's hides and shows
// counted.
struct Mouse : WWMouseClass
{
	void HideCursor() override { ++Hides; }
	void ShowCursor() override { ++Shows; }
	int GetX() const override { return X; }
	int GetY() const override { return Y; }
	void GetCoords(Point2D * buffer) const override
	{
		buffer->X = X;
		buffer->Y = Y;
	}
	int X = 0;
	int Y = 0;
	int Hides = 0;
	int Shows = 0;
};

// A vector lent the test's items for a scope.
template <class T>
struct Lend
{
	Lend(DynamicVectorClass<T> & vector, std::vector<T> & items) : Vector(vector), Saved(vector)
	{
		vector.Items = items.data();
		vector.Count = static_cast<int>(items.size());
		vector.Capacity = static_cast<int>(items.size());
		vector.IsAllocated = false;
	}
	~Lend()
	{
		Vector.Items = Saved.Items;
		Vector.Count = Saved.Count;
		Vector.Capacity = Saved.Capacity;
		Vector.IsAllocated = Saved.IsAllocated;
		Saved.Items = nullptr;
		Saved.IsAllocated = false;
	}
	DynamicVectorClass<T> & Vector;
	struct Copy
	{
		explicit Copy(DynamicVectorClass<T> const & v) : Items(v.Items), Count(v.Count), Capacity(v.Capacity),
			IsAllocated(v.IsAllocated) {}
		T * Items;
		int Count;
		int Capacity;
		bool IsAllocated;
	} Saved;
};

// One step of the test's input: after `After` ms (from the step before),
// a click at (X, Y) (press and release), a key (X), or the mouse moved.
enum class Kind { Click, Key, Move };
struct Step
{
	unsigned After;
	Kind What;
	int X;
	int Y;
};

Mouse * mouse = nullptr;
InputManagerClass * input = nullptr;
std::vector<Step> script;
std::size_t nextStep = 0;
unsigned stepStart = 0;
unsigned runStart = 0;
int idles = 0;
int updates = 0;

void Idle()
{
	++idles;
	unsigned const now = Platform_TimeGetTime();
	if (now - runStart > 30000) {
		input->Put(0x20); // a safety: the screen should have ended long ago
		return;
	}
	if (nextStep >= script.size() || now - stepStart < script[nextStep].After) {
		return;
	}
	Step const step = script[nextStep++];
	stepStart = now;
	switch (step.What) {
	case Kind::Click:
		mouse->X = step.X;
		mouse->Y = step.Y;
		input->Put(1);
		input->Put(static_cast<unsigned short>(step.X));
		input->Put(static_cast<unsigned short>(step.Y));
		input->Put(0x801);
		input->Put(static_cast<unsigned short>(step.X));
		input->Put(static_cast<unsigned short>(step.Y));
		break;
	case Kind::Key:
		input->Put(static_cast<unsigned short>(step.X));
		break;
	case Kind::Move:
		mouse->X = step.X;
		mouse->Y = step.Y;
		break;
	}
}

void Run(std::vector<Step> const & steps)
{
	script = steps;
	nextStep = 0;
	runStart = Platform_TimeGetTime();
	stepStart = runStart;
	CallBackProbe::Probe probe(&Idle);
	Dropship_Loadout();
	Check("screen: every step taken", nextStep == script.size());
}

std::vector<unsigned char> cameoBytes = Shape(60, 48, 2, 3);

template <class T>
T * Type(char const * name, int cost, unsigned owners)
{
	T * const type = new T; // kept: types announce their end to the rules
	std::strcpy(type->Name, name);
	type->Cost = cost;
	type->OwnerFlags = owners;
	type->TechLevel = 1;
	type->Cameo = reinterpret_cast<SHPStruct *>(cameoBytes.data());
	return type;
}

// The cameos' centres for a background at 80, 100: column 571 or 639,
// row 125 + 50 a row, 60 by 48.
Step Cameo(unsigned after, int shown)
{
	return Step{after, Kind::Click, 80 + 0x1EB + (shown % 2) * 68 + 30, 100 + 0x19 + (shown / 2) * 50 + 24};
}

void TestScreen()
{
	mkdir("w20l_dropship.d", 0755);
	if (chdir("w20l_dropship.d") != 0) {
		Check("screen: its directory", false);
		return;
	}
	WriteFiles();

	BSurface hidden(800, 600);
	DSurface::Hidden = &hidden;
	Mouse pointer;
	mouse = &pointer;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &pointer;
	InputManagerClass manager;
	input = &manager;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = &manager;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) {
		++updates;
		return 0;
	};
	BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	BytePalette grey{};
	FileSystem::CAMEO_PAL = new ConvertClass(grey, grey, DSurface::Primary, 1, false);
	W20wStrings::Scope strings({{"TXT_CREDITS_COLON", u"Credits: "}});
	MSEngine::RedrawPending = false;

	HouseTypeClass * const country = new HouseTypeClass; // kept
	std::vector<HouseTypeClass *> countries{country};
	Lend<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries);
	HouseClass * const player = new HouseClass; // kept
	player->Type = country;
	player->Balance = 1000;
	player->TechLevel = 5;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;
	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass());
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario.get();
	scenario->Random.Disabled = true;
	Surface * const savedTemp = DSurface::Temp;

	// The alpha and depth buffers the screen replaces and gives back.
	ABuffer::Instance = new ABuffer(RectangleStruct{0, 0, 100, 50});
	ZBuffer::Instance = new ZBuffer(RectangleStruct{0, 0, 100, 50});

	// With an allowance.
	{
		UnitTypeClass * const a = Type<UnitTypeClass>("A", 100, 1);
		UnitTypeClass * const b = Type<UnitTypeClass>("B", 200, 1);
		UnitTypeClass * const c = Type<UnitTypeClass>("C", 5000, 1);
		UnitTypeClass * const d = Type<UnitTypeClass>("D", 100, 2);
		UnitTypeClass * const e = Type<UnitTypeClass>("E", 100, 1);
		TechnoTypeClass * const types[5] = {a, b, c, d, e};
		int const maximums[5] = {1, -1, 3, 1, 0};
		for (int i = 0; i < 5; ++i) {
			scenario->AllowableUnits.AddItem(types[i]);
			scenario->AllowableUnitMaximums.AddItem(maximums[i]);
			scenario->DropshipUnitCounts.AddItem(0);
		}
		scenario->StartingDropships = 1;
		Run({Cameo(100, 0), Cameo(400, 0), Cameo(400, 1), Cameo(400, 2), Cameo(400, 1),
			Step{400, Kind::Click, 80 + 0x35 + 30, 100 + 69 + 24}, Cameo(400, 0), Step{400, Kind::Move, 601, 149},
			Step{2500, Kind::Key, 0x20, 0}});

		DropshipStruct const & ship = player->DropshipData[0];
		Check("allowance: drop ship 0 holds B, B", ship.Count == 2 && ship.Types[0] == b && ship.Types[1] == b);
		Check("allowance: their cost", ship.TotalCost == 400);
		Check("allowance: the other ships empty", player->DropshipData[1].Count == 0 && player->DropshipData[2].Count == 0);
		Check("allowance: A counted once (its last pick dropped)", scenario->DropshipUnitCounts.Items[0] == 1);
		Check("allowance: the other counts 0", scenario->DropshipUnitCounts.Items[1] == 0
			&& scenario->DropshipUnitCounts.Items[2] == 0 && scenario->DropshipUnitCounts.Items[3] == 0
			&& scenario->DropshipUnitCounts.Items[4] == 0);
		Check("allowance: the counter at the money left", Same(Dropship_CounterText, u"Credits: 500"));
		Check("allowance: no money spent", player->Balance == 1000);

		// The hidden surface: cleared outside the background, the background
		// drawn (index 9), the red frame round the hovered cameo (A, used
		// up) on top.
		Check("allowance: outside the background cleared", Pixel(hidden, 10, 10) == 0 && Pixel(hidden, 79, 99) == 0);
		Check("allowance: the background drawn", Pixel(hidden, 85, 105) != 0);
		Check("allowance: the red frame round A", Pixel(hidden, 571, 125) == 0xF800 && Pixel(hidden, 600, 125) == 0xF800
			&& Pixel(hidden, 571, 150) == 0xF800);
		Check("allowance: the hidden surface shown", updates > 0);
	}
	Check("screen: the alpha buffer back to its size", ABuffer::Instance != nullptr
		&& ABuffer::Instance->Bounds.X == 0 && ABuffer::Instance->Bounds.Y == 0 && ABuffer::Instance->Bounds.Width == 100
		&& ABuffer::Instance->Bounds.Height == 50);
	Check("screen: the depth buffer made at that size", ZBuffer::Instance != nullptr
		&& ZBuffer::Instance->Bounds.Width == 100 && ZBuffer::Instance->Bounds.Height == 50);
	Check("screen: the cursor shown as often as hidden", pointer.Hides == pointer.Shows && pointer.Hides >= 2);
	Check("screen: the hidden surface is the temporary one", DSurface::Temp == &hidden);
	Check("screen: the gadgets forgotten", GadgetClass::StuckOn == nullptr && GadgetClass::Focused == nullptr
		&& GadgetClass::LastList == nullptr);
	if constexpr (Fixes::Enabled) {
		// FIX GadgetHoveredFreed: the hovered cameo is forgotten too.
		Check("screen: Hovered forgotten (fix)", GadgetClass::Hovered == nullptr);
	}
	// The executable leaves Hovered on the freed cameo (GadgetClass's
	// destructor, 0x4E1390; the next Input tells it OnMouseLeave through
	// freed memory): the test forgets it before the next screen.
	GadgetClass::Hovered = nullptr;

	// Without one: the buildable infantry and vehicles.
	{
		scenario->AllowableUnits.Clear();
		scenario->AllowableUnitMaximums.Clear();
		scenario->DropshipUnitCounts.Clear();
		player->DropshipData[0].Count = 0;
		player->DropshipData[0].TotalCost = 0;
		InfantryTypeClass * const i1 = Type<InfantryTypeClass>("I1", 100, 1);
		InfantryTypeClass * const i2 = Type<InfantryTypeClass>("I2", 100, 1);
		i2->Category = 1; // civilian
		InfantryTypeClass * const i3 = Type<InfantryTypeClass>("I3", 100, 1);
		i3->TechLevel = 9;
		std::vector<InfantryTypeClass *> infantry{i1, i2, i3};
		std::vector<UnitTypeClass *> units;
		for (int i = 1; i <= 12; ++i) {
			char name[8];
			std::snprintf(name, sizeof name, "U%d", i);
			units.push_back(Type<UnitTypeClass>(name, 100, 1));
		}
		units[0]->Cost = 10;
		units[1]->TechLevel = -1;
		units[2]->OwnerFlags = 0;
		Lend<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry);
		Lend<UnitTypeClass *> lentUnits(UnitTypeClass::Array, units);
		scenario->StartingDropships = 2;
		// The down arrow at 80 + 0x22D, 100 + 0xE5, 16 by 16.
		Run({Cameo(100, 0), Step{400, Kind::Click, 80 + 0x22D + 8, 100 + 0xE5 + 8}, Cameo(400, 0),
			Step{400, Kind::Key, 0x20, 0}});
		DropshipStruct const & ship = player->DropshipData[0];
		Check("buildable: I1, then U5 two further down", ship.Count == 2 && ship.Types[0] == i1 && ship.Types[1] == units[4]);
		Check("buildable: their cost", ship.TotalCost == 200);
		Check("buildable: the second ship empty", player->DropshipData[1].Count == 0);
	}

	ABuffer::Instance->ReleaseSurface();
	delete ABuffer::Instance;
	ABuffer::Instance = nullptr;
	ZBuffer::Instance->ReleaseSurface();
	delete ZBuffer::Instance;
	ZBuffer::Instance = nullptr;
	DSurface::Temp = savedTemp;
	ScenarioClass::Instance = savedScenario;
	HouseClass::CurrentPlayer = savedPlayer;
	delete FileSystem::CAMEO_PAL;
	FileSystem::CAMEO_PAL = nullptr;
	BitFont::Instance = nullptr;
	Platform::ClientRectHandler = nullptr;
	InputManagerClass::Instance = savedInput;
	WWMouseClass::Instance = savedMouse;
	DSurface::Hidden = nullptr;
	RemoveFiles();
	if (chdir("..") == 0) {
		rmdir("w20l_dropship.d");
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	BSurface primary(16, 16);
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	yellow = Scheme("Yellow", 0x60);
	green = Scheme("Green", 0xA0);
	red = Scheme("Red", 0xE0);

	TestZeroColor();
	ConvertClass * const convert = Make_Drawer();
	TestCounter(convert);
	TestUnitInfo(convert);
	delete convert;
	TestScreen();

	DSurface::Primary = savedPrimary;
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
	if (failures == 0) {
		std::printf("w20l_dropship: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
