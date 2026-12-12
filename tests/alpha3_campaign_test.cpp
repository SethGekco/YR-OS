// Library Alpha 3's campaign menu (RockPatch 1.06, 3rdbutton.htm): the
// template src/library/alpha3campaign.cpp gives UI::GetResource for the
// campaign menu (dialog 0x94), the buttons moved and, with THIRDBUTTON.SHP
// found, the third button (0x6EB) added; and its picture for the
// owner-drawn control.
//
// Expected values from the help ("the buttons ... have been moved", the
// button shown when THIRDBUTTON.SHP is found) and the modelled layout in
// docs/LIBRARIES.md.
#include "library/alpha3.h"
#include "library/library.h"

#include "core/basicstructures.h"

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

// A DLGTEMPLATEEX written the way the resource compiler lays it out.
struct Writer
{
	std::vector<unsigned char> Bytes;

	void Word(unsigned value)
	{
		Bytes.push_back(static_cast<unsigned char>(value));
		Bytes.push_back(static_cast<unsigned char>(value >> 8));
	}
	void Dword(unsigned value)
	{
		Word(value & 0xFFFF);
		Word(value >> 16);
	}
	void Text(char const * text)
	{
		for (char const * c = text; *c != '\0'; ++c) {
			Word(static_cast<unsigned char>(*c));
		}
		Word(0);
	}
	void Align()
	{
		while (Bytes.size() % 4 != 0) {
			Bytes.push_back(0);
		}
	}
	void Item(unsigned id, int x, int y, int cx, int cy, unsigned style, unsigned klass, char const * title)
	{
		Align();
		Dword(0);     // helpID
		Dword(0);     // exStyle
		Dword(style); // style
		Word(static_cast<unsigned>(x) & 0xFFFF);
		Word(static_cast<unsigned>(y) & 0xFFFF);
		Word(static_cast<unsigned>(cx) & 0xFFFF);
		Word(static_cast<unsigned>(cy) & 0xFFFF);
		Dword(id);
		Word(0xFFFF);
		Word(klass);
		Text(title);
		Word(0); // no extra bytes
	}
};

// The menu as gamemd's resource has it (the controls the change touches
// and two it leaves), with a font; `third` adds a 0x6EB of its own.
std::vector<unsigned char> Menu(bool third = false)
{
	Writer w;
	w.Word(1);
	w.Word(0xFFFF);
	w.Dword(0);          // helpID
	w.Dword(0);          // exStyle
	w.Dword(0x40000040); // style: WS_CHILD | DS_SETFONT
	w.Word(third ? 10 : 9);
	w.Word(0);
	w.Word(0);
	w.Word(533);
	w.Word(369);
	w.Word(0);       // no menu
	w.Word(0);       // the default class
	w.Text("");      // no title
	w.Word(8);       // point size
	w.Word(400);     // weight
	w.Bytes.push_back(0); // italic
	w.Bytes.push_back(1); // charset
	w.Text("MS Sans Serif");
	w.Item(0x455, 421, 151, 107, 98, 0x50000151, 0x83, "");
	w.Item(0x6EA, 125, 34, 174, 87, 0x50000007, 0x82, "");
	w.Item(0x6EC, 125, 216, 173, 86, 0x50000007, 0x82, "");
	w.Item(0x7A7, 4, 123, 415, 13, 0x50000001, 0x82, "");
	w.Item(0x7A8, 3, 304, 420, 13, 0x50000001, 0x82, "");
	w.Item(0x686, 425, 253, 108, 23, 0x5000000B, 0x80, "GUI:Back");
	w.Item(0x50F, 137, 140, 140, 14, 0x50000018, 0x84, "Slider3");
	w.Item(0x71E, 137, 167, 75, 12, 0x50000200, 0x82, "GUI:Difficulty");
	w.Item(0x670, 203, 167, 75, 12, 0x50000202, 0x82, "GUI:Harder");
	if (third) {
		w.Item(0x6EB, 1, 2, 3, 4, 0x50000007, 0x82, "");
	}
	w.Bytes.resize(0x1000, 0); // the parse may look up to 4,096 bytes on
	return w.Bytes;
}

struct Control
{
	unsigned Id;
	int X, Y, Width, Height;
	unsigned Style;
	unsigned Class;
};

unsigned Word(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

std::size_t Skip(unsigned char const * base, std::size_t at)
{
	unsigned const first = Word(base + at);
	if (first == 0) {
		return at + 2;
	}
	if (first == 0xFFFF) {
		return at + 4;
	}
	while (Word(base + at) != 0) {
		at += 2;
	}
	return at + 2;
}

// The controls of a DLGTEMPLATEEX.
std::vector<Control> Controls(void const * dialog)
{
	auto const * const b = static_cast<unsigned char const *>(dialog);
	unsigned const count = Word(b + 0x10);
	std::size_t at = 0x1A;
	at = Skip(b, Skip(b, Skip(b, at)));
	at = Skip(b, at + 6);
	std::vector<Control> out;
	for (unsigned i = 0; i < count; ++i) {
		at = (at + 3) & ~std::size_t{3};
		Control c{};
		c.Style = Word(b + at + 8) | Word(b + at + 10) << 16;
		c.X = static_cast<short>(Word(b + at + 0x0C));
		c.Y = static_cast<short>(Word(b + at + 0x0E));
		c.Width = static_cast<short>(Word(b + at + 0x10));
		c.Height = static_cast<short>(Word(b + at + 0x12));
		c.Id = Word(b + at + 0x14) | Word(b + at + 0x16) << 16;
		c.Class = Word(b + at + 0x1A);
		at = Skip(b, Skip(b, at + 0x18));
		at += 2 + Word(b + at);
		out.push_back(c);
	}
	return out;
}

Control const * Find(std::vector<Control> const & controls, unsigned id)
{
	for (Control const & c : controls) {
		if (c.Id == id) {
			return &c;
		}
	}
	return nullptr;
}

bool At(std::vector<Control> const & controls, unsigned id, int x, int y, int width, int height)
{
	Control const * const c = Find(controls, id);
	return c != nullptr && c->X == x && c->Y == y && c->Width == width && c->Height == height;
}

char const * const ShapeFile = "THIRDBUTTON.SHP";

void TestMenu()
{
	std::remove(ShapeFile);
	std::vector<unsigned char> const menu = Menu();

	// Not chosen, Alpha 2: gamemd's template.
	Library::Clear();
	Check("not chosen: gamemd's menu", Library::Alpha3::Dialog_Template(0x94, menu.data()) == nullptr);
	Library::Select(Library::Id::Alpha2);
	Check("alpha2: gamemd's menu", Library::Alpha3::Dialog_Template(0x94, menu.data()) == nullptr);

	// Alpha 3 without the picture: moved, no third button.
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Check("alpha3: other dialogs as they are", Library::Alpha3::Dialog_Template(0x95, menu.data()) == nullptr);
	void const * const moved = Library::Alpha3::Dialog_Template(0x94, menu.data());
	Check("alpha3, no picture: a menu given", moved != nullptr && moved != menu.data());
	if (moved != nullptr) {
		std::vector<Control> const controls = Controls(moved);
		Check("alpha3, no picture: the same nine controls", controls.size() == 9 && Find(controls, 0x6EB) == nullptr);
		Check("alpha3, no picture: the buttons one above the other", At(controls, 0x6EA, 125, 2, 174, 87)
			&& At(controls, 0x6EC, 125, 105, 173, 86));
		Check("alpha3, no picture: the labels under them", At(controls, 0x7A7, 4, 90, 415, 13)
			&& At(controls, 0x7A8, 3, 192, 420, 13));
		Check("alpha3, no picture: the slider at the bottom", At(controls, 0x50F, 137, 300, 140, 14)
			&& At(controls, 0x71E, 137, 316, 75, 12) && At(controls, 0x670, 203, 316, 75, 12));
		Check("alpha3, no picture: the others left", At(controls, 0x455, 421, 151, 107, 98)
			&& At(controls, 0x686, 425, 253, 108, 23));
	}
	Check("alpha3, no picture: no shape", Library::Alpha3::Third_Button_Shape(0x94, 0x6EB) == nullptr
		&& Library::Alpha3::Third_Button_Drawer(0x94, 0x6EB) == nullptr);

	// With THIRDBUTTON.SHP (read when the menu is first opened after the
	// library's reset): the third button where the Soviet one was, the
	// Allied button's class and style.
	std::FILE * const file = std::fopen(ShapeFile, "wb");
	Check("shape file made", file != nullptr);
	if (file == nullptr) {
		return;
	}
	unsigned char const shape[16] = {0, 0, 4, 0, 4, 0, 1, 0};
	std::fwrite(shape, 1, sizeof(shape), file);
	std::fclose(file);
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	void const * const added = Library::Alpha3::Dialog_Template(0x94, menu.data());
	std::remove(ShapeFile);
	Check("alpha3, the picture: a menu given", added != nullptr);
	if (added != nullptr) {
		std::vector<Control> const controls = Controls(added);
		Control const * const third = Find(controls, 0x6EB);
		Check("alpha3, the picture: ten controls, the third button last", controls.size() == 10
			&& controls.back().Id == 0x6EB);
		Check("alpha3, the picture: under the Soviet button", At(controls, 0x6EB, 125, 207, 174, 87));
		Check("alpha3, the picture: the Allied button's class and style", third != nullptr && third->Class == 0x82
			&& third->Style == 0x50000007);
		Check("alpha3, the picture: the others still moved", At(controls, 0x6EA, 125, 2, 174, 87)
			&& At(controls, 0x6EC, 125, 105, 173, 86));
	}
	Check("alpha3, the picture: the third button's shape", Library::Alpha3::Third_Button_Shape(0x94, 0x6EB) != nullptr
		&& Library::Alpha3::Third_Button_Shape(0x94, 0x6EA) == nullptr
		&& Library::Alpha3::Third_Button_Shape(0x95, 0x6EB) == nullptr);
	Check("alpha3, no THIRDBUTTON.PAL: gamemd's drawer", Library::Alpha3::Third_Button_Drawer(0x94, 0x6EB) == nullptr);

	// A menu with a 0x6EB of its own, or not a DLGTEMPLATEEX: as it is.
	std::vector<unsigned char> const own = Menu(true);
	Check("a menu with its own third button: as it is", Library::Alpha3::Dialog_Template(0x94, own.data()) == nullptr);
	std::vector<unsigned char> plain = Menu();
	plain[2] = 0;
	plain[3] = 0;
	Check("not a DLGTEMPLATEEX: as it is", Library::Alpha3::Dialog_Template(0x94, plain.data()) == nullptr);

	// The fixed places on a screen 800 wide or more (pixels).
	RectangleStruct rect{-1, -1, -1, -1};
	Check("fixed, 800: the third button", Library::Alpha3::Campaign_Control_Rect(0x94, 0x6EB, 800, &rect)
		&& rect.X == 0x8D && rect.Y == 340 && rect.Width == 0x15C && rect.Height == 0x88);
	Check("fixed, 1024: the Allied button", Library::Alpha3::Campaign_Control_Rect(0x94, 0x6EA, 1024, &rect)
		&& rect.X == 0x8D && rect.Y == 10);
	Check("fixed, 1024: the slider", Library::Alpha3::Campaign_Control_Rect(0x94, 0x50F, 1024, &rect)
		&& rect.X == 0xB1 && rect.Y == 498 && rect.Width == 0x110 && rect.Height == 0x16);
	rect = RectangleStruct{-1, -1, -1, -1};
	Check("fixed: under 800, another dialog or control: gamemd's", !Library::Alpha3::Campaign_Control_Rect(0x94, 0x6EB, 640, &rect)
		&& !Library::Alpha3::Campaign_Control_Rect(0x95, 0x6EB, 800, &rect)
		&& !Library::Alpha3::Campaign_Control_Rect(0x94, 0x455, 800, &rect) && rect.X == -1);

	Library::Clear();
	Check("cleared: no shape", Library::Alpha3::Third_Button_Shape(0x94, 0x6EB) == nullptr);
	Check("cleared: gamemd's places", !Library::Alpha3::Campaign_Control_Rect(0x94, 0x6EA, 800, &rect));
}

} // namespace

int main()
{
	TestMenu();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
