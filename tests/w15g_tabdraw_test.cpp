// The map object's tab layer drawn (wave 15g): the tab bar's background
// (TabClass::DrawBarBackground), the credits counter (TabDataClass::Draw),
// the tab and command bar (TabClass::Draw), the sidebar layer
// (SidebarClass::Draw) and its copy to the screen (SidebarClass::
// BlitSidebar), on the wave 10a world. Expected values by hand from the
// disassembly. The pieces are ShapeSpy sprites (each call one run, read
// back with its shape, frame, pixel and palette entry), on two spied
// screens: the sidebar surface and DSurface::Temp. The counter's text is
// read from the sidebar's pixels with the made-up font of the wave 10l
// test ('A' 5 wide with 10 pixels set, 'B' 3 wide with 8, a bar 1 wide
// with 3, one pixel between glyphs; the digits drawn with those glyphs);
// its colour packed 5-6-5 (pure red 0xF800). The tick sound is heard
// through the converted sound system (an event of the sound's description
// at half volume, panning 0x2000). The radar's drawing (RadarClass::Draw
// 0x653100, converted in wave 18b) runs on the quiet radar of
// tests/w18u_radarspy.h, which records each call; in Armageddon mode it
// returns at once (no call seen) and clears the radar's request, which the
// test then sets again. A full radar draw ends with the repair and sell
// buttons, so the sell button with a shape is drawn a second time onto the
// sidebar surface by the power layer. StripClass::Draw (0x6A9540)
// runs since wave 15b: each strip may draw and has nothing listed or
// asked for, so one draws (its unknown_50 takes its unknown_4C) only when
// SidebarClass::Draw forces it.
// VERIFIES 0x6D0E60
// VERIFIES 0x4A2370
// VERIFIES 0x6D0A20
// VERIFIES 0x6A6C30
// VERIFIES 0x6A70E0
#include "w10a_world.h"
#include "w12u_shapespy.h"
#include "w18u_radarspy.h"
#include "w15a_ownedfont.h"

#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "platform/windowops.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

using ShapeSpy::Drawn;
using ShapeSpy::Sprite;

// What happened, in order: R the radar seam, T the tool tip manager drew,
// M the mouse was drawn into a surface, C a copy to the screen.
std::string order;

std::vector<bool> radars;

// Readies the four strips of the map object to tell whether one drew
// (StripClass::Draw, wave 15b): each may draw, lists nothing, has no
// redraw of its own asked for and its unknown_4C is 0x100 plus its index,
// unknown_50 0. Nothing is drawn by such a strip.
void ArmStrips()
{
	for (int i = 0; i < 4; ++i) {
		StripClass & strip = TabClass::Instance.Tabs[i];
		strip.AllowedToDraw = true;
		strip.NeedsRedraw = false;
		strip.CameoCount = 0;
		strip.unknown_3F = 0;
		strip.unknown_4C = 0x100u + static_cast<unsigned>(i);
		strip.unknown_50 = 0;
	}
}

// Which strip drew since ArmStrips (its unknown_50 took its unknown_4C):
// its index; -1 for none, -2 for more than one.
int DrewStrip()
{
	int drew = -1;
	for (int i = 0; i < 4; ++i) {
		StripClass const & strip = TabClass::Instance.Tabs[i];
		if (strip.unknown_50 == strip.unknown_4C) {
			drew = drew == -1 ? i : -2;
		}
	}
	return drew;
}

// The strips back to drawing nothing.
void DisarmStrips()
{
	for (StripClass & strip : TabClass::Instance.Tabs) {
		strip.AllowedToDraw = false;
		strip.unknown_4C = 0;
		strip.unknown_50 = 0;
	}
}

// The primary surface: its copies (slot 2) recorded.
struct Copy
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool First;
	bool Second;
};

class Screen final : public Surface
{
public:
	Screen() : Surface(800, 600) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool first,
		bool second) override
	{
		Copies.push_back(Copy{*to, source, *from, first, second});
		order += 'C';
		return true;
	}
	std::vector<Copy> Copies;
};

// The mouse: where it is (XY1) and what it was drawn into (slot 15).
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void func_3C(Surface * surface, bool alternate) override
	{
		Into.push_back(surface);
		Alternate = alternate;
		order += 'M';
	}
	std::vector<Surface *> Into;
	bool Alternate = false;
};

// The game's tool tip manager: its draws (slot 3) recorded.
struct Tips : ToolTipManager
{
	void Draw(bool onSidebar) override
	{
		Asked.push_back(onSidebar);
		order += 'T';
	}
	std::vector<bool> Asked;
};

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// The calls drawn on `spy`'s screen, in order.
std::vector<Drawn> On(ShapeSpy::Spy & spy)
{
	std::vector<Drawn> on;
	for (Drawn const & drawn : spy.Draws()) {
		if (drawn.Target != nullptr) {
			on.push_back(drawn);
		}
	}
	return on;
}

// A run of `sprite`'s frame `frame` that starts at pixel (x, y) (every
// piece here is drawn from its corner, the bounds at the surface's).
bool Is(Drawn const & drawn, Sprite & sprite, int frame, int x, int y)
{
	return drawn.Shape == sprite.Get() && drawn.Frame == frame && drawn.Pixel.X == x && drawn.Pixel.Y == y;
}

// The font: 'A' (glyph 1), 'B' (glyph 2) and a bar (glyph 3).
unsigned char bitmaps[3 * 4] = {
	5, 0xA8, 0x50, 0xF8,
	3, 0xE0, 0xA0, 0xE0,
	1, 0x80, 0x80, 0x80,
};
std::vector<unsigned short> symbols(0x10000, 0);
BitFont::InternalData fontData{};

void Make_Font(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	// '9' 10 pixels, '7' and '5' 8, ':' 3.
	symbols[u'9'] = 1;
	symbols[u'7'] = 2;
	symbols[u'5'] = 2;
	symbols[u':'] = 3;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	font.Color = 0x1234;
}

// The sidebar surface's pixels.
unsigned short * Pixels(ShapeSpy::Spy & spy)
{
	return static_cast<unsigned short *>(spy.Screen.Buffer.Block);
}

void Blank(ShapeSpy::Spy & spy)
{
	std::memset(spy.Screen.Buffer.Block, 0, ShapeSpy::Spy::Width * ShapeSpy::Spy::Height * 2);
}

int CountColour(ShapeSpy::Spy & spy, unsigned short colour)
{
	int n = 0;
	unsigned short const * const pixels = Pixels(spy);
	for (int i = 0; i < ShapeSpy::Spy::Width * ShapeSpy::Spy::Height; ++i) {
		n += pixels[i] == colour;
	}
	return n;
}

unsigned short At(ShapeSpy::Spy & spy, int x, int y)
{
	return Pixels(spy)[y * ShapeSpy::Spy::Width + x];
}

unsigned long long Clock()
{
	return 1000;
}

// The newest sound event (the end of the event list), null for none.
AudioEventTag * NewestEvent()
{
	AudioListNode * const last = AudioEventTag::List.Prev;
	return last == &AudioEventTag::List ? nullptr : static_cast<AudioEventTag *>(last);
}

// ---- TabClass::DrawBarBackground and TabDataClass::Draw ---------------

void TestCounter(ShapeSpy::Spy & side, ShapeSpy::Spy & temp, ShapeSpy::Palette & palette, World & world)
{
	Sprite bar(60, 20, 1, 4);
	side.Watch(bar);
	temp.Watch(bar);
	TabClass::unknown_B0FB08 = bar.Get();

	// 0x6D0E60: the bar's background at the sidebar surface's corner,
	// through the sidebar palette with flags 0.
	side.Clear();
	SidebarClass::ActiveStripChanged = false;
	TabClass::DrawBarBackground();
	std::vector<Drawn> drawn = On(side);
	Check("bar background: one piece at the corner", drawn.size() == 1 && Is(drawn[0], bar, 0, 0, 0)
		&& drawn[0].Convert == palette.Get() && drawn[0].Entry == palette.EntryFor(0) && drawn[0].Length == 4);
	Check("bar background: nothing on Temp", On(temp).empty());
	Check("bar background: the sidebar to the screen", SidebarClass::ActiveStripChanged);

	// The font, the colour (pure red, 5-6-5) and the sounds.
	BitFont font;
	Make_Font(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	TabClass::unknown_B0FA1C = ColorStruct{255, 0, 0};
	unsigned short const red = 0xF800;

	Game::AudioGetTimeCallback = &Clock;
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(8, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
	AudioEventClassTag::List.InitHead();
	int const firstSound = VocClass::Array.Count;
	VocClass * const rise = new VocClass("CreditsUp");
	VocClass * const fall = new VocClass("CreditsDown");
	world.Rules.CreditTicks.AddItem(firstSound);
	world.Rules.CreditTicks.AddItem(firstSound + 1);
	VocClass::VoicesEnabled = true;

	static HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::CurrentPlayer = &player;
	HouseClass::Observer = nullptr;

	// Neither forced nor asked for: nothing, the flags kept.
	TabDataClass data;
	data.LastValue = 77;
	data.ValueChanged = true;
	side.Clear();
	Blank(side);
	data.Draw(false);
	Check("counter: not asked for, nothing", On(side).empty() && CountColour(side, red) == 0 && data.ValueChanged
		&& AudioEventTag::Count == 0);

	// Asked for (NeedsRedraw), the value risen: the first tick, the
	// background, "77" centred at half the surface's width (toward zero), 2
	// down.
	data.NeedsRedraw = true;
	data.ValueIncreased = true;
	SidebarClass::ActiveStripChanged = false;
	data.Draw(false);
	AudioEventTag * event = NewestEvent();
	Check("counter: the first tick", AudioEventTag::Count == 1 && event != nullptr && event->Type == rise->EventClass
		&& event->Levels.Volume.Current == 0x20000000 && event->Levels.Pan.Target == 0x20000000);
	drawn = On(side);
	Check("counter: the background", drawn.size() == 1 && Is(drawn[0], bar, 0, 0, 0) && SidebarClass::ActiveStripChanged);
	int const width77 = font.GetTextWidth(u"77", 0);
	int const left77 = ShapeSpy::Spy::Width / 2 - width77 / 2;
	Check("counter: the money", CountColour(side, red) == 16 && At(side, left77, 2) == red && At(side, left77 - 1, 2) == 0);
	Check("counter: the flags cleared", !data.NeedsRedraw && !data.ValueChanged && data.LastValue == 77);

	// Forced, the value fallen: the second tick.
	data.ValueChanged = true;
	data.ValueIncreased = false;
	side.Clear();
	Blank(side);
	data.Draw(true);
	event = NewestEvent();
	Check("counter: the second tick", AudioEventTag::Count == 2 && event != nullptr && event->Type == fall->EventClass);
	Check("counter: forced, drawn", On(side).size() == 1 && CountColour(side, red) == 16 && !data.ValueChanged);

	// Unchanged: no tick. Changed with one tick listed: none either.
	data.ValueChanged = false;
	data.Draw(true);
	Check("counter: unchanged, silent", AudioEventTag::Count == 2);
	world.Rules.CreditTicks.Count = 1;
	data.ValueChanged = true;
	data.Draw(true);
	Check("counter: one tick listed, silent", AudioEventTag::Count == 2 && !data.ValueChanged);
	world.Rules.CreditTicks.Count = 2;

	// The observer: seconds of game time, TXT_TIME_FORMAT_HOURS (here
	// "%d:%d:%d") with hours, minutes and seconds; no tick.
	static CSFLabel label{};
	std::strcpy(label.Name, "TXT_TIME_FORMAT_HOURS");
	label.NumValues = 1;
	label.FirstValueIndex = 0;
	static WideChar format[] = u"%d:%d:%d";
	static WideChar * values[1] = {format};
	static char * extras[1] = {nullptr};
	StringTable::Labels = &label;
	StringTable::LabelCount = 1;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::IsLoaded = true;
	HouseClass::Observer = &player;
	data.LastValue = 7 * 3600 + 7 * 60 + 7;
	data.ValueChanged = true;
	data.NeedsRedraw = true;
	side.Clear();
	Blank(side);
	data.Draw(false);
	drawn = On(side);
	int const width777 = font.GetTextWidth(u"7:7:7", 0);
	int const left777 = ShapeSpy::Spy::Width / 2 - width777 / 2;
	Check("observer: 7:7:7", CountColour(side, red) == 3 * 8 + 2 * 3 && At(side, left777, 2) == red
		&& At(side, left777 - 1, 2) == 0);
	Check("observer: the background, no tick, the flags cleared", drawn.size() == 1 && Is(drawn[0], bar, 0, 0, 0)
		&& AudioEventTag::Count == 2 && !data.NeedsRedraw && !data.ValueChanged);
	// 99 hours are shown as they are.
	data.LastValue = 99 * 3600 + 7 * 60 + 7;
	Blank(side);
	data.Draw(true);
	Check("observer: 99:7:7", CountColour(side, red) == 2 * 10 + 2 * 8 + 2 * 3);
	// Past 99 hours: 99:59:59.
	data.LastValue = 100 * 3600;
	Blank(side);
	data.Draw(true);
	Check("observer: at most 99:59:59", CountColour(side, red) == 4 * 10 + 2 * 8 + 2 * 3);

	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	StringTable::IsLoaded = false;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	VocClass::VoicesEnabled = false;
	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = nullptr;
	AudioEventTag::List.InitHead();
	AudioEventTag::Count = 0;
	AudioEventTag::Ready = 0;
	AudioController::SystemStarted = 0;
	Game::AudioGetTimeCallback = nullptr;
	world.Rules.CreditTicks.Clear();
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
	BitFont::Instance = savedFont;
	TabClass::unknown_B0FB08 = nullptr;
}

// ---- TabClass::Draw ---------------------------------------------------

void TestTabBar(ShapeSpy::Spy & side, ShapeSpy::Spy & temp, ShapeSpy::Palette & palette, Mouse & mouse)
{
	TabClass & tab = TabClass::Instance;
	tab.IsSidebarActive = false;
	tab.ActiveTabIndex = 1;
	tab.SidebarNeedsRedraw = false;
	tab.SidebarBackgroundNeedsRedraw = false;

	RectangleStruct strip{0, 700, 600, 32};
	RectangleStruct open{500, 702, 20, 30};
	RectangleStruct closed{580, 704, 20, 28};
	RectangleStruct first{100, 690, 30, 20};
	RectangleStruct end{400, 0, 8, 8};
	DisplayClass::BottomStripRect = &strip;
	TabClass::unknown_B0FC60 = &open;
	TabClass::unknown_B0FC64 = &closed;
	TabClass::unknown_B0FC68 = &first;
	TabClass::unknown_B0FC6C = &end;
	TabClass::unknown_B0F9E4 = 3;

	Sprite bar(60, 20, 1, 4);
	Sprite stripArt(600, 32, 1, 5);
	Sprite thumbArt(20, 30, 1, 6);
	Sprite pieceArt(30, 20, 1, 7);
	Sprite endArt(8, 8, 1, 3);
	Sprite command(20, 20, 4, 2);
	Sprite openButton(16, 16, 2, 2);
	Sprite closedButton(16, 16, 2, 3);
	for (Sprite * sprite : {&bar, &stripArt, &thumbArt, &pieceArt, &endArt, &command, &openButton, &closedButton}) {
		side.Watch(*sprite);
		temp.Watch(*sprite);
	}
	TabClass::unknown_B0FB08 = bar.Get();
	TabClass::unknown_B0FA3C = stripArt.Get();
	TabClass::unknown_B0FA90 = thumbArt.Get();
	TabClass::unknown_B0FAA8 = pieceArt.Get();
	TabClass::unknown_B0FABC = endArt.Get();

	// Two slots name buttons: 3 (with a shape) and 7 (without).
	int savedSlots[ShapeButtonClass::SlotCount];
	std::memcpy(savedSlots, ShapeButtonClass::ButtonSlots, sizeof savedSlots);
	for (int & slot : ShapeButtonClass::ButtonSlots) {
		slot = -1;
	}
	ShapeButtonClass::ButtonSlots[0] = 3;
	ShapeButtonClass::ButtonSlots[1] = 7;
	ShapeButtonClass & withShape = ShapeButtonClass::Buttons[3];
	ShapeButtonClass & noShape = ShapeButtonClass::Buttons[7];
	withShape.ShapeData = command.Get();
	withShape.Drawer = palette.Get();
	withShape.X = 250;
	withShape.Y = 705;
	ShapeButtonClass & openThumb = InitialValues::g_b0ccb0;
	ShapeButtonClass & closedThumb = InitialValues::g_b0cc40;
	openThumb.ShapeData = openButton.Get();
	openThumb.Drawer = palette.Get();
	openThumb.X = 510;
	openThumb.Y = 703;
	closedThumb.ShapeData = closedButton.Get();
	closedThumb.Drawer = palette.Get();
	closedThumb.X = 590;
	closedThumb.Y = 706;

	Surface * const screen = DSurface::Temp;
	BSurface other1(4, 4);
	BSurface other2(4, 4);
	BSurface other3(4, 4);
	BSurface other4(4, 4);

	// Forced, the thumb open: the bar and the counter's background on the
	// sidebar surface; on Temp the strip, the open thumb's piece, three
	// pieces from unknown_B0FC68 along the strip's row, the command button
	// with a shape, the end piece (on the strip's row, the last piece's)
	// and the open thumb.
	tab.ThumbActive = true;
	tab.MissionTimerPinged = false;
	tab.unknown_byte_5546 = false;
	TabClass::SurfaceCount = 3;
	side.Clear();
	ArmStrips();
	radars.clear();
	tab.Draw(true);
	std::vector<Drawn> onSide = On(side);
	std::vector<Drawn> onTemp = On(temp);
	Check("tab bar: the bar and the counter's background", onSide.size() == 2 && Is(onSide[0], bar, 0, 0, 0)
		&& Is(onSide[1], bar, 0, 0, 0) && onSide[0].Entry == palette.EntryFor(0));
	Check("tab bar, open: eight pieces", onTemp.size() == 8);
	if (onTemp.size() == 8) {
		Check("tab bar, open: the strip", Is(onTemp[0], stripArt, 0, 0, 700) && onTemp[0].Entry == palette.EntryFor(0)
			&& onTemp[0].Convert == palette.Get());
		Check("tab bar, open: the open thumb's piece", Is(onTemp[1], thumbArt, 0, 500, 702));
		Check("tab bar, open: the pieces", Is(onTemp[2], pieceArt, 0, 100, 700) && Is(onTemp[3], pieceArt, 0, 130, 700)
			&& Is(onTemp[4], pieceArt, 0, 160, 700));
		Check("tab bar, open: the command button", Is(onTemp[5], command, 0, 250, 705));
		Check("tab bar, open: the end piece on the strip's row", Is(onTemp[6], endArt, 0, 400, 700));
		Check("tab bar, open: the open thumb", Is(onTemp[7], openButton, 0, 510, 703));
	}
	Check("tab bar, open: the command button's drawn flag cleared", !withShape.IsDrawn && openThumb.IsDrawn);
	Check("tab bar, open: drawn, the history Temp alone", tab.unknown_byte_5546 && !tab.MissionTimerPinged
		&& TabClass::SurfaceCount == 1 && TabClass::SurfaceHistory[0] == screen);
	Check("tab bar: the sidebar layer drew (the showing strip not forced, the radar's seam with full)",
		DrewStrip() == -1 && radars.size() == 1 && radars[0]);

	// The mission timer pinged, the thumb closed: the closed thumb's
	// piece, no pieces and no command buttons, the end piece on the closed
	// thumb's row, the closed thumb. The ping is cleared.
	tab.ThumbActive = false;
	tab.MissionTimerPinged = true;
	openThumb.IsDrawn = false;
	side.Clear();
	ArmStrips();
	radars.clear();
	tab.Draw(false);
	onTemp = On(temp);
	Check("tab bar, closed: four pieces", onTemp.size() == 4 && Is(onTemp[0], stripArt, 0, 0, 700)
		&& Is(onTemp[1], thumbArt, 0, 580, 704) && Is(onTemp[2], endArt, 0, 400, 704)
		&& Is(onTemp[3], closedButton, 0, 590, 706));
	Check("tab bar, closed: the ping cleared", !tab.MissionTimerPinged && tab.unknown_byte_5546
		&& TabClass::SurfaceCount == 1 && TabClass::SurfaceHistory[0] == screen && !openThumb.IsDrawn);
	Check("tab bar, closed: the sidebar layer not forced", radars.size() == 1 && !radars[0]);

	// Nothing new, the mouse away from the strip, Temp in the history: the
	// bar and the counter only.
	tab.ThumbActive = true;
	TabClass::MouseInBottomStrip = false;
	mouse.XY1 = Point2D{5, 5};
	side.Clear();
	tab.Draw(false);
	Check("tab bar, idle: the bar and the counter only", On(side).size() == 2 && On(temp).empty()
		&& !tab.unknown_byte_5546 && TabClass::SurfaceCount == 1 && TabClass::LastMouse.X == 5
		&& TabClass::LastMouse.Y == 5);

	// The mouse comes into the strip: drawn.
	mouse.XY1 = Point2D{50, 710};
	side.Clear();
	tab.Draw(false);
	Check("tab bar: the mouse came in", On(temp).size() == 8 && TabClass::MouseInBottomStrip && tab.unknown_byte_5546
		&& TabClass::SurfaceCount == 1);
	// It stays: not drawn.
	side.Clear();
	tab.Draw(false);
	Check("tab bar: the mouse stayed", On(temp).empty() && TabClass::MouseInBottomStrip && !tab.unknown_byte_5546);
	// It moves within: drawn.
	mouse.XY1 = Point2D{51, 710};
	side.Clear();
	tab.Draw(false);
	Check("tab bar: the mouse moved within", On(temp).size() == 8);
	// It leaves (the strip's right edge is outside): drawn.
	mouse.XY1 = Point2D{600, 710};
	side.Clear();
	tab.Draw(false);
	Check("tab bar: the mouse left", On(temp).size() == 8 && !TabClass::MouseInBottomStrip);
	// Away it stays: not drawn.
	side.Clear();
	tab.Draw(false);
	Check("tab bar: the mouse stayed away", On(temp).empty());

	// Temp is not in the history: drawn, Temp put in front.
	TabClass::SurfaceCount = 1;
	TabClass::SurfaceHistory[0] = &other1;
	side.Clear();
	tab.Draw(false);
	Check("tab bar: a new surface", On(temp).size() == 8 && TabClass::SurfaceCount == 2
		&& TabClass::SurfaceHistory[0] == screen && TabClass::SurfaceHistory[1] == &other1);
	// Four at most: the oldest goes.
	TabClass::SurfaceCount = 4;
	TabClass::SurfaceHistory[0] = &other1;
	TabClass::SurfaceHistory[1] = &other2;
	TabClass::SurfaceHistory[2] = &other3;
	TabClass::SurfaceHistory[3] = &other4;
	side.Clear();
	tab.Draw(false);
	Check("tab bar: four surfaces at most", TabClass::SurfaceCount == 4 && TabClass::SurfaceHistory[0] == screen
		&& TabClass::SurfaceHistory[1] == &other1 && TabClass::SurfaceHistory[2] == &other2
		&& TabClass::SurfaceHistory[3] == &other3);
	// Temp further down the history: not drawn.
	side.Clear();
	TabClass::SurfaceHistory[0] = &other4;
	TabClass::SurfaceHistory[2] = screen;
	tab.Draw(false);
	Check("tab bar: Temp anywhere in the history", On(temp).empty() && TabClass::SurfaceCount == 4);

	// A command button drawn since (even one without a shape): drawn, the
	// history emptied first; that button keeps its flag (only buttons with
	// a shape are cleared).
	TabClass::SurfaceCount = 2;
	TabClass::SurfaceHistory[0] = screen;
	TabClass::SurfaceHistory[1] = &other1;
	noShape.IsDrawn = true;
	side.Clear();
	tab.Draw(false);
	Check("tab bar: a command button drawn since", On(temp).size() == 8 && TabClass::SurfaceCount == 1
		&& TabClass::SurfaceHistory[0] == screen && noShape.IsDrawn);
	noShape.IsDrawn = false;

	// The strip piece is cut at the strip's width from the surface's
	// left, not at the strip's right edge.
	strip = RectangleStruct{10, 700, 14, 32};
	side.Clear();
	tab.Draw(true);
	onTemp = On(temp);
	Check("tab bar: the strip piece cut to the strip's width", !onTemp.empty() && Is(onTemp[0], stripArt, 0, 10, 700)
		&& onTemp[0].Length == 4);
	strip = RectangleStruct{0, 700, 600, 32};

	// Armageddon: nothing drawn, the drawn flag kept; the sidebar layer
	// still runs.
	Unsorted::ArmageddonMode = true;
	tab.unknown_byte_5546 = true;
	TabClass::SurfaceCount = 3;
	side.Clear();
	ArmStrips();
	radars.clear();
	tab.Draw(true);
	// The radar's Draw ran (its request cleared) and drew nothing.
	Check("tab bar, Armageddon: nothing drawn", On(side).empty() && On(temp).empty() && tab.unknown_byte_5546
		&& TabClass::SurfaceCount == 0 && DrewStrip() == -1 && radars.empty()
		&& !RadarClass::Instance.unknown_bool_14D9);
	RadarClass::Instance.unknown_bool_14D9 = true; // W18uRadar::Spy::Rearm
	Unsorted::ArmageddonMode = false;

	std::memcpy(ShapeButtonClass::ButtonSlots, savedSlots, sizeof savedSlots);
	withShape.ShapeData = nullptr;
	openThumb.ShapeData = nullptr;
	closedThumb.ShapeData = nullptr;
	openThumb.IsDrawn = false;
	closedThumb.IsDrawn = false;
	TabClass::unknown_B0FB08 = nullptr;
	TabClass::unknown_B0FA3C = nullptr;
	TabClass::unknown_B0FA90 = nullptr;
	TabClass::unknown_B0FAA8 = nullptr;
	TabClass::unknown_B0FABC = nullptr;
	TabClass::unknown_B0FC60 = nullptr;
	TabClass::unknown_B0FC64 = nullptr;
	TabClass::unknown_B0FC68 = nullptr;
	TabClass::unknown_B0FC6C = nullptr;
	TabClass::unknown_B0F9E4 = 0;
	TabClass::SurfaceCount = 0;
	DisplayClass::BottomStripRect = nullptr;
}

// ---- SidebarClass::Draw -----------------------------------------------

void TestSidebar(ShapeSpy::Spy & side, ShapeSpy::Spy & temp, ShapeSpy::Palette & palette, Mouse & mouse,
	Screen & primary, World & world)
{
	TabClass & tab = TabClass::Instance;
	tab.IsSidebarActive = true;
	tab.ActiveTabIndex = 2;
	tab.unknown_bool_53A8 = false;
	SidebarClass::StripTop = 100;
	DSurface::SidebarBounds = RectangleStruct{0, 16, 168, 260};
	world.Scenario.PlayerSideIndex = 0;

	Sprite top(168, 16, 1, 3);
	Sprite row(168, 50, 1, 4);
	Sprite bottom(168, 20, 1, 5);
	Sprite under(168, 10, 1, 6);
	Sprite over1(168, 30, 2, 2);
	Sprite over2(168, 30, 2, 3);
	Sprite over3(168, 30, 2, 4);
	Sprite tabArt(30, 20, 4, 2);
	Sprite sellArt(30, 20, 4, 3);
	for (Sprite * sprite : {&top, &row, &bottom, &under, &over1, &over2, &over3, &tabArt, &sellArt}) {
		side.Watch(*sprite);
		temp.Watch(*sprite);
	}
	void * savedGDI[3] = {SidebarClass::GDIShapes[0], SidebarClass::GDIShapes[1], SidebarClass::GDIShapes[2]};
	SidebarClass::GDIShapes[0] = top.Get();
	SidebarClass::GDIShapes[1] = row.Get();
	SidebarClass::GDIShapes[2] = bottom.Get();
	SidebarClass::unknown_B0B474 = under.Get();
	SidebarClass::unknown_B0B478 = over1.Get();
	SidebarClass::unknown_B0B47C = over2.Get();
	SidebarClass::unknown_B0B480 = over3.Get();
	tab.unknown_5398 = 1;
	tab.unknown_5394 = 1;
	ShapeButtonClass & firstTab = SidebarClass::TabButtons[0];
	firstTab.ShapeData = tabArt.Get();
	firstTab.Drawer = palette.Get();
	firstTab.X = 20;
	firstTab.Y = 40;
	ShapeButtonClass & sell = InitialValues::g_b07df8;
	sell.ShapeData = sellArt.Get();
	sell.Drawer = palette.Get();
	sell.X = 30;
	sell.Y = 8;
	Tips tips{};
	ToolTipManager::GameInstance = &tips;
	Game::IsActive = true;
	Game::ScenarioStarted = true;
	GameOptionsClass::Instance.SidebarMode = false;
	Surface * const screen = DSurface::Temp;

	// The background asked for (the Allied side): the top piece at the
	// sidebar's top, two rows ((260 - 100 - 26 + 16 - 7) / 50) from StripTop,
	// the bottom piece and the piece under it, the sell button (forced by the
	// background), the tab with a shape (always forced), the three pieces
	// over the strips at frame 1; all on the sidebar surface, Temp being it
	// meanwhile. Then the strip, the power layer (the radar, forced by the
	// background: its full draw ends with the sell button again), the tool
	// tips, the whole surface to the screen.
	RadarClass::Instance.unknown_rect_120C = RectangleStruct{1, 2, 3, 4};
	tab.SidebarBackgroundNeedsRedraw = true;
	tab.SidebarNeedsRedraw = false;
	SidebarClass::ActiveStripChanged = false;
	side.Clear();
	order.clear();
	ArmStrips();
	radars.clear();
	primary.Copies.clear();
	mouse.Into.clear();
	tab.SidebarClass::Draw(false);
	std::vector<Drawn> onSide = On(side);
	Check("sidebar: eleven pieces on the sidebar", onSide.size() == 11);
	if (onSide.size() == 11) {
		Check("sidebar: the top", Is(onSide[0], top, 0, 0, 16) && onSide[0].Entry == palette.EntryFor(0x400)
			&& onSide[0].Convert == palette.Get());
		Check("sidebar: two rows", Is(onSide[1], row, 0, 0, 100) && Is(onSide[2], row, 0, 0, 150));
		Check("sidebar: the bottom and under it", Is(onSide[3], bottom, 0, 0, 200) && Is(onSide[4], under, 0, 0, 220));
		Check("sidebar: the sell button, then the tab", Is(onSide[5], sellArt, 0, 30, 8) && Is(onSide[6], tabArt, 0, 20, 40)
			&& onSide[5].Entry == palette.EntryFor(0));
		Check("sidebar: the pieces over the strips", Is(onSide[7], over1, 1, 0, 100) && Is(onSide[8], over2, 1, 0, 100)
			&& Is(onSide[9], over3, 1, 0, 100) && onSide[7].Entry == palette.EntryFor(0x400));
		Check("sidebar: the radar's sell button", Is(onSide[10], sellArt, 0, 30, 8));
	}
	Check("sidebar: nothing on Temp, Temp given back", On(temp).empty() && DSurface::Temp == screen);
	Check("sidebar: the order", order == "RTMC");
	Check("sidebar: the showing strip, forced by the background flag", DrewStrip() == 2);
	Check("sidebar: the power layer forced", radars.size() == 1 && radars[0]);
	Check("sidebar: the tips on the sidebar", tips.Asked.size() == 1 && tips.Asked[0]);
	Check("sidebar: the whole surface to the screen", primary.Copies.size() == 1
		&& Same(primary.Copies[0].To, 0, 0, 1024, 768) && Same(primary.Copies[0].From, 0, 0, 1024, 768)
		&& primary.Copies[0].Source == &side.Screen && mouse.Into.size() == 1 && mouse.Into[0] == &side.Screen);
	Check("sidebar: the requests and the drawn flags cleared", !tab.SidebarBackgroundNeedsRedraw
		&& !tab.SidebarNeedsRedraw && !SidebarClass::ActiveStripChanged && !sell.IsDrawn && !firstTab.IsDrawn);
	Check("sidebar: the radar's rectangle emptied", Same(RadarClass::Instance.unknown_rect_120C, 0, 0, 0, 0));

	// The other sides leave less room under the strips: three rows.
	world.Scenario.PlayerSideIndex = 1;
	tab.SidebarBackgroundNeedsRedraw = true;
	tab.unknown_5398 = 0;
	side.Clear();
	tab.SidebarClass::Draw(false);
	onSide = On(side);
	Check("sidebar, Soviet: three rows", onSide.size() == 9 && Is(onSide[3], row, 0, 0, 200)
		&& Is(onSide[4], bottom, 0, 0, 250) && Is(onSide[5], under, 0, 0, 270) && Is(onSide[8], sellArt, 0, 30, 8));
	world.Scenario.PlayerSideIndex = 0;

	// Only the sidebar asked for: no background; the sell button is not
	// forced (not drawn by the sidebar), the tab is; the radar's full draw
	// draws the sell button.
	tab.SidebarNeedsRedraw = true;
	side.Clear();
	order.clear();
	ArmStrips();
	radars.clear();
	primary.Copies.clear();
	tab.SidebarClass::Draw(false);
	onSide = On(side);
	Check("sidebar, redraw: the tab, the radar's sell button", onSide.size() == 2 && Is(onSide[0], tabArt, 0, 20, 40)
		&& Is(onSide[1], sellArt, 0, 30, 8));
	Check("sidebar, redraw: the strip not forced, the power layer is", DrewStrip() == -1
		&& radars.size() == 1 && radars[0] && order == "RTMC" && primary.Copies.size() == 1);

	// Nothing asked for: nothing drawn, nothing copied.
	side.Clear();
	order.clear();
	radars.clear();
	primary.Copies.clear();
	tab.SidebarClass::Draw(false);
	Check("sidebar, idle: nothing", On(side).empty() && order == "RT" && !radars[0] && primary.Copies.empty());
	// A button drawn since: the sidebar goes to the screen, the flag
	// cleared.
	SidebarClass::TabButtons[3].IsDrawn = true;
	order.clear();
	primary.Copies.clear();
	tab.SidebarClass::Draw(false);
	Check("sidebar, a button drawn since: to the screen", order == "RTMC" && primary.Copies.size() == 1
		&& !SidebarClass::TabButtons[3].IsDrawn);

	// Armageddon: no pieces; the background request still sends the
	// sidebar to the screen. The radar's Draw returns at once (no call
	// seen), its request cleared.
	Unsorted::ArmageddonMode = true;
	tab.SidebarBackgroundNeedsRedraw = true;
	side.Clear();
	order.clear();
	primary.Copies.clear();
	tab.SidebarClass::Draw(false);
	Check("sidebar, Armageddon: no pieces", On(side).empty() && order == "TMC" && primary.Copies.size() == 1
		&& !tab.SidebarBackgroundNeedsRedraw && !RadarClass::Instance.unknown_bool_14D9);
	RadarClass::Instance.unknown_bool_14D9 = true; // W18uRadar::Spy::Rearm
	Unsorted::ArmageddonMode = false;

	// Hidden, without tool tips: nothing drawn or copied but the radar's
	// sell button (onto the sidebar surface all the same); the strip and
	// the power layer still asked, the requests cleared.
	tab.IsSidebarActive = false;
	ToolTipManager::GameInstance = nullptr;
	tab.SidebarBackgroundNeedsRedraw = true;
	side.Clear();
	order.clear();
	ArmStrips();
	radars.clear();
	primary.Copies.clear();
	tab.SidebarClass::Draw(false);
	onSide = On(side);
	Check("sidebar, hidden: the radar's sell button only", onSide.size() == 1 && Is(onSide[0], sellArt, 0, 30, 8)
		&& order == "R" && DrewStrip() == 2
		&& radars.size() == 1 && radars[0] && !tab.SidebarBackgroundNeedsRedraw && !SidebarClass::ActiveStripChanged);

	SidebarClass::GDIShapes[0] = savedGDI[0];
	SidebarClass::GDIShapes[1] = savedGDI[1];
	SidebarClass::GDIShapes[2] = savedGDI[2];
	SidebarClass::unknown_B0B474 = nullptr;
	SidebarClass::unknown_B0B478 = nullptr;
	SidebarClass::unknown_B0B47C = nullptr;
	SidebarClass::unknown_B0B480 = nullptr;
	tab.unknown_5398 = 0;
	tab.unknown_5394 = 0;
	firstTab.ShapeData = nullptr;
	sell.ShapeData = nullptr;
	SidebarClass::StripTop = 0;
}

// ---- SidebarClass::BlitSidebar ----------------------------------------

int ClientRect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{5, 7, 805, 607};
	return 1;
}

int ToScreen(void *, Point2D * point)
{
	point->X += 100;
	point->Y += 50;
	return 1;
}

void TestBlit(Mouse & mouse, Screen & primary)
{
	TabClass & tab = TabClass::Instance;
	BSurface panel(168, 600);
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &panel;
	DSurface::SidebarBounds = RectangleStruct{0, 16, 168, 500};
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	GameOptionsClass::Instance.SidebarMode = true;
	RectangleStruct & radar = RadarClass::Instance.unknown_rect_120C;
	radar = RectangleStruct{0, 0, 0, 0};
	auto reset = [&]() {
		primary.Copies.clear();
		mouse.Into.clear();
		mouse.Alternate = false;
		order.clear();
		MapClass::SidebarCursorPending = false;
	};

	// Hidden, the game inactive, the scenario not started: nothing, the
	// strip flag cleared.
	tab.IsSidebarActive = false;
	Game::IsActive = true;
	Game::ScenarioStarted = true;
	SidebarClass::ActiveStripChanged = true;
	reset();
	tab.BlitSidebar(true);
	Check("blit: hidden", order.empty() && !SidebarClass::ActiveStripChanged && !MapClass::SidebarCursorPending);
	tab.IsSidebarActive = true;
	Game::IsActive = false;
	SidebarClass::ActiveStripChanged = true;
	tab.BlitSidebar(true);
	Check("blit: the game inactive", order.empty() && !SidebarClass::ActiveStripChanged);
	Game::IsActive = true;
	Game::ScenarioStarted = false;
	tab.BlitSidebar(true);
	Check("blit: the scenario not started", order.empty());
	Game::ScenarioStarted = true;

	// Nothing changed, the radar's rectangle empty, the top not asked for:
	// nothing (the mouse is not drawn).
	tab.unknown_bool_53A8 = false;
	reset();
	tab.BlitSidebar(false);
	Check("blit: nothing to do", order.empty() && !MapClass::SidebarCursorPending);
	// The top asked for: the mouse drawn in, the top 16 rows, right of the
	// view (the sidebar on the right).
	tab.unknown_bool_53A8 = true;
	reset();
	tab.BlitSidebar(false);
	Check("blit: the top rows", order == "MC" && mouse.Into[0] == &panel && mouse.Alternate
		&& Same(primary.Copies[0].To, 640, 0, 168, 16) && Same(primary.Copies[0].From, 0, 0, 168, 16)
		&& primary.Copies[0].Source == &panel && !primary.Copies[0].First && primary.Copies[0].Second);
	Check("blit: the top rows taken, the cursor pending", !tab.unknown_bool_53A8 && MapClass::SidebarCursorPending
		&& !SidebarClass::ActiveStripChanged);

	// The radar's rectangle drawn: it alone.
	radar = RectangleStruct{10, 20, 30, 40};
	reset();
	tab.BlitSidebar(false);
	Check("blit: the radar's rectangle", order == "MC" && Same(primary.Copies[0].To, 650, 20, 30, 40)
		&& Same(primary.Copies[0].From, 10, 20, 30, 40) && MapClass::SidebarCursorPending
		&& !SidebarClass::ActiveStripChanged);
	// With the strip changed: the whole surface.
	SidebarClass::ActiveStripChanged = true;
	reset();
	tab.BlitSidebar(false);
	Check("blit: the strip changed, the radar's rectangle drawn: the whole", order == "MC"
		&& Same(primary.Copies[0].To, 640, 0, 168, 600) && Same(primary.Copies[0].From, 0, 0, 168, 600)
		&& !SidebarClass::ActiveStripChanged);
	radar = RectangleStruct{0, 0, 0, 0};

	// The strip changed, the radar's rectangle empty, not full: the top
	// rows when asked for, then the rows from the sidebar's top down
	// (SidebarBounds.Height of them taken, the surface's height less the
	// offset given).
	SidebarClass::ActiveStripChanged = true;
	tab.unknown_bool_53A8 = true;
	reset();
	tab.BlitSidebar(false);
	Check("blit: the top and the strips", order == "MCC" && Same(primary.Copies[0].To, 640, 0, 168, 16)
		&& Same(primary.Copies[1].To, 640, 16, 168, 584) && Same(primary.Copies[1].From, 0, 16, 168, 500)
		&& !tab.unknown_bool_53A8 && MapClass::SidebarCursorPending && !SidebarClass::ActiveStripChanged);
	SidebarClass::ActiveStripChanged = true;
	reset();
	tab.BlitSidebar(false);
	Check("blit: the strips alone", order == "MC" && Same(primary.Copies[0].To, 640, 16, 168, 584));

	// Full: the whole surface.
	tab.unknown_bool_53A8 = true;
	reset();
	tab.BlitSidebar(true);
	Check("blit: full, the whole", order == "MC" && Same(primary.Copies[0].To, 640, 0, 168, 600)
		&& Same(primary.Copies[0].From, 0, 0, 168, 600) && tab.unknown_bool_53A8 && !SidebarClass::ActiveStripChanged);

	// The sidebar on the left; the window's client corner on the screen.
	GameOptionsClass::Instance.SidebarMode = false;
	Platform::ClientRectHandler = &ClientRect;
	Platform::ClientToScreenHandler = &ToScreen;
	reset();
	tab.BlitSidebar(true);
	Check("blit: at the client corner", Same(primary.Copies[0].To, 105, 57, 168, 600));
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;

	tab.IsSidebarActive = false;
	tab.unknown_bool_53A8 = false;
	MapClass::SidebarCursorPending = false;
	Game::IsActive = false;
	Game::ScenarioStarted = false;
	DSurface::Sidebar = savedSidebar;
}

} // namespace

int main()
{
	World world;
	{
		ShapeSpy::Spy side;
		ShapeSpy::Spy temp;
		ShapeSpy::Palette palette;
		Screen primary;
		Mouse mouse;
		Surface * const savedSidebar = DSurface::Sidebar;
		Surface * const savedPrimary = DSurface::Primary;
		ConvertClass * const savedPal = FileSystem::SIDEBAR_PAL;
		WWMouseClass * const savedMouse = WWMouseClass::Instance;
		ToolTipManager * const savedTips = ToolTipManager::GameInstance;
		RectangleStruct const savedBounds = DSurface::SidebarBounds;
		DSurface::Sidebar = &side.Screen;
		DSurface::Primary = &primary;
		FileSystem::SIDEBAR_PAL = palette.Get();
		WWMouseClass::Instance = &mouse;
		ToolTipManager::GameInstance = nullptr;
		{
			W18uRadar::Spy radarSpy([](bool full) {
				radars.push_back(full);
				order += 'R';
			});
			TestCounter(side, temp, palette, world);
			// The game always has a font (the executable measures the
			// counter text through BitFont::Instance unchecked): an empty
			// one (no font data, no default glyph) for the rest, so the
			// counter text measures 0 and draws nothing.
			BitFont emptyFont;
			BitFont * const savedFont = BitFont::Instance;
			BitFont::Instance = &emptyFont;
			TestTabBar(side, temp, palette, mouse);
			TestSidebar(side, temp, palette, mouse, primary, world);
			TestBlit(mouse, primary);
			DisarmStrips();
			BitFont::Instance = savedFont;
		}
		DSurface::Sidebar = savedSidebar;
		DSurface::Primary = savedPrimary;
		FileSystem::SIDEBAR_PAL = savedPal;
		WWMouseClass::Instance = savedMouse;
		ToolTipManager::GameInstance = savedTips;
		DSurface::SidebarBounds = savedBounds;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
