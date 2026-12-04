// TextButtonClass (wave 19b, upper range): the toggle drawn as a box with
// its text centred. Expected values by hand from the disassembly
// (0x71FF20 .. 0x720228): the box and outline are read off a recording
// surface (Draw_Box's fill and four edges, converted and pinned in
// w13l_drawbox_test), the text against the text code's own drawing at the
// computed point and style (the w15a text page and font).
// VERIFIES 0x71FF20 (the constructors: TestConstruct; markers since wave 25b)
// VERIFIES 0x71FFB0
// VERIFIES 0x71FFE0
// VERIFIES 0x720020
// VERIFIES 0x720070
// VERIFIES 0x720140
// VERIFIES 0x720200
// VERIFIES 0x720210
#include "convert/colorscheme.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "ui/textbuttonclass.h"
#include "w15a_textspy.h"

#include <cstdio>
#include <cstdlib>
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

ColorScheme * Scheme(char const * id, unsigned char value)
{
	ColorScheme * const scheme = new ColorScheme; // appends itself to Array; one shade
	scheme->ID = static_cast<char *>(std::malloc(std::strlen(id) + 1));
	std::strcpy(scheme->ID, id);
	scheme->BaseColor = ColorStruct{0, 0, value};
	return scheme;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// DSurface::Temp for the box: what is drawn, in order.
struct Recorder : Surface
{
	struct Call
	{
		char Kind; // 'R' DrawRect, 'F' FillRect, 'L' DrawLine
		RectangleStruct Rect;
		unsigned Color;
	};
	Recorder() : Surface(64, 32) {}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Calls.push_back(Call{'R', *rect, color});
		return true;
	}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back(Call{'F', rect, color});
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Calls.push_back(Call{'L', RectangleStruct{start->X, start->Y, end->X, end->Y}, color});
		return true;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	std::vector<Call> Calls;
};

struct TempIs
{
	explicit TempIs(Surface * surface) : Saved(DSurface::Temp) { DSurface::Temp = surface; }
	~TempIs() { DSurface::Temp = Saved; }
	Surface * Saved;
};

W15aText::Font font;
ColorScheme * grey = nullptr;
ColorScheme * next = nullptr;

// The box Draw_Box drew for `style` over `box`: its fill, then the bottom
// edge's colour tells the style (the gadget scheme's shades below).
bool BoxAt(Recorder const & surface, std::size_t at, RectangleStruct const & box, unsigned edge)
{
	return surface.Calls.size() == at + 5 && surface.Calls[at].Kind == 'F' && Same(surface.Calls[at].Rect, box)
		&& surface.Calls[at + 1].Kind == 'L' && surface.Calls[at + 1].Color == edge;
}

void TestConstruct()
{
	TextButtonClass empty;
	Check("default", empty.Text == nullptr && empty.Style == 2 && !empty.Outlined && !empty.Bare && empty.ID == 0
		&& empty.Width == 0);

	WideChar const text[] = u"OK";
	TextButtonClass sized(9, text, 0x4000, 3, 4);
	Check("text kept, not copied", sized.Text == text && sized.Style == 0x4000 && sized.ID == 9);
	Check("size: text width + 8, line height + 2", sized.Width == 2 + 8 && sized.Height == 8 + 2);
	TextButtonClass given(9, text, 0, 3, 4, 50, -1, true, true);
	Check("width given, flags kept", given.Width == 50 && given.Height == 10 && given.Outlined && given.Bare);
}

void TestSetters()
{
	TextButtonClass button(1, nullptr, 0, 0, 0, 30, 12);
	button.NeedsRedraw = false;
	WideChar const text[] = u"abc";
	button.SetText(text, false);
	Check("set text: kept, a redraw, the size stays", button.Text == text && button.NeedsRedraw && button.Width == 30
		&& button.Height == 12);
	button.SetText(text, true);
	Check("set text: resized", button.Width == 3 + 8 && button.Height == 10);
	button.SetText(nullptr, true);
	Check("set text: none, not resized", button.Text == nullptr && button.Width == 11);
	button.SetStyle(0x123);
	Check("set style", button.Style == 0x123);
}

void TestDestroy()
{
	TextButtonClass head;
	auto * const button = new TextButtonClass(2, u"X", 0, 0, 0);
	button->Add(head);
	Check("destroy: in the list", head.GetNext() == button);
	delete button;
	Check("destroy: out of the list", head.GetNext() == nullptr);
}

void TestBackground()
{
	Recorder surface;
	TempIs temp(&surface);
	TextButtonClass button(1, u"go", 0, 10, 5, 20, 8);
	RectangleStruct const box{10, 5, 20, 8};

	button.DrawBackground();
	Check("box: style 1 when up", BoxAt(surface, 0, box, 0x201));

	surface.Calls.clear();
	button.IsPressed = true;
	button.DrawBackground();
	Check("box: style 0 while pressed", BoxAt(surface, 0, box, 0x204));

	surface.Calls.clear();
	button.Disabled = true;
	button.DrawBackground();
	Check("box: style 3 when disabled", BoxAt(surface, 0, box, 0x20C));
	button.Disabled = false;
	button.IsPressed = false;

	surface.Calls.clear();
	button.Outlined = true;
	button.DrawBackground();
	RectangleStruct const outline{9, 4, 10 + 20 + 2, 5 + 8 + 2}; // the far corner as the size
	Check("outline: palette entry 12, first", surface.Calls.size() == 6 && surface.Calls[0].Kind == 'R'
		&& Same(surface.Calls[0].Rect, outline) && surface.Calls[0].Color == 0x20C);
	Check("outline: then the box", BoxAt(surface, 1, box, 0x201));

	surface.Calls.clear();
	button.Bare = true;
	button.DrawBackground();
	Check("bare: nothing", surface.Calls.empty());
}

std::vector<unsigned short> Expected(WideChar const * text, Point2D at, unsigned style, ColorScheme * scheme)
{
	W15aText::Page page(64, 16);
	RectangleStruct whole;
	page.GetRect(&whole);
	Point2D result;
	Simple_Text_Print_Wide_Scheme(&result, text, &page, &whole, &at, scheme, nullptr, style, true);
	return page.Pixels;
}

void TestText()
{
	W15aText::Page page(64, 16);
	TempIs temp(&page);
	TextButtonClass button(1, u"Hi", 0x10, 10, 2, 20, 10);
	Point2D const at{10 + 10 - 1, 3};

	button.DrawText(button.Text);
	Check("text: up, centred, 0x5000", !page.Empty() && page.Pixels == Expected(u"Hi", at, 0x5110, next));
	Check("text: the scheme at GetColorScheme's index", page.Pixels != Expected(u"Hi", at, 0x5110, grey));

	page.Clear();
	button.IsPressed = true;
	button.DrawText(button.Text);
	Check("text: pressed, 0x6000", page.Pixels == Expected(u"Hi", at, 0x6110, next));
	page.Clear();
	button.IsPressed = false;
	button.IsOn = true;
	button.DrawText(button.Text);
	Check("text: on, 0x6000", page.Pixels == Expected(u"Hi", at, 0x6110, next));
	page.Clear();
	button.Disabled = true;
	button.DrawText(button.Text);
	Check("text: disabled, nothing added", page.Pixels == Expected(u"Hi", at, 0x0110, next));
	button.Disabled = false;
	button.IsOn = false;

	// The argument is drawn; the button's own text only gates it.
	page.Clear();
	button.DrawText(u"Yo");
	Check("text: the argument", page.Pixels == Expected(u"Yo", at, 0x5110, next));
	page.Clear();
	TextButtonClass silent(1, nullptr, 0, 10, 2, 20, 10);
	silent.DrawText(u"Yo");
	Check("text: nothing without its own", page.Empty());

	// An odd width: the half by an arithmetic shift; a negative one too.
	page.Clear();
	TextButtonClass odd(1, u"Hi", 0, 10, 2, -3, 10);
	odd.DrawText(odd.Text);
	Check("text: width -3, half -2", page.Pixels == Expected(u"Hi", Point2D{10 - 2 - 1, 3}, 0x5100, next));

	// "Grey" last: GetColorScheme answers one past the end, held to 0.
	std::strcpy(grey->ID, "Gray");
	std::free(next->ID);
	next->ID = static_cast<char *>(std::malloc(5));
	std::strcpy(next->ID, "Grey");
	page.Clear();
	button.DrawText(button.Text);
	Check("text: index past the end held to 0", page.Pixels == Expected(u"Hi", at, 0x5110, grey));
	// No "Grey" at all: index 0 stays 0.
	std::strcpy(next->ID, "Nope");
	page.Clear();
	button.DrawText(button.Text);
	Check("text: index 0 stays", page.Pixels == Expected(u"Hi", at, 0x5110, grey));
	std::strcpy(grey->ID, "Grey");
	std::strcpy(next->ID, "Next");
}

void TestDraw()
{
	Recorder surface;
	TempIs temp(&surface);
	TextButtonClass button(1, nullptr, 0, 10, 5, 20, 8);
	button.NeedsRedraw = false;
	Check("draw: nothing to do", !button.Draw(false) && surface.Calls.empty());
	Check("draw: forced, the box (no text)", button.Draw(true) && BoxAt(surface, 0, RectangleStruct{10, 5, 20, 8}, 0x201));
	// A peer is drawn first (ControlClass's Draw).
	TextButtonClass peer(2, nullptr, 0, 40, 5, 10, 8);
	button.SendTo = &peer;
	peer.NeedsRedraw = true;
	surface.Calls.clear();
	Check("draw: with a peer", button.Draw(true) && surface.Calls.size() == 10
		&& Same(surface.Calls[0].Rect, RectangleStruct{40, 5, 10, 8}) && Same(surface.Calls[5].Rect, RectangleStruct{10, 5, 20, 8}));
	button.SendTo = nullptr;
}

} // namespace

int main()
{
	grey = Scheme("Grey", 100);
	next = Scheme("Next", 200);
	// The gadget scheme (the one after "Grey"): Draw_Box's shades and a
	// LightConvert whose table answers 0x200 + i for entry i.
	static unsigned short words[16];
	for (int i = 0; i < 16; ++i) {
		words[i] = static_cast<unsigned short>(0x200 + i);
	}
	next->unknown_31C = 1;
	next->unknown_320 = 2;
	next->unknown_324 = 3;
	next->unknown_328 = 4;
	next->unknown_32C = 5;
	Recorder owner;
	BytePalette palette = {};
	LightConvertClass * const convert
		= new LightConvertClass(&palette, &palette, &owner, 1000, 1000, 1000, false, nullptr, 1);
	void * const savedData = convert->PaletteData;
	int const savedBytes = convert->BytesPerPixel;
	convert->PaletteData = words;
	convert->BytesPerPixel = 2;
	next->LightConvert = convert;

	TestConstruct();
	TestSetters();
	TestDestroy();
	TestBackground();
	TestText();
	TestDraw();

	convert->PaletteData = savedData;
	convert->BytesPerPixel = savedBytes;
	delete next; // frees its LightConvert
	delete grey;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
