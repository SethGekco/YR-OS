// VERIFIES 0x488760
// VERIFIES 0x488F00
// VERIFIES 0x488EE0
// VERIFIES 0x488850
// VERIFIES 0x488910
// VERIFIES 0x4888B0
// VERIFIES 0x488960
// VERIFIES 0x488980
// ColorListClass (wave 14b, lower range). Expected values by hand from
// the disassembly. The lines' text is drawn by Tabbed_Text_Print_Wide
// (converted, tested in w14d_listclass_test); DrawEntry's output is
// compared with a twin drawing: the bar or rectangle expected by hand,
// then Tabbed_Text_Print_Wide called directly with the expected scheme
// and style on a second canvas, pixel for pixel.
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "ui/colorlistclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tabbedtextprint.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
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

struct Call
{
	char Kind;
	RectangleStruct Where;
	unsigned Color;
};

class Canvas : public Surface
{
public:
	static constexpr int W = 64;
	static constexpr int H = 32;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		std::memset(Pixels, 0, sizeof Pixels);
		Calls.clear();
	}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return W * 2; }
	int GetBytesPerPixel() const override { return 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back(Call{'F', rect, color});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Calls.push_back(Call{'R', *rect, color});
		return true;
	}
	int Lit() const
	{
		int n = 0;
		for (unsigned short pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
	unsigned short Pixels[W * H];
	std::vector<Call> Calls;
};

// The font: 'A' 5 wide, 'B' 3 wide (as in w14d_listclass_test).
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4 * 4] = {
	5, 0xA8, 0x50, 0xF8,
	3, 0xE0, 0xA0, 0xE0,
	2, 0xC0, 0xC0, 0xC0,
	2, 0x00, 0x00, 0x00,
};
BitFont::InternalData fontData{};

void MakeFont(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'B'] = 2;
	symbols[u' '] = 4;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	font.Color = 0x1234;
}

unsigned const Stops[] = {8, 12, 1000};
SHPStruct upShape{0, 8, 6, 1};
SHPStruct downShape{0, 10, 5, 1};

Canvas * canvas = nullptr;
Canvas * twin = nullptr;
void * watched = nullptr;
bool watchedFreed = false;
// The schemes the list uses: their Array indexes.
int schemeIndex[4] = {};

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// The twin's text: the line in `scheme` with `style` at (x, y), `width`.
void TwinText(WideChar const * text, int scheme, unsigned style, int x, int y, int width)
{
	Point2D const where = {x, y};
	RectangleStruct whole;
	Point2D printed;
	Tabbed_Text_Print_Wide(&printed, text, twin, twin->GetRect(&whole), &where, ColorScheme::Array.Items[scheme], 0,
		style, static_cast<unsigned>(width), Stops);
}

bool SameDrawing()
{
	if (std::memcmp(canvas->Pixels, twin->Pixels, sizeof canvas->Pixels) != 0) {
		return false;
	}
	if (canvas->Calls.size() != twin->Calls.size()) {
		return false;
	}
	for (std::size_t i = 0; i < canvas->Calls.size(); ++i) {
		Call const & a = canvas->Calls[i];
		Call const & b = twin->Calls[i];
		if (a.Kind != b.Kind || a.Color != b.Color || !SameRect(a.Where, b.Where)) {
			return false;
		}
	}
	return true;
}

void Reset()
{
	canvas->Clear();
	twin->Clear();
}

// PALETTE_PAL's table: entry i is 0x100 + i.
constexpr unsigned Pal(int i)
{
	return 0x100u + static_cast<unsigned>(i);
}

void TestList()
{
	ColorListClass list(9, 0, 0, 60, 31, 0x10, &upShape, &downShape);
	Check("made: no colours, Style 1, SelectColor 0", list.Colors.Count == 0 && list.Colors.Items == nullptr
		&& list.Colors.CapacityIncrement == 10 && list.Style == 1 && list.SelectColor == 0 && list.ID == 9);

	WideChar const a[] = u"A";
	WideChar const b[] = u"B";
	WideChar const ab[] = u"A\tB";
	CheckIs("add with a colour: ListClass's answer (index 0)", list.AddItem(a, schemeIndex[1]), 0);
	CheckIs("add without: colour 0 (index 1)", list.AddItem(b), 1);
	list.AddItem(ab, schemeIndex[2]);
	Check("three lines, three colours", list.GetCount() == 3 && list.Colors.Count == 3
		&& list.Colors.Items[0] == schemeIndex[1] && list.Colors.Items[1] == 0 && list.Colors.Items[2] == schemeIndex[2]);

	list.SetSelectedStyle(3, schemeIndex[3]);
	Check("selected style", list.Style == 3 && list.SelectColor == schemeIndex[3]);

	// Removing by index; -1 removes nothing.
	list.RemoveItemAt(-1);
	Check("index -1: nothing", list.GetCount() == 3 && list.Colors.Count == 3);
	list.RemoveItemAt(0);
	Check("remove by index: the line and its colour", list.GetCount() == 2 && list.GetItem(0) == b
		&& list.GetItem(1) == ab && list.Colors.Count == 2 && list.Colors.Items[0] == 0
		&& list.Colors.Items[1] == schemeIndex[2]);
	// Another pointer with the same text is not in the list.
	WideChar const other[] = u"B";
	list.RemoveItem(other);
	Check("another pointer with the same text: nothing", list.GetCount() == 2 && list.Colors.Count == 2);
	// Removing by text: the line's colour goes, then ListClass's RemoveItem
	// removes through slot 42, this class's RemoveItemAt, which takes the
	// colour now at that index as well (quirk kept): the next line's.
	list.RemoveItem(b);
	Check("remove by text: the next line's colour too", list.GetCount() == 1 && list.GetItem(0) == ab
		&& list.Colors.Count == 0);
	// A line without a colour (added past the colours): only the line.
	list.ListClass::AddItem(a);
	list.RemoveItemAt(1);
	Check("no colour at the index: the line alone", list.GetCount() == 1 && list.GetItem(0) == ab
		&& list.Colors.Count == 0);
	// The last line by text: the second removal finds no colour there.
	ColorListClass two(10, 0, 0, 60, 31, 0x10, &upShape, &downShape);
	two.AddItem(a, schemeIndex[1]);
	two.AddItem(b, schemeIndex[3]);
	two.RemoveItem(b);
	Check("the last line by text: one colour", two.GetCount() == 1 && two.GetItem(0) == a && two.Colors.Count == 1
		&& two.Colors.Items[0] == schemeIndex[1]);
}

void TestDraw()
{
	ColorListClass list(9, 0, 0, 60, 31, 0x10, &upShape, &downShape);
	list.SetTabs(Stops);
	WideChar const line0[] = u"A\tB";
	WideChar const line1[] = u"AB";
	list.AddItem(line0, schemeIndex[1]);
	list.AddItem(line1, schemeIndex[2]);
	int const lh = list.LineHeight;
	Check("a line height", lh > 2);

	// Not selected: its own scheme, the list's style.
	Reset();
	list.DrawEntry(0, 2, 3, 40, false);
	TwinText(line0, schemeIndex[1], 0x10, 2, 3, 40);
	Check("unselected: the line in its scheme", SameDrawing() && canvas->Calls.empty() && canvas->Lit() > 0);
	Reset();
	list.DrawEntry(1, 2, 3, 40, false);
	TwinText(line1, schemeIndex[2], 0x10, 2, 3, 40);
	Check("unselected: the second line in its scheme", SameDrawing());
	// The twins differ by scheme.
	Reset();
	list.DrawEntry(1, 2, 3, 40, false);
	TwinText(line1, schemeIndex[1], 0x10, 2, 3, 40);
	Check("the scheme shows in the pixels", !SameDrawing());

	list.SelectColor = schemeIndex[3];
	// Style 0: as unselected.
	list.Style = 0;
	Reset();
	list.DrawEntry(0, 2, 3, 40, true);
	TwinText(line0, schemeIndex[1], 0x10, 2, 3, 40);
	Check("style 0: as unselected", SameDrawing());

	// Style 1: the select scheme; 0x2000 with a shadowed style only.
	list.Style = 1;
	Reset();
	list.DrawEntry(0, 2, 3, 40, true);
	TwinText(line0, schemeIndex[3], 0x10, 2, 3, 40);
	Check("style 1: the select scheme", SameDrawing() && canvas->Calls.empty());
	list.TextFlags = 0x14;
	Reset();
	list.DrawEntry(0, 2, 3, 40, true);
	TwinText(line0, schemeIndex[3], 0x2014, 2, 3, 40);
	Check("style 1, shadowed: | 0x2000", SameDrawing());
	list.TextFlags = 0x10;

	// Style 2: a rectangle in the select scheme's shade, (x, y, x+w-2,
	// y+LH-2), then the text in its own scheme.
	list.Style = 2;
	Reset();
	list.DrawEntry(1, 2, 3, 40, true);
	RectangleStruct const box{2, 3, 2 + 40 - 2, lh + 3 - 2};
	twin->DrawRect(&box, Pal(14));
	TwinText(line1, schemeIndex[2], 0x10, 2, 3, 40);
	Check("style 2: the rectangle, then the text", SameDrawing() && canvas->Calls.size() == 1
		&& canvas->Calls[0].Kind == 'R');

	// Style 3: a bar in the select scheme's shade; full size and 0x2000
	// when shadowed, one less each way when not.
	list.Style = 3;
	Reset();
	list.DrawEntry(0, 2, 3, 40, true);
	twin->FillRect(RectangleStruct{2, 3, 39, lh - 1}, Pal(14));
	TwinText(line0, schemeIndex[1], 0x10, 2, 3, 40);
	Check("style 3: the smaller bar, the text", SameDrawing() && canvas->Calls.size() == 1);
	list.TextFlags = 0x12;
	Reset();
	list.DrawEntry(0, 2, 3, 40, true);
	twin->FillRect(RectangleStruct{2, 3, 40, lh}, Pal(14));
	TwinText(line0, schemeIndex[1], 0x2012, 2, 3, 40);
	Check("style 3, shadowed: the full bar, | 0x2000", SameDrawing());
	list.TextFlags = 0x10;

	// Style 4: only the bar, in the line's own scheme's shade.
	list.Style = 4;
	Reset();
	list.DrawEntry(1, 2, 3, 40, true);
	Check("style 4: the bar alone", canvas->Calls.size() == 1 && canvas->Calls[0].Kind == 'F'
		&& canvas->Calls[0].Color == Pal(13) && SameRect(canvas->Calls[0].Where, {2, 3, 40, lh}) && canvas->Lit() == 0);
	// Anything else: nothing.
	list.Style = 5;
	Reset();
	list.DrawEntry(1, 2, 3, 40, true);
	Check("style 5: nothing", canvas->Calls.empty() && canvas->Lit() == 0);

	// SelectColor 0: the line's index is taken for the select scheme
	// (quirk): line 1 selects scheme 1.
	list.SelectColor = 0;
	list.Style = 1;
	Reset();
	list.DrawEntry(1, 2, 3, 40, true);
	TwinText(line1, 1, 0x10, 2, 3, 40);
	Check("SelectColor 0: the index as the scheme", SameDrawing());
}

void TestDestructor()
{
	// The colours' block is freed with the list (deleted through the
	// gadget base). The quirk's SelectColor store dies with the object and
	// cannot be seen from outside.
	GadgetClass * const list = [] {
		ColorListClass * const made = new ColorListClass(9, 0, 0, 60, 31, 0, &upShape, &downShape);
		made->AddItem(u"A", 1);
		made->AddItem(u"B", 2);
		watched = made->Colors.Items;
		return made;
	}();
	Check("a colours block", watched != nullptr);
	watchedFreed = false;
	delete list;
	Check("destroyed: the colours' block freed", watchedFreed);
	watched = nullptr;
}

} // namespace

// The allocator, watching one block.
void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr && block == watched) {
		watchedFreed = true;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	::operator delete(block);
}

int main()
{
	Canvas surface;
	Canvas second;
	canvas = &surface;
	twin = &second;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	BitFont font;
	MakeFont(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;

	static unsigned short words[32];
	for (int i = 0; i < 32; ++i) {
		words[i] = static_cast<unsigned short>(Pal(i));
	}
	BytePalette palette = {};
	ConvertClass * const convert = new ConvertClass(palette, palette, &surface, 1, true);
	void * const savedData = convert->PaletteData;
	int const savedBytes = convert->BytesPerPixel;
	convert->PaletteData = words;
	convert->BytesPerPixel = 2;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = convert;

	// Four schemes of different colours and shades (+0x314 entries 11 to 14).
	std::vector<ColorScheme *> made;
	while (ColorScheme::Array.Count < 8) {
		made.push_back(new ColorScheme());
	}
	// BaseColor is read as hue, saturation, value.
	ColorStruct const colors[4] = {{0, 255, 255}, {85, 255, 255}, {170, 255, 255}, {42, 255, 200}};
	for (int i = 0; i < 4; ++i) {
		schemeIndex[i] = 4 + i;
		ColorScheme * const scheme = ColorScheme::Array.Items[4 + i];
		scheme->BaseColor = colors[i];
		scheme->unknown_314 = 11 + i;
	}
	ColorScheme::Array.Items[1]->BaseColor = ColorStruct{128, 200, 255};
	ColorScheme::Array.Items[0]->BaseColor = ColorStruct{210, 255, 180};

	// A 5-6-5 pixel, so that the schemes' colours differ.
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	TestList();
	TestDraw();
	TestDestructor();

	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];

	for (ColorScheme * scheme : made) {
		delete scheme;
	}
	ShapeButtonClass::PalettePal = savedPal;
	convert->PaletteData = savedData;
	convert->BytesPerPixel = savedBytes;
	delete convert;
	BitFont::Instance = savedFont;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
