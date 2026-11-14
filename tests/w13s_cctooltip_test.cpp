// The game's tool tip manager (wave 13a, surface pass): CCToolTip's
// placement of a tip (Update) with the sidebar on either side, its taking
// away (MarkToRedraw), Draw and DrawText (seen as the rectangles filled
// and outlined on the composite and sidebar surfaces and the text handed
// to BitText::DrawText, a seam) and the text lookup (a seam).
// VERIFIES 0x478BA0
// VERIFIES 0x478DB0
// VERIFIES 0x478E10
// VERIFIES 0x478E30
// VERIFIES 0x479050
//
// Expected values by hand from the disassembly. The one font measure the
// placement depends on (the wrapped text) is taken from the converted
// BitFont::GetTextDimension, not under test here.
#include "bitfont/bitfont.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "runtime/pending.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/cctooltip.h"
#include "ui/wwmouseclass.h"

#include <algorithm>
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

struct Rect
{
	int X, Y, Width, Height;
	bool operator==(Rect const & other) const
	{
		return X == other.X && Y == other.Y && Width == other.Width && Height == other.Height;
	}
};

Rect Of(RectangleStruct const & rect)
{
	return Rect{rect.X, rect.Y, rect.Width, rect.Height};
}

struct Painted
{
	Rect Where;
	unsigned Color;
	bool Outline;
};

// The composite and sidebar surfaces: record fills (slot 5) and outlines
// (slot 22).
struct Recorder : Surface
{
	Recorder(int width, int height) : Surface(width, height) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Paints.push_back(Painted{Of(rect), color, false});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Paints.push_back(Painted{Of(*rect), color, true});
		return true;
	}
	// BitText::DrawText locks the surface it draws on (slot 23); the font
	// has no glyphs then, so nothing is written.
	void * Lock(int, int) override
	{
		++Locks;
		return nullptr;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return 2; }
	std::vector<Painted> Paints;
	int Locks = 0;
	int Unlocks = 0;
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	int GetRefCount() const override { return Count; }
	int Count = 0;
};

// The two surfaces text may go on; DrawText (0x434CD0, real since wave
// 13b) locks the one it draws on, notes the text's x as the font's line
// start and unlocks it.
Recorder * surfaces[2] = {nullptr, nullptr};

int Texts()
{
	return surfaces[0]->Locks + surfaces[1]->Locks;
}

void ClearTexts()
{
	for (Recorder * surface : surfaces) {
		surface->Locks = 0;
		surface->Unlocks = 0;
	}
}

void Sides(bool right)
{
	GameOptionsClass::Instance.SidebarMode = right;
	if (right) {
		DSurface::ViewBounds = RectangleStruct{0, 0, 600, 400};
		DSurface::SidebarBounds = RectangleStruct{600, 0, 168, 400};
	} else {
		DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 400};
		DSurface::ViewBounds = RectangleStruct{168, 0, 632, 400};
	}
}

bool Placed(CCToolTip & tips, RectangleStruct from, Rect expected)
{
	ToolTipManagerData data = {};
	data.Dimension = from;
	return tips.Update(data) && Of(data.Dimension) == expected;
}

// A font of 'a' (4 wide) and ' ' (3 wide), one pixel apart, lines 5 high.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char glyphs[2 * 4] = {4, 0, 0, 0, 3, 0, 0, 0};
BitFont::InternalData data{};

void Update(CCToolTip & tips, Mouse & mouse, BitFont & font)
{
	BitFont::Instance = &font; // no glyphs yet: every measure is 0 by 0
	Sides(true);
	ToolTipManagerData hidden = {};
	hidden.Dimension = RectangleStruct{1, 2, 3, 4};
	mouse.Count = -1;
	Check("hidden cursor", !tips.Update(hidden) && Of(hidden.Dimension) == Rect{1, 2, 3, 4});
	mouse.Count = 0;

	// Within the view: 4 by 3 at least, 16 below.
	CCToolTip::SidebarDirty = false;
	Check("view", Placed(tips, {100, 50, 0, 0}, {100, 66, 4, 3}) && !CCToolTip::SidebarDirty);
	// Past the view's right and bottom edges: moved left, and above.
	Check("view corner", Placed(tips, {598, 395, 10, 2}, {590, 392, 10, 3}));
	// At the view's right edge it is still the view.
	Check("view edge", Placed(tips, {600, 10, 0, 0}, {596, 26, 4, 3}) && !CCToolTip::SidebarDirty);
	// Over the sidebar.
	Check("sidebar", Placed(tips, {700, 10, 0, 0}, {700, 26, 4, 3}) && CCToolTip::SidebarDirty);
	Check("sidebar right edge", Placed(tips, {766, 10, 0, 0}, {764, 26, 4, 3}));

	// Beside the gadget.
	ToolTip tip;
	tip.Unknown_18 = true;
	tips.CurrentToolTip = &tip;
	tip.Bounds = RectangleStruct{100, 300, 40, 20};
	Check("beside, left and below the middle", Placed(tips, {0, 0, 0, 0}, {135, 302, 4, 3}));
	tip.Bounds = RectangleStruct{500, 50, 40, 20};
	Check("beside, right and above the middle", Placed(tips, {0, 0, 0, 0}, {501, 65, 4, 3}));
	tip.Bounds = RectangleStruct{2, -30, 1, 1};
	Check("beside, kept in", Placed(tips, {0, 0, 0, 0}, {0, 0, 4, 3}));
	tip.Bounds = RectangleStruct{650, 10, 20, 20};
	Check("beside, in the sidebar", Placed(tips, {700, 0, 0, 0}, {665, 25, 4, 3}));
	tip.Unknown_18 = false;
	Check("tip without the flag", Placed(tips, {100, 50, 0, 0}, {100, 66, 4, 3}));
	tips.CurrentToolTip = nullptr;

	// The sidebar on the left.
	Sides(false);
	CCToolTip::SidebarDirty = false;
	Check("left view", Placed(tips, {300, 10, 0, 0}, {300, 26, 4, 3}) && !CCToolTip::SidebarDirty);
	Check("left sidebar edge", Placed(tips, {168, 10, 0, 0}, {164, 26, 4, 3}) && CCToolTip::SidebarDirty);

	// The second measure, at the area's width less 4 (30 then 26 for a
	// sidebar 30 wide): the text wraps once more there.
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	data.SymbolDataSize = 4;
	data.FontHeight = 5;
	data.SymbolTable = symbols.data();
	data.Bitmaps = glyphs;
	font.InternalPTR = &data;
	font.GlyphRowBytes = 1;
	font.LineHeight = 5;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	Sides(true);
	DSurface::SidebarBounds = RectangleStruct{600, 0, 30, 400};
	WideChar const words[] = u"aaaaa a aaaa";
	int w30 = 0;
	int h30 = 0;
	int w26 = 0;
	int h26 = 0;
	font.GetTextDimension(words, &w30, &h30, 30);
	font.GetTextDimension(words, &w26, &h26, 26);
	Check("the text wraps more at 26", h26 > h30);
	// The text measures 29 wide at 30 (33 with the margin, past the
	// area's width), so it is measured again at 26: three lines instead of
	// two, and the height grows; it ends 13 past the area's right edge.
	ToolTipManagerData wide = {};
	wide.Dimension = RectangleStruct{610, 0, 0, 0};
	for (int i = 0; words[i] != 0; ++i) {
		wide.HelpText[i] = words[i];
	}
	tips.Update(wide);
	Check("two measures", w30 + 4 >= 30 && wide.Dimension.Width == w30 + 4 && w26 + 4 < w30 + 4
		&& wide.Dimension.Height == h26 + 3 && wide.Dimension.X == 610 - (610 - 600 - 30 + w30 + 4));
	// A short text: one measure at 30.
	ToolTipManagerData narrow = {};
	narrow.Dimension = RectangleStruct{610, 0, 0, 0};
	narrow.HelpText[0] = u'a';
	int w1 = 0;
	int h1 = 0;
	font.GetTextDimension(narrow.HelpText, &w1, &h1, 30);
	tips.Update(narrow);
	Check("one measure", narrow.Dimension.Width == w1 + 4 && narrow.Dimension.Height == h1 + 3
		&& narrow.Dimension.X == 610);
	font.InternalPTR = nullptr;
}

void Paint(CCToolTip & tips, Recorder & composite, Recorder & sidebar, BitFont & font)
{
	auto reset = [&]() {
		composite.Paints.clear();
		sidebar.Paints.clear();
		ClearTexts();
		SidebarClass::ActiveStripChanged = false;
	};
	// The font's bounds are the box, cut to the surface when DrawText
	// locks it (BitFont::Lock).
	auto drawn = [&](Recorder & on, Rect box, unsigned color) {
		return on.Paints.size() == 2 && on.Paints[0].Where == box && on.Paints[0].Color == 0
			&& !on.Paints[0].Outline && on.Paints[1].Where == box && on.Paints[1].Color == color
			&& on.Paints[1].Outline && Texts() == 1 && on.Locks == 1 && on.Unlocks == 1
			&& font.field_20 == box.X + 4 && font.pGraphBuffer == nullptr && font.field_41 && font.Bounds.Left == box.X && font.Bounds.Top == box.Y
			&& font.Bounds.Right == std::min(box.X + box.Width, on.GetWidth() - 1)
			&& font.Bounds.Bottom == std::min(box.Y + box.Height, on.GetHeight() - 1)
			&& font.Color == color;
	};
	// 0x80, 0x40, 0x20 at 5:6:5.
	CCToolTip::ToolTipTextColor = ColorStruct{0x80, 0x40, 0x20};
	unsigned const color = 0x8000 | 0x200 | 4;
	ToolTipManagerData data = {};

	Sides(true);
	reset();
	data.Dimension = RectangleStruct{100, 50, 20, 10};
	tips.FullRedraw = false;
	tips.DrawText(data);
	Check("view text", drawn(composite, {100, 50, 8, 4}, color) && sidebar.Paints.empty()
		&& !SidebarClass::ActiveStripChanged);
	reset();
	data.Dimension = RectangleStruct{636, 50, 20, 10};
	tips.DrawText(data);
	Check("sidebar without full redraw", composite.Paints.empty() && sidebar.Paints.empty() && Texts() == 0);
	tips.FullRedraw = true;
	tips.DrawText(data);
	Check("sidebar text", drawn(sidebar, {36, 50, 8, 4}, color) && SidebarClass::ActiveStripChanged);
	reset();
	data.Dimension = RectangleStruct{590, 50, 20, 10};
	tips.DrawText(data);
	Check("across the edge", Texts() == 0 && composite.Paints.empty() && sidebar.Paints.empty());
	reset();
	data.Dimension = RectangleStruct{765, 50, 0, 0};
	tips.DrawText(data);
	Check("kept on the surface", drawn(sidebar, {160, 50, 8, 4}, color));

	Sides(false);
	reset();
	tips.FullRedraw = false;
	data.Dimension = RectangleStruct{300, 50, 10, 10};
	tips.DrawText(data);
	Check("left view text", drawn(composite, {132, 50, 8, 4}, color) && !SidebarClass::ActiveStripChanged);
	reset();
	data.Dimension = RectangleStruct{100, 50, 10, 10};
	tips.DrawText(data);
	Check("left sidebar without full redraw", Texts() == 0);
	tips.FullRedraw = true;
	tips.DrawText(data);
	Check("left sidebar text", drawn(sidebar, {100, 50, 8, 4}, color) && SidebarClass::ActiveStripChanged);
	reset();
	data.Dimension = RectangleStruct{160, 50, 10, 10};
	tips.DrawText(data);
	Check("left across the edge", Texts() == 0);
	reset();
	Surface * const saved = DSurface::Composite;
	DSurface::Composite = nullptr;
	data.Dimension = RectangleStruct{300, 50, 10, 10};
	tips.DrawText(data);
	Check("no surface", Texts() == 0);
	DSurface::Composite = saved;
}

void Others(CCToolTip & tips, Mouse & mouse, Recorder & composite)
{
	// MarkToRedraw.
	Sides(true);
	ToolTip tip;
	tips.CurrentToolTip = &tip;
	tips.CurrentToolTipData.Dimension = RectangleStruct{1, 2, 3, 4};
	ToolTipManagerData data = {};
	data.Dimension = RectangleStruct{599, 0, 0, 0};
	CCToolTip::SidebarDirty = false;
	SidebarClass::CameosChanged = false;
	tips.MarkToRedraw(data);
	Check("taken away in the view", !CCToolTip::SidebarDirty && !SidebarClass::CameosChanged
		&& tips.CurrentToolTip == nullptr && Of(tips.CurrentToolTipData.Dimension) == Rect{0, 0, 0, 0});
	data.Dimension.X = 600;
	tips.MarkToRedraw(data);
	Check("taken away at the edge", CCToolTip::SidebarDirty && SidebarClass::CameosChanged);
	Sides(false);
	CCToolTip::SidebarDirty = false;
	SidebarClass::CameosChanged = false;
	data.Dimension.X = 169;
	tips.MarkToRedraw(data);
	Check("left, in the view", !CCToolTip::SidebarDirty && !SidebarClass::CameosChanged);
	data.Dimension.X = 168;
	tips.MarkToRedraw(data);
	Check("left, the sidebar's edge", CCToolTip::SidebarDirty && SidebarClass::CameosChanged);

	// GetToolTipText. DisplayClass::GetToolTip (0x6D1800, real since wave
	// 13b) asks the sidebar layer of the map object (0x6AC210, real since
	// wave 14a): gadget 203 is the first tab button (enabled), whose tip is
	// the string table's "Tip:Tab1"; nobody knows gadget 9.
	static CSFLabel label{};
	std::strcpy(label.Name, "Tip:Tab1");
	label.NumValues = 1;
	label.FirstValueIndex = 0;
	static WideChar hello[] = u"hi";
	static WideChar * values[1] = {hello};
	static char * extras[1] = {nullptr};
	StringTable::Labels = &label;
	StringTable::LabelCount = 1;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	mouse.Count = -2;
	Check("text while hidden", tips.GetToolTipText(203) == nullptr);
	mouse.Count = 0;
	Check("text", tips.GetToolTipText(203) == hello);
	Check("text: an id nobody knows", tips.GetToolTipText(9) == nullptr);

	// Draw: with the flag, no lookup; without it, Process looks the tip up
	// (through slot 5), places it (slot 1) and draws it (slot 4).
	Sides(true);
	composite.Paints.clear();
	ClearTexts();
	tips.CurrentToolTip = nullptr;
	tips.Draw(true);
	Check("draw on the sidebar", tips.FullRedraw && Texts() == 0);
	ToolTip shown;
	shown.GadgetID = 203;
	tips.CurrentToolTip = &shown;
	tips.CurrentMousePosition = Point2D{100, 50};
	tips.Draw(false);
	Check("draw", !tips.FullRedraw && tips.CurrentToolTipData.HelpText[0] == u'h'
		&& Of(tips.CurrentToolTipData.Dimension) == Rect{100, 66, 4, 3} && Texts() == 1
		&& composite.Paints.size() == 2 && composite.Paints[0].Where == Rect{100, 66, 8, 4});
	tips.CurrentToolTip = nullptr;
	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
}

} // namespace

int main()
{
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	Recorder composite(640, 400);
	Recorder sidebar(168, 400);
	Surface * const savedComposite = DSurface::Composite;
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Composite = &composite;
	DSurface::Sidebar = &sidebar;
	BitFont * const savedFont = BitFont::Instance;
	BitFont font;
	BitFont::Instance = &font;
	surfaces[0] = &composite;
	surfaces[1] = &sidebar;

	CCToolTip tips{};
	Update(tips, mouse, font);
	Paint(tips, composite, sidebar, font);
	Others(tips, mouse, composite);

	BitFont::Instance = savedFont;
	DSurface::Composite = savedComposite;
	DSurface::Sidebar = savedSidebar;
	WWMouseClass::Instance = savedMouse;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w13s_cctooltip_test: all passed\n");
	return 0;
}
