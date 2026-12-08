// Wave 26, batch B01 (second run): the owner-drawn dialogs' window release
// (0x610360, 0x610570), the tooltip's constructor, show and hide (0x6107E0,
// 0x610810, 0x610BF0), the colour conversions (0x620810, 0x620870), the
// green frame (0x620CD0), the bits border (0x621D30, its blit a seam), the
// dialog move (0x623170), the element's list node and narrow text
// (0x623420, 0x6235B0), BytePalette's copy, comparison and adjustments
// (0x626070 .. 0x6261B0) and the scheme table's bucket constructor
// (0x628740). Expected values by hand from the disassembly; the rand
// sequence is MSVC's for the seed 1 (41, 18467, 6334, ...).
// VERIFIES 0x610360
// VERIFIES 0x610570
// VERIFIES 0x6107E0
// VERIFIES 0x610810
// VERIFIES 0x610BF0
// VERIFIES 0x620810
// VERIFIES 0x620870
// VERIFIES 0x620CD0
// VERIFIES 0x621D30
// VERIFIES 0x623170
// VERIFIES 0x623420
// VERIFIES 0x6235B0
// VERIFIES 0x626070
// VERIFIES 0x6260A0
// VERIFIES 0x6260F0
// VERIFIES 0x626170
// VERIFIES 0x6261B0
// VERIFIES 0x628740
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/crtrand.h"
#include "runtime/hashstring.h"
#include "runtime/hashtable.h"
#include "runtime/pending.h"
#include "runtime/vectorclass.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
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

std::vector<std::string> Log;

std::string Box(RectangleStruct const * r)
{
	return std::to_string(r->X) + "," + std::to_string(r->Y) + "," + std::to_string(r->Width) + ","
		+ std::to_string(r->Height);
}

// A surface that logs its copies, lines and deletion; it cannot be locked.
struct LogSurface : Surface
{
	std::string Name;
	explicit LogSurface(char const * name) : Surface(640, 480), Name(name) {}
	~LogSurface() override { Log.push_back("delete " + Name); }
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool a, bool b) override
	{
		auto const * const named = dynamic_cast<LogSurface *>(source);
		Log.push_back("copy " + Name + " " + Box(to) + " from " + (named != nullptr ? named->Name : "other") + " "
			+ Box(from) + " " + std::to_string(a) + std::to_string(b));
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		char text[64];
		std::snprintf(text, sizeof text, "line %d,%d %d,%d %X", start->X, start->Y, end->X, end->Y, color);
		Log.push_back(text);
		return true;
	}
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

// ---- 0x610360, 0x610570

char Windows[5];
void * Win(int i)
{
	return &Windows[i];
}
void * UserData = nullptr;
std::vector<std::string> WindowCalls;

int Name(void * window)
{
	return static_cast<int>(static_cast<char *>(window) - Windows);
}

void TestRelease()
{
	using namespace OwnerDraw;
	OwnerDrawDialogElement const blank;
	for (int i = 0; i < 4; ++i) {
		DialogProcs.Insert(Win(i), 0x1000u + i);
		SubclassProcs.Insert(Win(i), 0x2000u + i);
		Dialogs.Insert(Win(i), blank);
	}
	UserData = ::operator new(16);
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		WindowCalls.push_back("enum " + std::to_string(Name(parent)) + " " + std::to_string(param));
		// Windows 1 and 2 are the dialog's children.
		for (int i = 1; i <= 2; ++i) {
			if (proc(Win(i), param) == 0) {
				break;
			}
		}
		return 1;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		WindowCalls.push_back("get " + std::to_string(Name(window)) + " " + std::to_string(index));
		return window == Win(1) ? reinterpret_cast<std::intptr_t>(UserData) : 0;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		WindowCalls.push_back("set " + std::to_string(Name(window)) + " " + std::to_string(index) + " "
			+ std::to_string(value));
		return 0;
	};
	int const answer = ReleaseWindow(Win(0));
	std::vector<std::string> const expected{
		"enum 0 0", "get 1 -21", "set 1 -21 0", "get 2 -21", "set 2 -21 0", "get 0 -21", "set 0 -21 0",
	};
	Check("release: 1", answer == 1);
	Check("release: the children first, then the dialog", WindowCalls == expected);
	bool gone = true;
	for (int i = 0; i <= 2; ++i) {
		gone = gone && DialogProcs.Find(Win(i)) == nullptr && SubclassProcs.Find(Win(i)) == nullptr
			&& Dialogs.Find(Win(i)) == nullptr;
	}
	Check("release: the three windows out of the three tables", gone);
	Check("release: another window kept", DialogProcs.Find(Win(3)) != nullptr && *DialogProcs.Find(Win(3)) == 0x1003u
		&& SubclassProcs.Find(Win(3)) != nullptr && Dialogs.Find(Win(3)) != nullptr);

	// The callback alone: 1, whatever the parameter; a window in no table.
	WindowCalls.clear();
	Check("child proc: 1", ReleaseChildWindowProc(Win(3), 0x1234) == 1 && DialogProcs.Find(Win(3)) == nullptr
		&& SubclassProcs.Find(Win(3)) == nullptr && Dialogs.Find(Win(3)) == nullptr);
	Check("child proc: not there: 1 still", ReleaseChildWindowProc(Win(4), 0) == 1
		&& WindowCalls == std::vector<std::string>{"get 3 -21", "set 3 -21 0", "get 4 -21", "set 4 -21 0"});
	Platform::EnumChildWindowsHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::SetWindowLongHandler = nullptr;
}

// ---- 0x6107E0, 0x610810, 0x610BF0

void TestTooltip()
{
	using namespace OwnerDraw;
	TooltipBlitStateStruct probe;
	std::memset(static_cast<void *>(&probe), 0xAB, sizeof probe);
	TooltipBlitStateStruct * const self = probe.Init();
	Check("init: this", self == &probe);
	Check("init: zeroed", probe.Rect.X == 0 && probe.Rect.Y == 0 && probe.Rect.Width == 0 && probe.Rect.Height == 0
		&& probe.BackingSurface == nullptr && probe.Text[0] == 0 && probe.Active == 0 && probe.BackgroundRestored == 0
		&& probe.OwnerHwnd == nullptr);
	Check("init: the rest of the text kept", probe.Text[1] == static_cast<WideChar>(0xABAB)
		&& probe.Text[0x7F] == static_cast<WideChar>(0xABAB));

	LogSurface primary("primary");
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	TooltipBlitStateStruct & state = TooltipBlitState;
	state = TooltipBlitStateStruct{};

	// Hide: none up.
	Log.clear();
	Check("hide: none up: false", !HideTooltip() && Log.empty());
	// Up, not restored, a background: copied back and deleted.
	state.Rect = RectangleStruct{4, 5, 6, 7};
	state.BackingSurface = new LogSurface("backing");
	state.Active = 1;
	state.BackgroundRestored = 0;
	Check("hide: restored and freed", HideTooltip()
		&& Log == std::vector<std::string>{"copy primary 4,5,6,7 from backing 0,0,6,7 01", "delete backing"}
		&& state.BackingSurface == nullptr && state.Active == 0 && state.BackgroundRestored == 0);
	// Up, restored already: only freed.
	Log.clear();
	state.BackingSurface = new LogSurface("backing");
	state.Active = 1;
	state.BackgroundRestored = 1;
	Check("hide: restored already: freed", HideTooltip() && Log == std::vector<std::string>{"delete backing"}
		&& state.BackingSurface == nullptr && state.Active == 0 && state.BackgroundRestored == 0);
	// Up, not restored, no background: cleared, nothing copied.
	Log.clear();
	state.Active = 1;
	state.BackgroundRestored = 0;
	Check("hide: no background: cleared", HideTooltip() && Log.empty() && state.Active == 0);

	// Show over one that is up: the old one taken down, the new one kept
	// and drawn (a captured background: a new surface).
	Log.clear();
	state.Rect = RectangleStruct{1, 2, 3, 4};
	state.BackingSurface = new LogSurface("old");
	state.Active = 1;
	state.BackgroundRestored = 0;
	RectangleStruct const at{20, 30, 40, 12};
	char owner = 0;
	int const before = static_cast<int>(std::time(nullptr));
	ShowTooltip(&at, reinterpret_cast<WideChar const *>(u"Hello"), &owner);
	int const after = static_cast<int>(std::time(nullptr));
	Check("show: the old one restored and freed", Log.size() >= 2 && Log[0] == "copy primary 1,2,3,4 from old 0,0,3,4 01"
		&& Log[1] == "delete old");
	Check("show: the time", TooltipShownTime >= before && TooltipShownTime <= after);
	Check("show: the text given", std::u16string(reinterpret_cast<char16_t const *>(state.Text)) == u"Hello");
	Check("show: kept", state.Rect.X == 20 && state.Rect.Y == 30 && state.Rect.Width == 40 && state.Rect.Height == 12
		&& state.Active == 1 && state.OwnerHwnd == &owner && state.BackgroundRestored == 0
		&& state.BackingSurface != nullptr);
	// No text: the string table's (no table here: its fatal text).
	ShowTooltip(&at, nullptr, nullptr);
	Check("show: no text: the label's",
		std::u16string(reinterpret_cast<char16_t const *>(state.Text))
			== u"***FATAL*** String Manager failed to initilaized properly"
		&& state.OwnerHwnd == nullptr && state.Active == 1);
	HideTooltip();
	state = TooltipBlitStateStruct{};
	DSurface::Primary = savedPrimary;
}

// ---- 0x620810, 0x620870

void TestColors()
{
	Set565();
	Check("to pixel: -1", OwnerDraw::ColorRefToPixel(0xFFFFFFFFu) == 0xFFFFFFFFu);
	Check("to pixel: 565", OwnerDraw::ColorRefToPixel(0x00FF8040u) == 0x441Fu);
	Check("to COLORREF: white", OwnerDraw::PixelToColorRef(0xFFFF) == 0x02F8FCF8u);
	Check("to COLORREF: mid", OwnerDraw::PixelToColorRef(0x8410) == 0x02808080u);
	Drawing::RedShiftLeft = 16; // the 16-bit shift by 16: nothing left
	Drawing::BlueShiftRight = 8; // the 8-bit shift by 8: nothing left
	Check("to COLORREF: counts past the width", OwnerDraw::PixelToColorRef(0xFFFF) == 0x0200FC00u);
	Set565();
}

// ---- 0x620CD0

void TestGreenFrame()
{
	Set565();
	LogSurface surface("s");
	RectangleStruct const rect{10, 20, 5, 4};
	Log.clear();
	OwnerDraw::DrawGreenFrame(&surface, &rect, 2);
	std::vector<std::string> const expected{
		"line 7,17 16,17 27CE", "line 7,26 17,26 13C7", "line 7,18 7,26 1DCA", "line 17,17 17,25 1CC8",
		"line 8,18 15,18 27CE", "line 8,25 16,25 13C7", "line 8,19 8,25 1DCA", "line 16,18 16,24 1CC8",
	};
	Check("green frame: two rings", Log == expected);
	Log.clear();
	OwnerDraw::DrawGreenFrame(&surface, &rect, 0);
	Check("green frame: none for 0", Log.empty());
}

// ---- 0x621D30

// The border's pieces drawn by the converted PCX::BlitMasked (0x6BA690,
// w26c18): bits_i.pcx 80 x 12, 8-bit, columns 10k .. 10k + 9 of colour
// k + 1; bits_a.pcx 80 x 12, every mask byte 255. Each tile {x, y, 10,
// 12} then shows its column's colour (the palette as Warm_Palette left
// it, packed 5-6-5) blended at 255: per channel (c * 255) >> 8 kept to the
// mask (blue not), a small model of the blend.
unsigned short Blend255(unsigned short color)
{
	unsigned const r = ((0xF800u & color) * 255 >> 8) & 0xF800u;
	unsigned const g = ((0x07E0u & color) * 255 >> 8) & 0x07E0u;
	unsigned const b = (0x001Fu & color) * 255 >> 8;
	return static_cast<unsigned short>(r | g | b);
}

unsigned short Packed565(ColorStruct const & c)
{
	return static_cast<unsigned short>(((c.R >> 3) << 11) | ((c.G >> 2) << 5) | (c.B >> 3));
}

void TestBitsBorder()
{
	Set565();
	unsigned short const savedRed = OwnerDraw::ColorShiftRed;
	unsigned short const savedGreen = OwnerDraw::ColorShiftGreen;
	unsigned short const savedBlue = OwnerDraw::ColorShiftBlue;
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;
	BSurface picture(80, 12, 1, nullptr);
	BSurface mask(80, 12, 1, nullptr);
	unsigned char * const pixels = static_cast<unsigned char *>(picture.Lock(0, 0));
	unsigned char * const weights = static_cast<unsigned char *>(mask.Lock(0, 0));
	for (int y = 0; y < 12; ++y) {
		for (int x = 0; x < 80; ++x) {
			pixels[y * 80 + x] = static_cast<unsigned char>(x / 10 + 1);
			weights[y * 80 + x] = 255;
		}
	}
	picture.Unlock();
	mask.Unlock();
	PCX::Entry image;
	image.Surface = &picture;
	for (int k = 0; k < 9; ++k) {
		image.Palette[k] = ColorStruct{static_cast<unsigned char>(40 + 20 * k), static_cast<unsigned char>(200 - 20 * k),
			static_cast<unsigned char>(16 * k)};
	}
	PCX::Entry alpha;
	alpha.Surface = &mask;
	PCX::Instance.Pictures.Insert(Wstring("bits_i.pcx"), image);
	PCX::Instance.Pictures.Insert(Wstring("bits_a.pcx"), alpha);
	BytePalette warm = image.Palette;
	PCX::Warm_Palette(warm);

	CRT_srand(1);
	BSurface surface(200, 100);
	surface.Fill(0);
	RectangleStruct const rect{100, 50, 75, 40};
	OwnerDraw::DrawBitsBorder(&rect, &surface);
	// rand % 8 for 41, 18467, 6334, 26500, 19169, 15724, 11478, 29358,
	// 26962, 24464, 5705, 28145, 23281, 16827: 1 3 6 4 1 4 6 6 2 0 1 1 1 3;
	// seven pairs at x 100 .. 150 and 170 (a gap after the sixth), y 51
	// and 74.
	int const columns[14] = {1, 3, 6, 4, 1, 4, 6, 6, 2, 0, 1, 1, 1, 3};
	int const xs[7] = {100, 110, 120, 130, 140, 150, 170};
	unsigned short const * const bits = static_cast<unsigned short const *>(surface.Lock(0, 0));
	bool tiles = true;
	for (int pair = 0; pair < 7; ++pair) {
		for (int half = 0; half < 2; ++half) {
			int const y = half == 0 ? 51 : 74;
			unsigned short const expected = Blend255(Packed565(warm[columns[pair * 2 + half] + 1]));
			for (int dy = 0; dy < 12; ++dy) {
				for (int dx = 0; dx < 10; ++dx) {
					tiles = tiles && bits[(y + dy) * 200 + xs[pair] + dx] == expected;
				}
			}
		}
	}
	Check("bits border: fourteen tiles of their columns' colours", tiles);
	bool gap = true;
	for (int dy = 0; dy < 40; ++dy) {
		for (int dx = 0; dx < 10; ++dx) {
			gap = gap && bits[(50 + dy) * 200 + 160 + dx] == 0;
		}
	}
	Check("bits border: the gap after the sixth pair", gap && bits[50 * 200 + 100] == 0 && bits[63 * 200 + 105] == 0
		&& bits[86 * 200 + 105] == 0 && bits[60 * 200 + 180] == 0);
	surface.Unlock();

	PCX::Entry out;
	PCX::Instance.Pictures.Remove(Wstring("bits_i.pcx"), &out);
	PCX::Instance.Pictures.Remove(Wstring("bits_a.pcx"), &out);
	OwnerDraw::ColorShiftRed = savedRed;
	OwnerDraw::ColorShiftGreen = savedGreen;
	OwnerDraw::ColorShiftBlue = savedBlue;
}

// ---- 0x623170

std::vector<std::string> Moves;

void TestMoveDialog()
{
	char game = 0;
	char dialog = 0;
	void * const savedGame = Game::hWnd;
	Game::hWnd = &game;
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	Platform::ClientToScreenHandler = [](void * window, Point2D * point) {
		Moves.push_back("screen " + std::string(window == Game::hWnd ? "game " : "other ") + std::to_string(point->X)
			+ "," + std::to_string(point->Y));
		point->X += 100;
		point->Y += 50;
		return 1;
	};
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{130, 80, 330, 230};
		return 1;
	};
	Platform::MoveWindowHandler = [](void *, int x, int y, int width, int height, int repaint) {
		Moves.push_back("move " + std::to_string(x) + "," + std::to_string(y) + " " + std::to_string(width) + "x"
			+ std::to_string(height) + " " + std::to_string(repaint));
		return 1;
	};
	UI::MoveDialog(&dialog, -1, -1);
	Check("move: kept where it is", Moves == std::vector<std::string>{"screen game 0,0", "screen game 800,600",
		"move 30,30 200x150 0"});
	Moves.clear();
	UI::MoveDialog(&dialog, 5, -1);
	UI::MoveDialog(&dialog, -1, 7);
	Check("move: one coordinate each", Moves.size() == 6 && Moves[2] == "move 5,30 200x150 0"
		&& Moves[5] == "move 30,7 200x150 0");
	Platform::ClientToScreenHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	Platform::MoveWindowHandler = nullptr;
	Drawing::RenderWidth = 0;
	Drawing::RenderHeight = 0;
	Game::hWnd = savedGame;
}

// ---- 0x623420, 0x6235B0

void TestElement()
{
	OwnerDrawDialogElement element;
	element.AddListNode(5);
	OwnerDrawDialogElement::ListNode * const first = element.List;
	Check("node: at the head", first != nullptr && first->Next == nullptr && first->Value == 0
		&& first->Text == reinterpret_cast<WideChar *>(first + 1));
	std::memcpy(first->Text, u"abcde", 12); // the five characters and the NUL fit
	element.AddListNode(0);
	Check("node: the next at the head", element.List != first && element.List->Next == first
		&& element.List->Value == 0);

	element.HasText = 7;
	element.SetTextFromAnsi("Hi\xE9");
	Check("narrow text: widened", element.TextBuffer != nullptr
		&& std::u16string(reinterpret_cast<char16_t const *>(element.TextBuffer)) == u"Hié"
		&& element.HasText == 7);
	element.SetTextFromAnsi("");
	Check("narrow text: empty: none", element.TextBuffer == nullptr);
	element.SetTextFromAnsi("x");
	element.SetTextFromAnsi(nullptr);
	Check("narrow text: null: none", element.TextBuffer == nullptr);
}

// ---- 0x626070 .. 0x6261B0

void TestPalette()
{
	BytePalette a;
	for (int i = 0; i < 256; ++i) {
		a[i] = ColorStruct{static_cast<unsigned char>(i), static_cast<unsigned char>(255 - i), 7};
	}
	BytePalette const b(a);
	Check("copy: the bytes", std::memcmp(&a, &b, sizeof a) == 0);
	Check("equal: itself", a == a);
	Check("equal: a copy", a == b);
	BytePalette c(a);
	c[255].B = 8;
	Check("equal: the last byte differs", !(a == c));

	BytePalette d;
	d[0] = ColorStruct{200, 255, 1};
	d[1] = ColorStruct{10, 20, 30};
	d.Adjust(128);
	Check("adjust: toward black", d[0].R == 100 && d[0].G == 128 && d[0].B == 1 && d[1].R == 5 && d[1].G == 10
		&& d[1].B == 15);

	unsigned char which[256] = {};
	which[1] = 1;
	BytePalette e;
	e[0] = ColorStruct{200, 200, 200};
	e[1] = ColorStruct{200, 200, 200};
	e.Adjust(128, which);
	Check("adjust: only the chosen toward black", e[0].R == 200 && e[1].R == 100 && e[1].G == 100 && e[1].B == 100);

	BytePalette toward;
	toward[1] = ColorStruct{110, 0, 10};
	toward[2] = ColorStruct{255, 255, 255};
	BytePalette f;
	f[1] = ColorStruct{10, 10, 10};
	f[2] = ColorStruct{10, 10, 10};
	f.Adjust(64, toward, which);
	Check("adjust: only the chosen toward the other's", f[1].R == 35 && f[1].G == 8 && f[1].B == 10 && f[2].R == 10);
}

// ---- 0x628740

void TestBucket()
{
	// The table's 31 buckets, each made by the bucket's constructor (and
	// given the step 10 again).
	PaletteSchemeTable * const table = PaletteSchemeTable::Get();
	bool empty = table != nullptr && table->Palettes != nullptr && table->Palettes->BucketCount == 31;
	for (int i = 0; empty && i < 31; ++i) {
		auto const & bucket = table->Palettes->Buckets[i];
		empty = bucket.Items == nullptr && bucket.Capacity == 0 && bucket.IsInitialized && !bucket.IsAllocated
			&& bucket.Count == 0 && bucket.CapacityIncrement == 10;
	}
	Check("buckets: empty, growing by 10", empty);
	PaletteSchemeTable::Destroy();
}

} // namespace

int main()
{
	TestRelease();
	TestTooltip();
	TestColors();
	TestGreenFrame();
	TestBitsBorder();
	TestMoveDialog();
	TestElement();
	TestPalette();
	TestBucket();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w26b02 batch: all passed\n");
	return 0;
}
