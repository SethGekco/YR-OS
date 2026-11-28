// The loading screen's drawing (wave 17b, upper range): the sizes a row is
// made of, the bar (its outline in the scheme's colour, the shape cut to
// the share), the name, a player's row with its flag (PCX::BlitToSurface,
// magenta transparent), the whole display (in a window, one player, each
// node) and the progress that redraws it. Expected values by hand from
// the disassembly. The font is the wave 14d one ('W' 7 wide, 16 pixels;
// line height 4), measured through the verified BitFont::GetTextWidth;
// the pixel format 5-6-5 (hue 0, saturation 255, value 255 packs as
// 0xF800; grey 200 as 0xCE59; magenta as 0xF81F). The shape is a
// ShapeSpy::Sprite (one frame, 10 x 1, at the frame area's corner) drawn
// through recorder palettes, so a bar's run tells its drawer, its pixel and
// its length. DSurface::Hidden and Alternate are real DSurfaces over
// FakeDDSurface (tests/w13s_ddraw.h).
// VERIFIES 0x642E00
// VERIFIES 0x642E40
// VERIFIES 0x642E80
// VERIFIES 0x642EF0
// VERIFIES 0x643400
// VERIFIES 0x643670
// VERIFIES 0x643720
// VERIFIES 0x643AE0
// VERIFIES 0x643C50
// VERIFIES 0x6BA580
#include "runtime/fixes.h"
#include "bitfont/bitfont.h"
#include "color/colorscheme.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/loadprogressmanager.h"
#include "ui/pcx.h"
#include "ui/progressscreenclass.h"
#include "ui/shapebuttonclass.h"
#include "w12u_shapespy.h"
#include "w13s_ddraw.h"
#include "w15a_ownedfont.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

using Word = unsigned short;

Word const Red = 0xF800;     // hue 0, saturation 255, value 255
Word const White = 0xFFFF;   // value 255, no saturation
Word const DarkRed = 0xCE59; // grey 200: (25 << 11) | (50 << 5) | 25
Word const Magenta = 0xF81F; // RGB_To_Int(255, 0, 255)
Word const Japan = 0x0841;
Word const Observer = 0x1082;
Word const America = 0x2104;

// The font: 'W' 7 wide (rows 1111111, 1000001, 1111111: 16 pixels); line
// height 4.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4] = {7, 0xFE, 0x82, 0xFE};
BitFont::InternalData fontData{};

void MakeFont(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	symbols[u'W'] = 1;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;
PictureDict::Node * PictureBucket[1];

unsigned HashNothing(Wstring const &)
{
	return 0;
}

// The schemes (raw storage: the constructors register the object).
alignas(ColorScheme) unsigned char schemeStorage[32][sizeof(ColorScheme)];
char alliedName[] = "AlliedLoad";
char sovietName[] = "SovietLoad";
char darkRedName[] = "DarkRed";

char screenWindow = 0;  // the progress screen's window (a tag)
char barControl = 0;    // its control 0x639
int repaints = 0;
// GetClientRect and ClientToScreen asked of the game window. UI::GetDisplayRect
// asks both; DisplayClass::UpdatePrimarySurface asks GetClientRect and stops
// on its 0, so the difference counts the displays shown.
int clientRects = 0;
int toScreens = 0;

int Shown()
{
	return clientRects - toScreens;
}

void * Control(void * dialog, int id)
{
	return dialog == &screenWindow && id == 0x639 ? &barControl : nullptr;
}

int ControlRect(void * window, LTRBStruct * rect)
{
	if (window != &barControl) {
		return 0;
	}
	*rect = LTRBStruct{30, 20, 50, 40};
	return 1;
}

std::intptr_t Repaint(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (window == &screenWindow && message == 0xF) {
		++repaints;
	}
	return 0;
}

int ClientRect(void *, LTRBStruct * rect)
{
	++clientRects;
	// A zero rectangle written: UI::GetDisplayRect reads it whatever the
	// answer (the stack's words in the executable, see FIX
	// UIDisplayRectOrigin).
	*rect = LTRBStruct{};
	return 0; // nothing copied on
}

int ToScreen(void *, Point2D *)
{
	++toScreens;
	return 0;
}

// A surface that counts the whole copies made onto it (the load manager's
// slot 0 copies its progress surface onto DSurface::Hidden).
class CopyProbe final : public XSurface
{
public:
	CopyProbe() : XSurface(4, 4) {}
	bool CopyFromWhole(Surface * source, bool, bool) override
	{
		++Copies;
		Source = source;
		return true;
	}
	int Copies = 0;
	Surface * Source = nullptr;
};

// A surface whose lock fails.
class NoLock final : public XSurface
{
public:
	NoLock() : XSurface(2, 2) {}
	void * Lock(int, int) override
	{
		++Locks;
		return nullptr;
	}
	int Locks = 0;
};

struct World
{
	World()
	{
		MakeFont(Font);
		SavedFont = BitFont::Instance;
		BitFont::Instance = &Font;
		Text = Font.GetTextWidth(u"WWWWWWWWWWWWWWW", 0);

		SavedShifts[0] = Drawing::RedShiftLeft;
		SavedShifts[1] = Drawing::RedShiftRight;
		SavedShifts[2] = Drawing::GreenShiftLeft;
		SavedShifts[3] = Drawing::GreenShiftRight;
		SavedShifts[4] = Drawing::BlueShiftLeft;
		SavedShifts[5] = Drawing::BlueShiftRight;
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftLeft = 5;
		Drawing::GreenShiftRight = 2;
		Drawing::BlueShiftLeft = 0;
		Drawing::BlueShiftRight = 3;

		SavedFocus = DSurface::IsFocused;
		DSurface::IsFocused = true;
		SavedHidden = DSurface::Hidden;
		SavedAlternate = DSurface::Alternate;
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		SavedButton = ShapeButtonClass::PalettePal;
		ShapeButtonClass::PalettePal = Button.Get();

		// The flags (4 x 3): one transparent pixel each, at (1, 1).
		for (int i = 0; i < 12; ++i) {
			UsaPixels[i] = America;
			JapanPixels[i] = Japan;
			ObserverPixels[i] = Observer;
		}
		JapanPixels[5] = Magenta;
		ObserverPixels[5] = Magenta;
		Nodes[0].Key = "usai.pcx";
		Nodes[0].Value.Surface = &Usa;
		Nodes[1].Key = "japi.pcx";
		Nodes[1].Value.Surface = &JapanFlag;
		Nodes[2].Key = "obsi.pcx";
		Nodes[2].Value.Surface = &ObserverFlag;
		Nodes[0].Next = &Nodes[1];
		Nodes[1].Next = &Nodes[2];

		// The schemes: the three named ones, then greys.
		SavedSchemes = ColorScheme::Array.Items;
		SavedSchemeCount = ColorScheme::Array.Count;
		SavedSchemeCapacity = ColorScheme::Array.Capacity;
		for (int i = 0; i < 32; ++i) {
			std::memset(schemeStorage[i], 0, sizeof(ColorScheme));
			List[i] = reinterpret_cast<ColorScheme *>(schemeStorage[i]);
			List[i]->LightConvert = Own.Get();
			List[i]->BaseColor = ColorStruct{0, 0, static_cast<unsigned char>(7 * i + 8)};
		}
		Name(0, alliedName, ColorStruct{0, 255, 255});
		Name(1, sovietName, ColorStruct{0, 0, 255});
		Name(2, darkRedName, ColorStruct{0, 0, 200});
		ColorScheme::Array.Items = List;
		ColorScheme::Array.Count = 32;
		ColorScheme::Array.Capacity = 32;

		SavedMode = SessionClass::Instance.GameMode;
		SavedDialogItem = Platform::DialogItemHandler;
		SavedWindowRect = Platform::WindowRectHandler;
		SavedSendMessage = Platform::SendMessageHandler;
		SavedClientRect = Platform::ClientRectHandler;
		SavedToScreen = Platform::ClientToScreenHandler;
		Platform::ClientToScreenHandler = &ToScreen;
		Platform::DialogItemHandler = &Control;
		Platform::WindowRectHandler = &ControlRect;
		Platform::SendMessageHandler = &Repaint;
		Platform::ClientRectHandler = &ClientRect;

		Screen.someSHP = Bar.Get();
		Screen.field_58 = false;
		Screen.field_60 = true;
		Screen.hWnd = nullptr;
		Screen.field_70 = 0;
		Screen.field_71 = 1;
		Screen.field_74 = 0;
		Screen.field_78 = -1;
		Screen.TotalPlayers = 2;
		Screen.MainProgress = 100.0;
		Screen.PlayerProgresses[0] = 50.0;
		Screen.PlayerProgresses[1] = 100.0;
	}

	~World()
	{
		Pictures(false);
		PCX::LastFound.Surface = nullptr;
		Screen.someSHP = nullptr;
		Screen.LoadManager = nullptr;
		NodeNameType::Array.Clear();
		SessionClass::Instance.GameMode = SavedMode;
		Platform::DialogItemHandler = SavedDialogItem;
		Platform::WindowRectHandler = SavedWindowRect;
		Platform::SendMessageHandler = SavedSendMessage;
		Platform::ClientRectHandler = SavedClientRect;
		Platform::ClientToScreenHandler = SavedToScreen;
		ColorScheme::Array.Items = SavedSchemes;
		ColorScheme::Array.Count = SavedSchemeCount;
		ColorScheme::Array.Capacity = SavedSchemeCapacity;
		ShapeButtonClass::PalettePal = SavedButton;
		DSurface::Hidden = SavedHidden;
		DSurface::Alternate = SavedAlternate;
		DSurface::IsFocused = SavedFocus;
		Drawing::RedShiftLeft = SavedShifts[0];
		Drawing::RedShiftRight = SavedShifts[1];
		Drawing::GreenShiftLeft = SavedShifts[2];
		Drawing::GreenShiftRight = SavedShifts[3];
		Drawing::BlueShiftLeft = SavedShifts[4];
		Drawing::BlueShiftRight = SavedShifts[5];
		BitFont::Instance = SavedFont;
	}

	World(World const &) = delete;
	World & operator=(World const &) = delete;

	void Name(int index, char * id, ColorStruct color)
	{
		List[index]->ID = id;
		List[index]->ShadeCount = 1;
		List[index]->BaseColor = color;
	}

	// The flags found by name (PCX::GetSurface) or not at all.
	void Pictures(bool on)
	{
		PictureDict & dict = PCX::Instance.Pictures;
		if (on) {
			PictureBucket[0] = &Nodes[0];
			dict.Table = PictureBucket;
			dict.TableSize = 1;
			dict.TableBits = 0;
			dict.HashFunction = &HashNothing;
			dict.Count = 3;
		} else {
			dict.Table = nullptr;
			dict.TableSize = 0;
			dict.Count = 0;
			dict.HashFunction = nullptr;
		}
	}

	void Clear()
	{
		HiddenFake.FillWords(0);
		AlternateFake.FillWords(0);
		ShapeSpy::Runs().clear();
	}

	// The pixel a run starts at on `fake`.
	static Point2D PixelOf(FakeDDSurface & fake, ShapeSpy::Run const & run)
	{
		auto const offset = static_cast<int>(static_cast<unsigned char *>(run.Dst) - fake.Memory.data());
		return Point2D{(offset % fake.Pitch) / 2, offset / fake.Pitch};
	}

	// The one run drawn: on Hidden at (x, y), `length` long, by `drawer`
	// through the entry of flags 0x400.
	bool OneRun(FakeDDSurface & fake, int x, int y, int length, ShapeSpy::Palette & drawer)
	{
		std::vector<ShapeSpy::Run> const & runs = ShapeSpy::Runs();
		if (runs.size() != 1) {
			return false;
		}
		Point2D const at = PixelOf(fake, runs[0]);
		return at.X == x && at.Y == y && runs[0].Length == length && runs[0].Owner == &drawer
			&& runs[0].Entry == drawer.EntryFor(0x400);
	}

	static int Count(FakeDDSurface & fake, Word color, int x0, int y0, int x1, int y1)
	{
		int n = 0;
		for (int y = y0; y < y1; ++y) {
			for (int x = x0; x < x1; ++x) {
				n += fake.Word(x, y) == color;
			}
		}
		return n;
	}

	int Count(Word color) { return Count(HiddenFake, color, 0, 0, HiddenFake.Width, HiddenFake.Height); }

	// The outline of {x, y, w, h} in `color` on `fake`: the four corners
	// set, the pixel inside not.
	static bool Outline(FakeDDSurface & fake, int x, int y, int w, int h, Word color)
	{
		return fake.Word(x, y) == color && fake.Word(x + w - 1, y) == color && fake.Word(x, y + h - 1) == color
			&& fake.Word(x + w - 1, y + h - 1) == color && fake.Word(x + 1, y + 1) != color;
	}

	BitFont Font;
	BitFont * SavedFont = nullptr;
	int Text = 0;
	int SavedShifts[6] = {};
	bool SavedFocus = false;
	FakeDDSurface HiddenFake{96, 48};
	DSurface Hidden{&HiddenFake};
	FakeDDSurface AlternateFake{64, 32};
	DSurface Alternate{&AlternateFake};
	Surface * SavedHidden = nullptr;
	Surface * SavedAlternate = nullptr;
	ShapeSpy::Sprite Bar{20, 10, 1, 10};
	ShapeSpy::Palette Own;
	ShapeSpy::Palette Field74;
	ShapeSpy::Palette Button;
	ConvertClass * SavedButton = nullptr;
	Word UsaPixels[12] = {};
	Word JapanPixels[12] = {};
	Word ObserverPixels[12] = {};
	BSurface Usa{4, 3, 2, UsaPixels};
	BSurface JapanFlag{4, 3, 2, JapanPixels};
	BSurface ObserverFlag{4, 3, 2, ObserverPixels};
	PictureDict::Node Nodes[3];
	ColorScheme * List[32] = {};
	ColorScheme ** SavedSchemes = nullptr;
	int SavedSchemeCount = 0;
	int SavedSchemeCapacity = 0;
	int SavedMode = 0;
	void * (*SavedDialogItem)(void *, int) = nullptr;
	int (*SavedWindowRect)(void *, LTRBStruct *) = nullptr;
	std::intptr_t (*SavedSendMessage)(void *, unsigned, std::uintptr_t, std::intptr_t) = nullptr;
	int (*SavedClientRect)(void *, LTRBStruct *) = nullptr;
	int (*SavedToScreen)(void *, Point2D *) = nullptr;
	ProgressScreenClass Screen;
};

void TestSizes(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	int width = -1;
	int height = -1;
	// The frame (10 x 1) plus 6 each way.
	screen.GetFrameSize(&width, &height);
	Check("frame size", width == 16 && height == 7);
	// Side 0's flag; none loaded: 0, 0.
	w.Pictures(false);
	screen.GetIconSize(&width, &height);
	Check("icon size: none", width == 0 && height == 0);
	w.Pictures(true);
	screen.GetIconSize(&width, &height);
	Check("icon size: usai.pcx", width == 4 && height == 3);
	ProgressScreenClass::GetTextSize(&width, &height);
	Check("text size: fifteen W, the line", width == w.Text && height == 4 && w.Text >= 15 * 7);

	// A row: text + flag + frame + 0x24 across; the tallest of the flag,
	// the frame plus 6 and the line, plus 4, down.
	screen.GetRowSize(&width, &height, 1, false);
	Check("row: no flag", width == w.Text + 10 + 0x24 && height == 11);
	screen.GetRowSize(&width, &height, 1, true);
	Check("row: the flag", width == w.Text + 4 + 10 + 0x24 && height == 11);
	screen.GetRowSize(&width, &height, 3, true);
	Check("row: three rows", width == w.Text + 4 + 10 + 0x24 && height == 33);
	screen.GetRowSize(&width, &height, 0, true);
	Check("row: none counts as one", height == 11);
	w.Pictures(false);
	screen.GetRowSize(&width, &height, 1, true);
	Check("row: a flag wanted, none loaded", width == w.Text + 10 + 0x24 && height == 11);
	w.Font.LineHeight = 30;
	screen.GetRowSize(&width, &height, 2, false);
	Check("row: a tall font", height == 2 * 34);
	w.Font.LineHeight = 4;
}

void TestBar(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	ColorScheme * const red = w.List[0];

	// The outline {5, 6, 16, 7} in the scheme's colour (the perimeter: 42
	// pixels), the frame drawn 3 in from the corner, cut to half its width,
	// through the scheme's drawer.
	w.Clear();
	screen.field_71 = 1;
	screen.field_74 = 0;
	screen.DrawBar(5, 6, 0.5, &w.Hidden, red);
	Check("bar: the outline", World::Outline(w.HiddenFake, 5, 6, 16, 7, Red) && w.Count(Red) == 42);
	Check("bar: half the frame", w.OneRun(w.HiddenFake, 8, 9, 5, w.Own));

	// field_74's drawer instead; a quarter chops to 2.
	w.Clear();
	screen.field_74 = reinterpret_cast<std::intptr_t>(w.Field74.Get());
	screen.DrawBar(5, 6, 0.25, &w.Hidden, red);
	Check("bar: field_74's drawer, 2.5 chopped", w.OneRun(w.HiddenFake, 8, 9, 2, w.Field74));
	screen.field_74 = 0;

	// No scheme: "DarkRed"'s colour, ShapeButtonClass::PalettePal's drawer.
	w.Clear();
	screen.DrawBar(0, 0, 1.0, &w.Hidden, nullptr);
	Check("bar: no scheme, DarkRed", World::Outline(w.HiddenFake, 0, 0, 16, 7, DarkRed) && w.Count(DarkRed) == 42);
	Check("bar: no scheme, the button palette", w.OneRun(w.HiddenFake, 3, 3, 10, w.Button));
	// No "DarkRed" either: no outline (FIX ProgressBarNoScheme; the default
	// build reads the colour through the null scheme), the bar drawn.
	if constexpr (Fixes::Enabled) {
		w.List[2]->ID = nullptr;
		w.Clear();
		screen.DrawBar(0, 0, 1.0, &w.Hidden, nullptr);
		Check("bar: no DarkRed, no outline", w.Count(DarkRed) == 0 && w.OneRun(w.HiddenFake, 3, 3, 10, w.Button));
		w.List[2]->ID = darkRedName;
	}

	// Without field_71 no outline; a share of 0 draws no frame.
	w.Clear();
	screen.field_71 = 0;
	screen.DrawBar(5, 6, 0.5, &w.Hidden, red);
	Check("bar: no outline without field_71", w.Count(Red) == 0 && w.OneRun(w.HiddenFake, 8, 9, 5, w.Own));
	screen.field_71 = 1;
	w.Clear();
	screen.DrawBar(5, 6, 0.0, &w.Hidden, red);
	Check("bar: nothing done, no frame", w.Count(Red) == 42 && ShapeSpy::Runs().empty());
}

void TestName(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	// Two W at (10, 20) in red: 32 pixels, the second from x 18.
	w.Clear();
	screen.DrawName(10, 20, u"WW", w.List[0], -1);
	Check("name: drawn", w.Count(Red) == 32 && w.HiddenFake.Word(10, 20) == Red && w.HiddenFake.Word(18, 20) == Red
		&& w.HiddenFake.Word(10, 21) == Red && w.HiddenFake.Word(11, 21) == 0);
	// Cut to x + 8: the font still draws the column at the edge (x 18),
	// the first of the second W (3 pixels), in white.
	w.Clear();
	screen.DrawName(10, 20, u"WW", w.List[1], 8);
	Check("name: cut to the width", w.Count(White) == 19 && w.HiddenFake.Word(18, 20) == White
		&& w.HiddenFake.Word(19, 20) == 0);
}

void TestPlayer(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	ColorScheme * const red = w.List[0];
	NodeNameType nodes[2] = {};
	nodes[0].Country = 0;
	nodes[1].Country = 1;
	NodeNameType::Array.AddItem(&nodes[0]);
	NodeNameType::Array.AddItem(&nodes[1]);
	SessionClass::Instance.GameMode = 1;
	w.Pictures(true);
	screen.field_71 = 1;
	screen.field_78 = -1;
	Point2D const origin{2, 1};

	// Player 1 with the flag: rows of 11, its own at y 12. The bar at
	// (7, 14) (the frame's 7 centred), the whole of it (100 of 100); the
	// flag (japi.pcx, country 1) at (2 + 10 + 0x15, (11 - 3) / 2 + 12) =
	// (33, 16) with its magenta pixel left out; the name after the flag at
	// (33 + 4 + 10, (11 - 4) / 2 + 12) = (47, 15), cut at the row's end.
	w.Clear();
	screen.DrawPlayer(red, u"W", &origin, 1, true);
	Check("player: the bar's outline", World::Outline(w.HiddenFake, 7, 14, 16, 7, Red));
	Check("player: the whole bar", w.OneRun(w.HiddenFake, 10, 17, 10, w.Own));
	Check("player: the flag", w.HiddenFake.Word(33, 16) == Japan && w.HiddenFake.Word(36, 18) == Japan
		&& w.HiddenFake.Word(34, 17) == 0 && w.HiddenFake.Word(37, 16) == 0
		&& World::Count(w.HiddenFake, Japan, 0, 0, 96, 48) == 11);
	Check("player: the name", w.HiddenFake.Word(47, 15) == Red
		&& World::Count(w.HiddenFake, Red, 40, 0, 96, 48) == 16);

	// An observer in a LAN game: the observer's flag.
	SessionClass::Instance.GameMode = 3;
	nodes[1].SpectatorFlag = 0xFFFFFFFFu;
	w.Clear();
	screen.DrawPlayer(red, u"W", &origin, 1, true);
	Check("player: an observer's flag", w.HiddenFake.Word(33, 16) == Observer && w.HiddenFake.Word(34, 17) == 0);
	// The same in a skirmish: the country's.
	SessionClass::Instance.GameMode = 1;
	w.Clear();
	screen.DrawPlayer(red, u"W", &origin, 1, true);
	Check("player: a skirmish observer, the country's flag", w.HiddenFake.Word(33, 16) == Japan);
	nodes[1].SpectatorFlag = 0;
	// No flag loaded: side 0's flag measures 0, the name 10 past the
	// flag's place, at (43, 15).
	w.Pictures(false);
	w.Clear();
	screen.DrawPlayer(red, u"W", &origin, 1, true);
	Check("player: no flag loaded, the name after the gap", w.HiddenFake.Word(43, 15) == Red
		&& World::Count(w.HiddenFake, Japan, 0, 0, 96, 48) == 0);
	w.Pictures(true);

	// Player 0 without the flag: half the bar at (10, 6); the name at
	// (33, 4).
	w.Clear();
	screen.DrawPlayer(red, u"W", &origin, 0, false);
	Check("player 0: half the bar", w.OneRun(w.HiddenFake, 10, 6, 5, w.Own));
	Check("player 0: no flag, the name", World::Count(w.HiddenFake, Japan, 0, 0, 96, 48) == 0
		&& World::Count(w.HiddenFake, America, 0, 0, 96, 48) == 0 && w.HiddenFake.Word(33, 4) == Red
		&& World::Count(w.HiddenFake, Red, 30, 0, 96, 48) == 16);
	// field_78 replaces the row's width: 12 leaves the name a width of
	// 2 - 33 - 3 + 12 = -22, so it is cut away.
	screen.field_78 = 12;
	w.Clear();
	screen.DrawPlayer(red, u"W", &origin, 0, false);
	Check("player 0: field_78's width", World::Count(w.HiddenFake, Red, 30, 0, 96, 48) == 0);
	screen.field_78 = -1;

	// A player past TotalPlayers: the share is the whole itself (100), the
	// frame drawn whole.
	w.Clear();
	screen.TotalPlayers = 1;
	screen.DrawPlayer(red, u"W", &origin, 1, false);
	Check("player past the count: the whole", w.OneRun(w.HiddenFake, 10, 17, 10, w.Own));
	screen.TotalPlayers = 2;
	NodeNameType::Array.Clear();
}

void TestDraw(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	NodeNameType nodes[2] = {};
	nodes[0].Name[0] = u'W';
	nodes[0].Color = 2;
	nodes[0].InitialColor = -1;
	nodes[1].Name[0] = u'W';
	nodes[1].Name[1] = u'W';
	nodes[1].Color = 3;
	nodes[1].InitialColor = -1;
	NodeNameType::Array.AddItem(&nodes[0]);
	NodeNameType::Array.AddItem(&nodes[1]);
	w.Pictures(true);
	screen.field_68 = 2;
	screen.field_6C = 1;
	screen.field_70 = 0;
	screen.field_71 = 1;
	screen.PlayerSide = 0;
	screen.PlayerStartSpot = nullptr;
	clientRects = 0;
	toScreens = 0;

	// Not running, or no shape: nothing.
	w.Clear();
	screen.field_60 = false;
	screen.Draw(-1, -1);
	screen.field_60 = true;
	screen.someSHP = nullptr;
	screen.Draw(-1, -1);
	screen.someSHP = w.Bar.Get();
	Check("draw: not running, no shape", w.Count(Red) == 0 && ShapeSpy::Runs().empty() && Shown() == 0);

	// In a window: the first player's bar (50 of 100) at control 0x639's
	// corner (30, 20) on Alternate, without a scheme (DarkRed, the button
	// palette); nothing shown.
	screen.hWnd = &screenWindow;
	screen.Draw(-1, -1);
	Check("draw: in a window", World::Outline(w.AlternateFake, 30, 20, 16, 7, DarkRed)
		&& w.OneRun(w.AlternateFake, 33, 23, 5, w.Button) && w.Count(DarkRed) == 0 && Shown() == 0);
	// No players: the share is the whole (100), the frame drawn whole.
	w.Clear();
	screen.TotalPlayers = 0;
	screen.Draw(-1, -1);
	Check("draw: in a window, no players", w.OneRun(w.AlternateFake, 33, 23, 10, w.Button));
	screen.hWnd = nullptr;

	// One player in a campaign: at (field_68, field_6C) = (2, 1), the
	// Allied scheme for side 0, no name; then shown.
	w.Clear();
	SessionClass::Instance.GameMode = 0;
	screen.TotalPlayers = 1;
	screen.Draw(-1, -1);
	Check("draw: a campaign, side 0", World::Outline(w.HiddenFake, 7, 3, 16, 7, Red) && w.Count(Red) == 42
		&& w.OneRun(w.HiddenFake, 10, 6, 5, w.Own) && Shown() == 1);
	// Side 1, a name, a place given: (4, 5).
	WideChar const startName[] = u"W";
	screen.PlayerStartSpot = const_cast<WideChar *>(startName);
	screen.PlayerSide = 1;
	w.Clear();
	screen.Draw(4, 5);
	Check("draw: a campaign, side 1, the name", World::Outline(w.HiddenFake, 9, 7, 16, 7, White)
		&& w.HiddenFake.Word(4 + 31, 5 + 3) == White && w.Count(White) == 42 + 16 && Shown() == 2);

	// One player in a skirmish: the start spot's name, the node's scheme.
	ColorScheme * const first = w.List[PlayerColorToColorScheme(2)];
	ColorScheme * const second = w.List[PlayerColorToColorScheme(3)];
	Word const firstColor = static_cast<Word>(Drawing::RGB_To_Int(first->BaseColor.B, first->BaseColor.B, first->BaseColor.B));
	Word const secondColor = static_cast<Word>(Drawing::RGB_To_Int(second->BaseColor.B, second->BaseColor.B, second->BaseColor.B));
	Check("draw: two distinct player colours", firstColor != secondColor && firstColor != 0 && secondColor != 0
		&& first->ID == nullptr && second->ID == nullptr);
	SessionClass::Instance.GameMode = 1;
	w.Clear();
	screen.Draw(-1, -1);
	Check("draw: a skirmish, the start spot's name", World::Outline(w.HiddenFake, 7, 3, 16, 7, firstColor)
		&& w.HiddenFake.Word(33, 4) == firstColor && World::Count(w.HiddenFake, firstColor, 30, 0, 96, 48) == 16);
	// Without one: the first node's name (one W as well).
	screen.PlayerStartSpot = nullptr;
	w.Clear();
	screen.Draw(-1, -1);
	Check("draw: a skirmish, the node's name", w.HiddenFake.Word(33, 4) == firstColor
		&& World::Count(w.HiddenFake, firstColor, 30, 0, 96, 48) == 16 && Shown() == 4);

	// Two players: a row each (11 high), each node's name and colours.
	screen.TotalPlayers = 2;
	w.Clear();
	screen.Draw(-1, -1);
	Check("draw: two rows", World::Outline(w.HiddenFake, 7, 3, 16, 7, firstColor)
		&& World::Outline(w.HiddenFake, 7, 14, 16, 7, secondColor) && ShapeSpy::Runs().size() == 2
		&& World::Count(w.HiddenFake, firstColor, 30, 0, 96, 12) == 16
		&& World::Count(w.HiddenFake, secondColor, 30, 12, 96, 24) == 32 && Shown() == 5);
	NodeNameType::Array.Clear();
	SessionClass::Instance.GameMode = 0;
	screen.PlayerSide = 0;
}

void TestProgress(World & w)
{
	ProgressScreenClass & screen = w.Screen;
	screen.MainProgress = 200.0;
	screen.TotalPlayers = 2;
	screen.PlayerProgresses[0] = 0.0;
	screen.PlayerProgresses[1] = 0.0;
	screen.field_60 = false;
	screen.hWnd = nullptr;
	screen.LoadManager = nullptr;
	clientRects = 0;
	toScreens = 0;
	repaints = 0;

	// 30 per cent of 200 (200 x 0.01 chops to 2 exactly): 60. Not running:
	// nothing drawn.
	w.Clear();
	screen.SetPlayerProgress(1, 30.0, -1, -1);
	Check("progress: 30 per cent", screen.PlayerProgresses[1] == 60.0 && w.Count(Red) == 0 && Shown() == 0);
	// Past the whole: the whole.
	screen.SetPlayerProgress(1, 150.0, -1, -1);
	Check("progress: kept at the whole", screen.PlayerProgresses[1] == 200.0);

	// In a window: WM_PAINT when it changed, nothing when not.
	screen.hWnd = &screenWindow;
	screen.SetPlayerProgress(0, 10.0, -1, -1);
	Check("progress: the window repainted", screen.PlayerProgresses[0] == 20.0 && repaints == 1);
	screen.SetPlayerProgress(0, 10.0, -1, -1);
	Check("progress: unchanged, no repaint", repaints == 1);

	// The load manager told (slot 0, 0x11AE: its progress surface copied
	// onto Hidden) while the display runs.
	{
		CopyProbe probe;
		BSurface progressSurface(2, 2);
		LoadProgressManager manager;
		manager.ProgressSurface = &progressSurface;
		DSurface::Hidden = &probe;
		screen.LoadManager = &manager;
		screen.field_60 = true;
		screen.someSHP = nullptr;
		screen.SetPlayerProgress(0, 20.0, -1, -1);
		Check("progress: the manager told", probe.Copies == 1 && probe.Source == &progressSurface && repaints == 2);
		screen.field_60 = false;
		screen.SetPlayerProgress(0, 30.0, -1, -1);
		Check("progress: not running, not told", probe.Copies == 1 && repaints == 3);
		screen.field_60 = true;
		screen.SetPlayerProgress(0, 30.0, -1, -1);
		Check("progress: unchanged, not told", probe.Copies == 1 && repaints == 3);
		manager.ProgressSurface = nullptr;
		screen.LoadManager = nullptr;
		screen.someSHP = w.Bar.Get();
		DSurface::Hidden = &w.Hidden;
	}

	// No window: drawn at the place given. One player in a campaign, half
	// of 200 done (50 per cent): the bar half drawn at (4 + 5, 5 + 2).
	screen.hWnd = nullptr;
	screen.field_60 = true;
	screen.TotalPlayers = 1;
	SessionClass::Instance.GameMode = 0;
	screen.PlayerSide = 0;
	screen.PlayerStartSpot = nullptr;
	w.Clear();
	screen.SetPlayerProgress(0, 50.0, 4, 5);
	Check("progress: drawn", screen.PlayerProgresses[0] == 100.0 && World::Outline(w.HiddenFake, 9, 7, 16, 7, Red)
		&& w.OneRun(w.HiddenFake, 12, 10, 5, w.Own) && Shown() == 1 && repaints == 3);
	screen.MainProgress = 100.0;
	screen.TotalPlayers = 2;
	screen.PlayerProgresses[0] = 50.0;
	screen.PlayerProgresses[1] = 100.0;
}

void TestBlit()
{
	// The source's whole copied with its corner at the rectangle's (its
	// size not read), the key pixel left; both unlocked again.
	Word sourcePixels[6] = {1, 2, 3, 4, 0x7777, 6};
	BSurface source(3, 2, 2, sourcePixels);
	Word destPixels[24] = {};
	BSurface dest(6, 4, 2, destPixels);
	RectangleStruct const place{2, 1, 99, 99};
	Check("blit: true", PCX::Instance.BlitToSurface(&place, &dest, &source, 0x7777));
	Check("blit: copied", destPixels[1 * 6 + 2] == 1 && destPixels[1 * 6 + 3] == 2 && destPixels[1 * 6 + 4] == 3
		&& destPixels[2 * 6 + 2] == 4 && destPixels[2 * 6 + 3] == 0 && destPixels[2 * 6 + 4] == 6);
	int set = 0;
	for (Word pixel : destPixels) {
		set += pixel != 0;
	}
	Check("blit: nothing else", set == 5 && dest.LockLevel == 0 && source.LockLevel == 0);
	// Partly outside: only the pixels inside written (FIX PCXBlitBound; the
	// default build writes past the surface).
	if constexpr (Fixes::Enabled) {
		Word cornerPixels[24] = {};
		BSurface corner(6, 4, 2, cornerPixels);
		RectangleStruct const late{4, 3, 0, 0};
		PCX::Instance.BlitToSurface(&late, &corner, &source, 0x7777);
		set = 0;
		for (Word pixel : cornerPixels) {
			set += pixel != 0;
		}
		Check("blit: cut at the edge", set == 2 && cornerPixels[3 * 6 + 4] == 1 && cornerPixels[3 * 6 + 5] == 2);
	}
	// A lock failing: false; the destination unlocked when only the
	// source's fails.
	NoLock broken;
	Check("blit: the destination's lock fails", !PCX::Instance.BlitToSurface(&place, &broken, &source, 0)
		&& source.LockLevel == 0);
	Check("blit: the source's lock fails", !PCX::Instance.BlitToSurface(&place, &dest, &broken, 0)
		&& dest.LockLevel == 0 && broken.Locks == 2);
}

} // namespace

int main()
{
	{
		World world;
		TestSizes(world);
		TestBar(world);
		TestName(world);
		TestPlayer(world);
		TestDraw(world);
		TestProgress(world);
	}
	TestBlit();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17u_progress: all passed\n");
	return 0;
}
