// StaticButtonClass (wave 19b, upper range): the text gadget that saves
// the screen under it. Expected values by hand from the disassembly
// (0x6C6540 .. 0x6C68B8): the text positions are checked against the text
// code's own drawing at the computed point (the w15a text page and font),
// the colour against the scheme one past "Grey", the saved screen against
// the pixels a BSurface held before they were painted over.
// VERIFIES 0x6C6610
// VERIFIES 0x6C6640
// VERIFIES 0x6C6680
// VERIFIES 0x6C6740
// VERIFIES 0x6C67F0
// VERIFIES 0x6C6880
#include "convert/colorscheme.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "ui/staticbuttonclass.h"
#include "w15a_textspy.h"

#include <cstdio>
#include <cstdlib>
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

ColorScheme * Scheme(char const * id, unsigned char value)
{
	ColorScheme * const scheme = new ColorScheme; // appends itself to Array; one shade
	scheme->ID = static_cast<char *>(std::malloc(std::strlen(id) + 1));
	std::strcpy(scheme->ID, id);
	scheme->BaseColor = ColorStruct{0, 0, value};
	return scheme;
}

std::u16string Copy(WideChar const * text)
{
	return text == nullptr ? std::u16string() : std::u16string(text);
}

unsigned short & Pixel(BSurface & surface, int x, int y)
{
	return static_cast<unsigned short *>(surface.Buffer.Block)[y * surface.Width + x];
}

// DSurface::Temp for a scope.
struct TempIs
{
	explicit TempIs(Surface * surface) : Saved(DSurface::Temp) { DSurface::Temp = surface; }
	~TempIs() { DSurface::Temp = Saved; }
	Surface * Saved;
};

W15aText::Font font;
ColorScheme * grey = nullptr;
ColorScheme * next = nullptr;

void TestConstruct()
{
	StaticButtonClass empty;
	Check("default: no text, style 2", empty.Text == nullptr && empty.Style == 2 && empty.Background.Block == nullptr);
	Check("default: an empty gadget", empty.X == 0 && empty.Y == 0 && empty.Width == 0 && empty.Height == 0
		&& empty.Flags == 0 && !empty.IsSticky);

	WideChar const text[] = u"AB";
	StaticButtonClass sized(7, text, 0x100, 3, 4);
	Check("text: a copy", sized.Text != nullptr && sized.Text != text && Copy(sized.Text) == u"AB");
	Check("text: the font's size", sized.Width == font.Instance.GetTextWidth(u"AB", 0) && sized.Width == 2
		&& sized.Height == 8);
	Check("text: place and style", sized.X == 3 && sized.Y == 4 && sized.Style == 0x100);
	Check("text: marked for a redraw", sized.NeedsRedraw);

	StaticButtonClass fixed(7, text, 0, 3, 4, 40, -1);
	Check("width given, height the font's", fixed.Width == 40 && fixed.Height == 8);
	StaticButtonClass both(7, nullptr, 0, 1, 2, 30, 20);
	Check("no text, sizes given", both.Text == nullptr && both.Width == 30 && both.Height == 20);
}

void TestDestroy()
{
	// The deleting destructor runs GadgetClass's: the gadget leaves its
	// list.
	StaticButtonClass head;
	auto * const button = new StaticButtonClass(0, u"X", 0, 0, 0);
	button->Add(head); // the button joins head's list, after it
	Check("destroy: in the list", head.GetNext() == button);
	delete button;
	Check("destroy: out of the list", head.GetNext() == nullptr);
}

void TestBackground()
{
	BSurface screen(16, 8);
	TempIs temp(&screen);
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 16; ++x) {
			Pixel(screen, x, y) = static_cast<unsigned short>(y * 16 + x);
		}
	}
	StaticButtonClass button(0, nullptr, 0, 2, 1, 5, 3);

	// The first drawing saves the screen under the gadget.
	button.DrawBackground();
	Check("background: saved, 2 bytes a pixel", button.Background.Block != nullptr && button.Background.Size == 5 * 3 * 2);
	bool unchanged = true;
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 16; ++x) {
			unchanged = unchanged && Pixel(screen, x, y) == y * 16 + x;
		}
	}
	Check("background: the screen as it was", unchanged);

	// Painted over everywhere; the next drawing puts back the gadget's
	// rectangle only.
	void * const block = button.Background.Block;
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 16; ++x) {
			Pixel(screen, x, y) = 0xFFFF;
		}
	}
	button.DrawBackground();
	bool restored = true;
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 16; ++x) {
			bool const inside = x >= 2 && x < 7 && y >= 1 && y < 4;
			restored = restored && Pixel(screen, x, y) == (inside ? y * 16 + x : 0xFFFF);
		}
	}
	Check("background: the rectangle put back", restored);
	Check("background: the same block", button.Background.Block == block);

	// Without a width nothing is saved.
	StaticButtonClass flat(0, nullptr, 0, 2, 1, 0, 3);
	flat.DrawBackground();
	Check("background: no width, nothing saved", flat.Background.Block == nullptr);

	// SetText with resizing: the screen put back first, the text's size,
	// the saved screen let go.
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 16; ++x) {
			Pixel(screen, x, y) = 0xFFFF;
		}
	}
	button.NeedsRedraw = false;
	button.SetText(u"abc", true);
	Check("resize: put back first", Pixel(screen, 2, 1) == 1 * 16 + 2 && Pixel(screen, 6, 3) == 3 * 16 + 6);
	Check("resize: the text's size", button.Width == 3 && button.Height == 8);
	Check("resize: the saved screen let go", button.Background.Block == nullptr && button.Background.Size == 0);
	Check("resize: the text and a redraw", Copy(button.Text) == u"abc" && button.NeedsRedraw);

	// Without resizing the size stays; without a text nothing is resized.
	button.SetText(u"abcdef", false);
	Check("no resize: the size stays", button.Width == 3 && Copy(button.Text) == u"abcdef");
	button.Width = 9;
	button.SetText(nullptr, true);
	Check("no text: none, the size stays", button.Text == nullptr && button.Width == 9);
}

// What the text code draws for `text` at `at` in `style` on a fresh page.
std::vector<unsigned short> Expected(WideChar const * text, Point2D at, unsigned style, ColorScheme * scheme)
{
	W15aText::Page page(64, 16);
	RectangleStruct whole;
	page.GetRect(&whole);
	Point2D result;
	Fancy_Text_Print_Wide(&result, text, &page, &whole, &at, scheme, nullptr, style);
	return page.Pixels;
}

void TestText()
{
	W15aText::Page page(64, 16);
	TempIs temp(&page);
	StaticButtonClass button(0, u"Hi", 0, 10, 2, 20, 8);

	button.DrawText(button.Text);
	Check("text: at (X, Y)", page.Text(10, 2) == u"Hi");
	Check("text: in the scheme after Grey", page.Pixels == Expected(u"Hi", Point2D{10, 2}, 0, next)
		&& page.Pixels != Expected(u"Hi", Point2D{10, 2}, 0, grey));

	struct Case
	{
		unsigned Style;
		int X;
		char const * What;
	};
	Case const cases[] = {
		{0x100, 10 + 10, "centred: half the width right"},
		{0x200, 10 + 19, "right: the width less one right"},
		{0x300, 10 + 10 + 19, "both: both offsets"},
	};
	for (Case const & c : cases) {
		page.Clear();
		button.Style = c.Style;
		button.DrawText(button.Text);
		Check(c.What, page.Pixels == Expected(u"Hi", Point2D{c.X, 2}, c.Style, next));
	}

	// The text handed in is drawn, the gadget's own only gates it.
	page.Clear();
	button.Style = 0;
	button.DrawText(u"Yo");
	Check("text: the argument drawn", page.Text(10, 2) == u"Yo");
	page.Clear();
	StaticButtonClass silent(0, nullptr, 0, 10, 2, 20, 8);
	silent.DrawText(u"Yo");
	Check("text: nothing without a text of its own", page.Empty());

	// Odd width: half toward zero.
	page.Clear();
	StaticButtonClass odd(0, u"Hi", 0x100, 10, 2, 7, 8);
	odd.DrawText(odd.Text);
	Check("centred, odd width", page.Pixels == Expected(u"Hi", Point2D{13, 2}, 0x100, next));
}

void TestDraw()
{
	BSurface screen(32, 16);
	TempIs temp(&screen);
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 32; ++x) {
			Pixel(screen, x, y) = 0x1234;
		}
	}
	StaticButtonClass button(0, u"!", 0, 4, 4, 6, 8);
	button.NeedsRedraw = false;
	Check("draw: nothing to do", !button.Draw(false) && button.Background.Block == nullptr);

	Check("draw: forced", button.Draw(true));
	Check("draw: the screen saved", button.Background.Block != nullptr);
	// '!' is 0x21: rows 0 and 5 of its one column inked.
	Check("draw: the text over it", Pixel(screen, 4, 4) != 0x1234 && Pixel(screen, 4, 9) != 0x1234
		&& Pixel(screen, 4, 5) == 0x1234 && Pixel(screen, 5, 4) == 0x1234);

	// A new text: the next drawing wipes the old one first.
	button.SetText(u"\"", false); // 0x22: rows 1 and 5
	Check("draw: marked", button.NeedsRedraw);
	Check("draw: redrawn", button.Draw(false) && !button.NeedsRedraw);
	Check("draw: the old text wiped, the new one drawn", Pixel(screen, 4, 4) == 0x1234 && Pixel(screen, 4, 5) != 0x1234
		&& Pixel(screen, 4, 9) != 0x1234 && Pixel(screen, 4, 6) == 0x1234);
}

} // namespace

int main()
{
	// GetColorScheme answers "Grey"'s index plus one: the scheme after it.
	grey = Scheme("Grey", 100);
	next = Scheme("Next", 200);

	TestConstruct();
	TestDestroy();
	TestBackground();
	TestText();
	TestDraw();

	delete next;
	delete grey;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
