// The edit box and the drop list (wave 14b, lower range): EditClass and
// DropListClass. The input manager's key-to-character look-up (0x54F450,
// the middle range's, converted and separately verified) runs for real on
// an input manager of the test's; the host's ToAscii stand-in
// (Platform::Keyboard_ToAsciiHandler) answers the character and records
// the keys asked.
// VERIFIES 0x4C2FC0
// VERIFIES 0x4C30B0
// VERIFIES 0x4B57D0
// VERIFIES 0x4C3570
// VERIFIES 0x4C3110
// VERIFIES 0x4C3190
// VERIFIES 0x4C30E0
// VERIFIES 0x4B55A0
// VERIFIES 0x4C32A0
// VERIFIES 0x4C32E0
// VERIFIES 0x4C3420
// VERIFIES 0x4B4E10
// VERIFIES 0x4B55F0
// VERIFIES 0x4B4F20
// VERIFIES 0x4B4F40
// VERIFIES 0x4B4F60
// VERIFIES 0x4B4EE0
// VERIFIES 0x4B4F80
// VERIFIES 0x4B50C0
// VERIFIES 0x4B50A0
// VERIFIES 0x4B54E0
// VERIFIES 0x4B4FB0
// VERIFIES 0x4B4FF0
// VERIFIES 0x4B5010
// VERIFIES 0x4B5530
// VERIFIES 0x4B5030
// VERIFIES 0x4B55B0
// VERIFIES 0x4B55D0
// VERIFIES 0x4B5190
// VERIFIES 0x4B51F0
//
// Expected values by hand from the disassembly. The test font: 'A' 5 wide
// (#.#.# / .#.#. / #####, 10 pixels), 'B' 3 wide, '_' 3 wide (its bottom
// row set, 3 pixels), 'X' 4 wide, '1' 1 wide, the space 2 wide and blank;
// one pixel between characters, so "A" measures 6, "AB" 10, "X" 5, "_" 4;
// line height 4.
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "platform/keyboard.h"
#include "ui/droplistclass.h"
#include "ui/editclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "w15a_ownedfont.h"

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

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

bool TextIs(WideChar const * text, char16_t const * expected)
{
	return text != nullptr && std::u16string(text) == expected;
}

// DSurface::Temp: 64 by 48 words for the font; the fills and rectangles
// recorded.
class Canvas : public Surface
{
public:
	static constexpr int W = 64;
	static constexpr int H = 48;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		for (unsigned short & pixel : Pixels) {
			pixel = 0;
		}
		Fills.clear();
		Rects.clear();
	}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return W * 2; }
	int GetBytesPerPixel() const override { return 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned) override
	{
		Fills.push_back(rect);
		return true;
	}
	bool DrawLine(Point2D const *, Point2D const *, unsigned) override { return true; }
	bool DrawRect(RectangleStruct const * rect, unsigned) override
	{
		Rects.push_back(*rect);
		return true;
	}
	bool SetPixel(Point2D const *, unsigned) override { return true; }
	unsigned short At(int x, int y) const { return Pixels[y * W + x]; }
	int Count() const
	{
		int n = 0;
		for (unsigned short pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
	unsigned short Pixels[W * H];
	std::vector<RectangleStruct> Fills;
	std::vector<RectangleStruct> Rects;
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void func_20(RectangleStruct rect) override
	{
		++Hides;
		Hidden = rect;
	}
	void CallFunc10() override { ++Shows; }
	int GetX() const override { return 0; }
	int GetY() const override { return 0; }
	int Hides = 0;
	int Shows = 0;
	RectangleStruct Hidden = {};
};

Canvas * canvas = nullptr;
Mouse * mouse = nullptr;

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[6 * 4] = {
	5, 0xA8, 0x50, 0xF8, // 'A'
	3, 0xE0, 0xA0, 0xE0, // 'B'
	2, 0x00, 0x00, 0x00, // ' '
	3, 0x00, 0x00, 0xE0, // '_'
	4, 0x00, 0x00, 0x00, // 'X'
	1, 0x00, 0x00, 0x00, // '1'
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
	symbols[u' '] = 3;
	symbols[u'_'] = 4;
	symbols[u'X'] = 5;
	symbols[u'1'] = 6;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	font.Color = 0x1234;
}

void Reset()
{
	canvas->Clear();
	mouse->Hides = 0;
	mouse->Shows = 0;
}

unsigned const Alpha = static_cast<unsigned>(EditFlag::Alpha);
unsigned const Digit = static_cast<unsigned>(EditFlag::Digit);
unsigned const Other = static_cast<unsigned>(EditFlag::Other);
unsigned const ToUpper = static_cast<unsigned>(EditFlag::ToUpper);

// --- EditClass ---------------------------------------------------------------

void TestEditConstruct()
{
	WideChar text[16] = u"AB";
	EditClass edit(7, text, 10, 0x105, 10, 20, -1, -1, Alpha | Digit);
	Check("edit: the control", edit.ID == 7 && edit.X == 10 && edit.Y == 20 && edit.Flags == 1 && !edit.IsSticky
		&& edit.SendTo == nullptr);
	Check("edit: the text", edit.Text == text && edit.MaxLength == 9 && edit.Length == 2 && edit.TextFlags == 5
		&& edit.EditFlags == 3 && edit.IsReadOnly == 0 && edit.Color == GadgetClass::GetColorScheme());
	Check("edit: sized to the font and the text", edit.Height == 5 && edit.Width == 16);
	Check("edit: redrawn", edit.NeedsRedraw);
	Check("edit: get text", edit.GetText() == text);

	WideChar empty[8] = {};
	EditClass blank(1, empty, 8, 0, 0, 0, -1, 30, 0);
	Check("empty edit: X for every character plus 2", blank.Width == 42 && blank.Height == 30 && blank.Length == 0);
	EditClass fixed(1, text, 4, 0, 0, 0, 50, 12, 0);
	Check("given size kept", fixed.Width == 50 && fixed.Height == 12 && fixed.MaxLength == 3);

	WideChar other[8] = u"BAB";
	edit.NeedsRedraw = false;
	edit.SetText(other, 5);
	Check("set text", edit.Text == other && edit.MaxLength == 4 && edit.Length == 3 && edit.NeedsRedraw);

	edit.Length = 99;
	edit.SetFocus();
	Check("set focus: the length again, focused", edit.Length == 3 && GadgetClass::Focused == &edit
		&& (edit.Flags & 0x100) != 0);
	edit.Text = nullptr;
	edit.SetFocus();
	Check("set focus without a text: length 0", edit.Length == 0);
	edit.Text = other;
	{
		WideChar mine[4] = u"A";
		EditClass * gone = new EditClass(2, mine, 4, 0, 0, 0, 20, 5, 0);
		gone->SetFocus();
		delete gone;
		Check("destructor: the focus given up", GadgetClass::Focused == nullptr);
	}
	edit.SetFocus();
	edit.KillFocus();
}

void TestEditTyping()
{
	WideChar text[8] = {};
	EditClass edit(7, text, 6, 0, 0, 0, 40, 10, Alpha | Digit | Other);
	Check("0 does nothing", edit.HandleKeyInput(0) && edit.Length == 0);
	Check("backspace on nothing", edit.HandleKeyInput(8) && edit.Length == 0);
	edit.NeedsRedraw = false;
	Check("no leading space", edit.HandleKeyInput(' ') && edit.Length == 0 && !edit.NeedsRedraw);
	Check("A typed", edit.HandleKeyInput('A') && TextIs(text, u"A") && edit.Length == 1 && edit.NeedsRedraw);
	Check("a space after it", edit.HandleKeyInput(' ') && TextIs(text, u"A "));
	Check("a control character refused", edit.HandleKeyInput(1) && TextIs(text, u"A "));
	Check("DEL refused", edit.HandleKeyInput(0x7F) && TextIs(text, u"A "));
	Check("B typed", edit.HandleKeyInput('B') && TextIs(text, u"A B") && edit.Length == 3);
	edit.NeedsRedraw = false;
	Check("backspace", edit.HandleKeyInput(8) && TextIs(text, u"A ") && edit.Length == 2 && edit.NeedsRedraw);
	Check("a negative character has no class", edit.HandleKeyInput(-23) && TextIs(text, u"A "));
	Check("0xE9 is not printable here", edit.HandleKeyInput(0xE9) && TextIs(text, u"A "));
	// MaxLength 5.
	edit.HandleKeyInput('1');
	edit.HandleKeyInput('1');
	edit.HandleKeyInput('1');
	Check("five characters", TextIs(text, u"A 111") && edit.Length == 5);
	Check("the sixth refused", edit.HandleKeyInput('1') && edit.Length == 5);

	// Return gives up the focus and answers false.
	edit.SetFocus();
	Check("return: false", !edit.HandleKeyInput(0x0D) && GadgetClass::Focused == nullptr && edit.Length == 5);

	// The width: "A" is 6, the box 10 wide (8 inside): 'B' (3) would reach
	// 9, '1' (1) reaches 7.
	WideChar narrowText[8] = u"A";
	EditClass narrow(1, narrowText, 8, 0, 0, 0, 10, 5, Alpha | Digit);
	Check("too wide refused", narrow.HandleKeyInput('B') && TextIs(narrowText, u"A"));
	// A character without a glyph has width 0.
	Check("no glyph: width 0", narrow.HandleKeyInput('z') && TextIs(narrowText, u"Az"));
	Check("narrow enough taken", narrow.HandleKeyInput('1') && TextIs(narrowText, u"Az1"));
	Check("the text at 8: even width 0 refused", narrow.HandleKeyInput('y') && TextIs(narrowText, u"Az1"));

	// The classes.
	WideChar classText[8] = u"1";
	EditClass digits(1, classText, 8, 0, 0, 0, 60, 5, Digit);
	digits.Length = 1;
	Check("digits: A refused", digits.HandleKeyInput('A') && TextIs(classText, u"1"));
	Check("digits: ! refused", digits.HandleKeyInput('!') && TextIs(classText, u"1"));
	Check("digits: 5 taken", digits.HandleKeyInput('5') && TextIs(classText, u"15"));
	Check("digits: a space always", digits.HandleKeyInput(' ') && TextIs(classText, u"15 "));
	digits.EditFlags = Alpha | ToUpper;
	Check("upper: a made A", digits.HandleKeyInput('a') && TextIs(classText, u"15 A"));
	Check("upper: 7 refused", digits.HandleKeyInput('7') && TextIs(classText, u"15 A"));
	digits.EditFlags = Alpha;
	Check("alpha: b stays small", digits.HandleKeyInput('b') && TextIs(classText, u"15 Ab"));
	digits.EditFlags = Other;
	Check("other: ! taken", digits.HandleKeyInput('!') && TextIs(classText, u"15 Ab!"));
	Check("other: c refused", digits.HandleKeyInput('c') && TextIs(classText, u"15 Ab!"));
	Check("other: 4 refused", digits.HandleKeyInput('4') && TextIs(classText, u"15 Ab!"));
	digits.EditFlags = ToUpper | Other;
	Check("upper with other: d made D, a letter, refused", digits.HandleKeyInput('d') && TextIs(classText, u"15 Ab!"));
}

// What ToAscii (the host's stand-in) was asked, and the character it
// answers: one character (count 1), or none for 0.
struct Asked
{
	std::vector<unsigned> Keys;
	unsigned char Answer = 0;
	unsigned char const * States = nullptr;
};
Asked asked;

int ToAscii(unsigned key, unsigned, unsigned char const * states, unsigned short * characters, unsigned)
{
	asked.Keys.push_back(key);
	asked.States = states;
	*characters = asked.Answer;
	return asked.Answer != 0 ? 1 : 0;
}

void TestEditAction()
{
	InputManagerClass input;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;
	Platform::Keyboard_ToAsciiHandler = &ToAscii;
	asked = Asked{};
	WideChar text[12] = {};
	EditClass edit(7, text, 12, 0, 0, 0, 60, 10, Alpha | Digit | Other);
	unsigned key = 0x41;

	edit.IsReadOnly = 1;
	Check("read only: nothing", !edit.Action(0x101, &key, KeyModifier::None) && GadgetClass::Focused == nullptr
		&& key == 0x41 && asked.Keys.empty());
	edit.IsReadOnly = 0;

	edit.NeedsRedraw = false;
	key = 0;
	Check("left press: the focus, no event left", !edit.Action(1, &key, KeyModifier::None)
		&& GadgetClass::Focused == &edit && edit.NeedsRedraw && key == 0);

	// Not focused: the key goes on to ControlClass's Action.
	edit.KillFocus();
	key = 0x41;
	Check("unfocused key: the id", edit.Action(0x100, &key, KeyModifier::None) && key == 0x8007 && asked.Keys.empty());

	edit.SetFocus();
	key = 0x1B;
	Check("escape: focus given up, no events", !edit.Action(0x100, &key, KeyModifier::None)
		&& GadgetClass::Focused == nullptr && key == 0x1B && asked.Keys.empty());

	edit.SetFocus();
	key = 0x41;
	asked.Answer = 'a';
	Check("a typed and swallowed", !edit.Action(0x100, &key, KeyModifier::None) && key == 0 && TextIs(text, u"a"));
	Check("the character asked twice of the manager", asked.Keys.size() == 2 && asked.Keys[0] == 0x41
		&& asked.Keys[1] == 0x41 && asked.States == input.Keycodes_b);

	asked.Keys.clear();
	key = 0x1061;
	asked.Answer = '1';
	Check("keypad 1 typed", !edit.Action(0x100, &key, KeyModifier::None) && key == 0 && TextIs(text, u"a1")
		&& asked.Keys.size() == 1);

	asked.Keys.clear();
	key = 0x1062;
	asked.Answer = '2';
	Check("keypad with a release: the bit off, not typed, the id", edit.Action(0x104, &key, KeyModifier::None)
		&& key == 0x8007 && TextIs(text, u"a1") && asked.Keys.size() == 1);

	asked.Keys.clear();
	key = 0x42;
	asked.Answer = 'b';
	Check("a key with a release: not typed, the id", edit.Action(0x140, &key, KeyModifier::None) && key == 0x8007
		&& TextIs(text, u"a1") && asked.Keys.size() == 1);

	asked.Keys.clear();
	key = 0x25;
	asked.Answer = 0;
	Check("no character: swallowed", !edit.Action(0x100, &key, KeyModifier::None) && key == 0 && TextIs(text, u"a1"));
	key = 0x1041;
	asked.Answer = 'a';
	Check("a virtual key that is no digit: swallowed", !edit.Action(0x100, &key, KeyModifier::None) && key == 0
		&& TextIs(text, u"a1"));

	key = 0xE9;
	asked.Answer = 0xE9;
	Check("0xE9: negative the second time, refused, swallowed", !edit.Action(0x100, &key, KeyModifier::None)
		&& key == 0 && TextIs(text, u"a1"));

	key = 8;
	asked.Answer = 8;
	Check("backspace", !edit.Action(0x100, &key, KeyModifier::None) && key == 0 && TextIs(text, u"a"));

	key = 0x0D;
	asked.Answer = 0x0D;
	Check("return: the focus given up, the id reported", edit.Action(0x100, &key, KeyModifier::None) && key == 0x8007
		&& GadgetClass::Focused == nullptr && TextIs(text, u"a"));

	// The manager's own answers, the host not asked: a released key has
	// no character; 0x24 is 8, but only the key 8 itself is a backspace
	// here; 0x23 is a backslash, typed.
	edit.SetFocus();
	asked.Keys.clear();
	key = 0x841;
	asked.Answer = 'z';
	Check("a released key: no character, swallowed", !edit.Action(0x100, &key, KeyModifier::None) && key == 0
		&& TextIs(text, u"a") && asked.Keys.empty());
	key = 0x24;
	Check("0x24: the manager's 8 is no backspace, swallowed", !edit.Action(0x100, &key, KeyModifier::None)
		&& key == 0 && TextIs(text, u"a") && asked.Keys.empty());
	key = 0x23;
	Check("0x23: the manager's backslash typed", !edit.Action(0x100, &key, KeyModifier::None) && key == 0
		&& TextIs(text, u"a\\") && asked.Keys.empty());
	edit.KillFocus();

	Platform::Keyboard_ToAsciiHandler = nullptr;
	InputManagerClass::Instance = savedInput;
}

void TestEditDraw()
{
	WideChar text[8] = u"A";
	EditClass box(3, text, 10, 0, 4, 5, 30, 8, Alpha);
	Reset();
	Check("draw: drawn", box.Draw(false));
	Check("draw: the cursor hidden over the box and shown", mouse->Hides == 1 && mouse->Shows == 1
		&& Same(mouse->Hidden, RectangleStruct{4, 5, 30, 8}));
	Check("draw: a box of style 4 over it", !canvas->Fills.empty() && Same(canvas->Fills[0], RectangleStruct{4, 5, 30, 8})
		&& !canvas->Rects.empty() && Same(canvas->Rects[0], RectangleStruct{4, 5, 30, 8}));
	Check("draw: the text one pixel inside, no cursor", canvas->At(5, 6) != 0 && canvas->Count() == 10);
	Reset();
	Check("draw: not again", !box.Draw(false) && mouse->Hides == 0);

	box.SetFocus();
	Reset();
	box.Draw(true);
	Check("focused: the cursor after the text", canvas->Count() == 13 && canvas->At(11, 8) != 0
		&& canvas->At(13, 8) != 0 && canvas->At(14, 8) == 0);
	// No room: "A" (6) and "_" (4) reach the width less 2.
	box.Width = 12;
	Reset();
	box.DrawText(text);
	Check("focused, no room: no cursor", canvas->Count() == 10);
	box.Width = 13;
	Reset();
	box.DrawText(text);
	Check("focused, room: the cursor", canvas->Count() == 13);
	// Full: as long as MaxLength.
	box.MaxLength = 1;
	Reset();
	box.DrawText(text);
	Check("focused, full: no cursor", canvas->Count() == 10);
	box.KillFocus();
}

// --- DropListClass ---------------------------------------------------------

SHPStruct upShape{0, 8, 6, 1};
SHPStruct downShape{0, 10, 5, 1};
WideChar const alpha[] = u"Alpha";
WideChar const bravo[] = u"Bravo";
WideChar const charlie[] = u"Charlie";

void TestDropList()
{
	WideChar text[16] = u"Q";
	DropListClass drop(9, text, 12, 0x105, 20, 30, 50, 40, &upShape, &downShape);
	Check("drop: the box", drop.ID == 9 && drop.X == 20 && drop.Y == 30 && drop.Width == 50 && drop.Height == 5
		&& drop.Flags == 1 && drop.TextFlags == 5 && drop.EditFlags == 7 && drop.MaxLength == 11 && drop.Length == 1);
	Check("drop: folded up", !drop.bool_48 && drop.SomeHeight == 40);
	Check("drop: the button at the right edge", drop.SomeButton.X == 70 && drop.SomeButton.Y == 30
		&& drop.SomeButton.ID == 0 && drop.SomeButton.ShapeData == &downShape && drop.SomeButton.Width == 10
		&& drop.SomeButton.Height == 5 && drop.SomeButton.SendTo == &drop);
	Check("drop: the list under it", drop.List.ID == 0 && drop.List.X == 20 && drop.List.Y == 35
		&& drop.List.Width == 60 && drop.List.Height == 40 && drop.List.TextFlags == 0x105
		&& drop.List.SendTo == &drop && drop.List.UpButton.ShapeData == &upShape);

	drop.NeedsRedraw = false;
	Check("add item: its index", drop.AddItem(alpha) == 0 && TextIs(text, u"Alpha") && drop.NeedsRedraw);
	Check("add item: padded", text[5] == 0 && text[10] == 0);
	drop.AddItem(bravo);
	Check("add item: the text follows", drop.AddItem(charlie) == 2 && TextIs(text, u"Charlie"));
	Check("count and items", drop.GetCount() == 3 && drop.GetItem(1) == bravo && drop.CurrentIndex() == 0
		&& drop.CurrentItem() == alpha);
	drop.SetSelectedIndex(1);
	Check("select 1", drop.List.SelectedIndex == 1 && TextIs(text, u"Bravo") && drop.CurrentItem() == bravo);
	drop.SetSelectedIndex(3);
	Check("select past the end: no text", text[0] == 0 && drop.List.SelectedIndex == 1);
	drop.SetSelectedIndex(1);
	drop.SetSelectedIndex(-1);
	Check("select -1: no text", text[0] == 0);
	drop.SetSelectedItem(u"charlie");
	Check("select by text", drop.List.SelectedIndex == 2 && TextIs(text, u"Charlie"));
	drop.SetSelectedItem(u"none");
	drop.SetSelectedItem(nullptr);
	Check("select a missing text", drop.List.SelectedIndex == 2 && TextIs(text, u"Charlie"));

	// Links. Quirk kept: LinkClass's Add, AddTail and AddHead take the
	// box out first through slot 9, which takes the button out again.
	ControlClass anchor(2, 0, 0, 1, 1, 0u, false);
	Check("add: anchor, box", drop.Add(anchor) == &anchor && anchor.Next == &drop && drop.Next == nullptr
		&& drop.SomeButton.Prev == nullptr && drop.SomeButton.Next == nullptr);
	drop.Remove();
	Check("add at the tail: anchor, box", drop.AddTail(anchor) == &anchor && anchor.Next == &drop
		&& drop.Next == nullptr && drop.SomeButton.Prev == nullptr);
	drop.Remove();
	Check("add at the head: box, anchor", drop.AddHead(anchor) == &drop && drop.Next == &anchor
		&& anchor.Next == nullptr && drop.SomeButton.Next == nullptr);
	drop.Remove();
	drop.Add(anchor);

	// The button drops the list down and folds it up.
	unsigned key = 0;
	drop.List.NeedsRedraw = false;
	drop.PeerToPeer(4, &key, &drop.SomeButton);
	Check("button: dropped down", drop.bool_48 && drop.List.X == 20 && drop.List.Y == 48 && drop.List.Width == 50
		&& drop.List.Height == 40 && drop.List.NeedsRedraw && key == 0);
	Check("button: the list after the head", anchor.Next == &drop.List && drop.List.Next == &drop);
	drop.PeerToPeer(4, &key, &drop.SomeButton);
	Check("button: folded up, the id", !drop.bool_48 && anchor.Next == &drop && drop.List.Prev == nullptr
		&& key == 0x8009);
	key = 0;
	drop.PeerToPeer(1, &key, &drop.SomeButton);
	Check("button: a press does nothing", !drop.bool_48 && key == 0);
	drop.PeerToPeer(4, &key, &anchor);
	Check("another gadget: nothing", !drop.bool_48 && key == 0);
	text[0] = 0;
	drop.NeedsRedraw = false;
	drop.PeerToPeer(1, &key, &drop.List);
	Check("the list: its line copied, the id", TextIs(text, u"Charlie") && drop.NeedsRedraw && key == 0x8009);

	// Expand and Collapse; KillFocus only folds up.
	drop.Expand();
	Check("expand", drop.bool_48 && anchor.Next == &drop.List && drop.List.Y == 48);
	drop.Expand();
	Check("expand again: nothing", drop.bool_48 && anchor.Next == &drop.List);
	drop.Collapse();
	Check("collapse", !drop.bool_48 && anchor.Next == &drop);
	drop.Collapse();
	drop.Expand();
	GadgetClass::Focused = &drop;
	drop.KillFocus();
	Check("kill focus: folded, the focus kept", !drop.bool_48 && GadgetClass::Focused == &drop);
	GadgetClass::Focused = nullptr;

	// Remove and Zap fold the list up first.
	drop.Expand();
	drop.Remove();
	Check("remove: folded, the anchor alone", !drop.bool_48 && anchor.Next == nullptr && drop.Prev == nullptr
		&& drop.List.Prev == nullptr);
	drop.Add(anchor);
	drop.Expand();
	drop.Zap();
	Check("zap: folded, cut loose", !drop.bool_48 && drop.Next == nullptr && drop.Prev == nullptr
		&& drop.List.Next == nullptr && drop.List.Prev == nullptr);
	anchor.Zap();

	// SetPosition: ListClass's moves only its scroll bar.
	drop.SetPosition(100, 200);
	Check("set position", drop.X == 100 && drop.Y == 200 && drop.SomeButton.X == 150 && drop.SomeButton.Y == 200
		&& drop.List.UpButton.Y == 205 && drop.List.X == 20);

	// The destructor gives up the focus.
	{
		WideChar mine[8] = u"";
		DropListClass * gone = new DropListClass(1, mine, 8, 0, 0, 0, 30, 20, &upShape, &downShape);
		gone->SetFocus();
		delete gone;
		Check("drop destructor: the focus given up", GadgetClass::Focused == nullptr);
	}
}

} // namespace

int main()
{
	Canvas surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	canvas = &surface;
	Mouse pointer;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &pointer;
	mouse = &pointer;
	BitFont font;
	MakeFont(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;

	ColorScheme * const scheme = new ColorScheme();
	// Named, as every scheme of the game is (the executable hands each
	// listed name to _stricmp), and not the gadgets' "Grey".
	scheme->ID = strdup("Plain");
	ColorScheme * const gadgets = ColorScheme::Array.Items[GadgetClass::GetColorScheme()];
	gadgets->BaseColor = ColorStruct{0, 0, 255};
	static unsigned short boxWords[16];
	for (int i = 0; i < 16; ++i) {
		boxWords[i] = static_cast<unsigned short>(0x200 + i);
	}
	gadgets->unknown_31C = 1;
	gadgets->unknown_320 = 2;
	gadgets->unknown_324 = 3;
	gadgets->unknown_328 = 4;
	gadgets->unknown_32C = 5;
	BytePalette palette = {};
	LightConvertClass * const boxConvert
		= new LightConvertClass(&palette, &palette, &surface, 1000, 1000, 1000, false, nullptr, 1);
	void * const savedBoxData = boxConvert->PaletteData;
	int const savedBoxBytes = boxConvert->BytesPerPixel;
	boxConvert->PaletteData = boxWords;
	boxConvert->BytesPerPixel = 2;
	LightConvertClass * const savedLight = gadgets->LightConvert;
	gadgets->LightConvert = boxConvert;

	TestEditConstruct();
	TestEditTyping();
	TestEditAction();
	TestEditDraw();
	TestDropList();

	boxConvert->PaletteData = savedBoxData;
	boxConvert->BytesPerPixel = savedBoxBytes;
	gadgets->LightConvert = savedLight;
	delete boxConvert;
	delete scheme;
	BitFont::Instance = savedFont;
	WWMouseClass::Instance = savedMouse;
	DSurface::Temp = savedTemp;
	GadgetClass::Focused = nullptr;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w14l_editclass_test: all passed\n");
	return 0;
}
