// The beacons' art and drawing (wave 17a): BeaconManagerClass::LoadArt,
// BeaconClass::Draw and BeaconClass::DrawRadar. Expected values by hand
// from the disassembly; the beacon's client point (TacticalClass::
// CoordsToClient), the text's size (BitFont::GetTextDimension) and the
// house colour (HsvColor::ToRgb) are asked of the converted functions here
// too. The beacon shapes themselves are null here (CC_Draw_Shape draws
// nothing for a null shape), so where a shape would be drawn is not
// checked; the text is read back with tests/w15a_textspy.h.
// VERIFIES 0x4309D0
// VERIFIES 0x430250
// VERIFIES 0x430650
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "messagelist/messagelistclass.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "runtime/color.h"
#include "tactical/tacticalclass.h"
#include "w15a_textspy.h"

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

// A shape file's header: type 0, width, height, frames (and nothing more:
// LoadArt reads only these).
void WriteShape(char const * name, short width, short height, short frames)
{
	short const header[8] = {0, width, height, frames, 0, 0, 0, 0};
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(header, sizeof header, 1, file);
		std::fclose(file);
	}
}

void TestLoadArt()
{
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	std::remove("PBEACON.SHP");
	std::remove("RDRBEACN.SHP");
	manager.BeaconSize = Point2D{-1, -1};
	manager.BeaconFrameCount = -1;
	manager.RadarBeaconSize = Point2D{-1, -1};
	manager.RadarBeaconFrameCount = -1;
	manager.RadarBeaconAnimPeriod = -1;
	manager.LoadArt();
	Check("art: none, both null", BeaconManagerClass::BeaconArt == nullptr && BeaconManagerClass::RadarBeaconArt == nullptr);
	Check("art: none, the sizes left", manager.BeaconSize.X == -1 && manager.BeaconFrameCount == -1
		&& manager.RadarBeaconSize.Y == -1 && manager.RadarBeaconAnimPeriod == -1);

	WriteShape("PBEACON.SHP", 40, 30, 12);
	manager.LoadArt();
	Check("art: the beacon only", BeaconManagerClass::BeaconArt != nullptr && BeaconManagerClass::RadarBeaconArt == nullptr
		&& manager.BeaconSize.X == 40 && manager.BeaconSize.Y == 30 && manager.BeaconFrameCount == 12
		&& manager.RadarBeaconFrameCount == -1);

	WriteShape("RDRBEACN.SHP", 10, -8, 6);
	manager.LoadArt();
	Check("art: both", BeaconManagerClass::BeaconArt != nullptr && BeaconManagerClass::RadarBeaconArt != nullptr);
	Check("art: the radar beacon, the period four frames each", manager.RadarBeaconSize.X == 10
		&& manager.RadarBeaconSize.Y == -8 && manager.RadarBeaconFrameCount == 6 && manager.RadarBeaconAnimPeriod == 24);
	std::remove("PBEACON.SHP");
	std::remove("RDRBEACN.SHP");
	BeaconManagerClass::BeaconArt = nullptr;
	BeaconManagerClass::RadarBeaconArt = nullptr;
}

// A house of colour scheme `scheme` as house 0.
HouseClass * Houses[1] = {};

void MakeHouse(ColorScheme & scheme)
{
	static HouseClass & house = *new HouseClass(); // never destroyed
	house.ColorSchemeIndex = ColorScheme::Array.FindItemIndex(&scheme);
	Houses[0] = &house;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 1;
}

// The radar: a 64 x 64 picture at (100, 50) on the screen, one radar
// pixel per 256 leptons, the bits of the queued pixels.
Surface * RadarPicture = nullptr;
unsigned char Queued[64 * 64 / 8] = {};

void ResetRadar()
{
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_121C = RadarPicture;
	radar.unknown_1274 = Queued;
	std::memset(Queued, 0, sizeof Queued);
	radar.unknown_points_125C.Clear();
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;
	radar.unknown_rect_149C = RectangleStruct{100, 50, 64, 64};
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
}

bool Is(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

void TestDrawRadar()
{
	BSurface picture(64, 64);
	RadarPicture = &picture;
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	manager.RadarBeaconSize = Point2D{4, 3};
	manager.RadarBeaconFrameCount = 2;
	manager.RadarBeaconAnimPeriod = 8;
	BSurface screen(8, 8);
	RectangleStruct const bounds{0, 0, 8, 8};
	RadarClass & radar = RadarClass::Instance;

	// Radar pixel (10, 30): column (X - Y) / 256, row (X + Y) / 256.
	static BeaconClass beacon;
	beacon.SetCoordAndHouse(CoordStruct{5120, 2560, 0}, 0);

	// Frame 1 (9 mod 8): the shape's frame drawn; the 4 x 3 box from (8,
	// 29) refreshed row by row, and the empty redrawn rectangle becomes
	// it on the screen.
	ResetRadar();
	Unsorted::CurrentFrame = 9;
	beacon.DrawRadar(&screen, bounds, false);
	auto const & points = radar.unknown_points_125C;
	Check("radar: twelve pixels queued", points.Count == 12 && radar.unknown_bool_14D9);
	Check("radar: row by row from the corner", points.Count == 12 && points.Items[0].X == 8 && points.Items[0].Y == 29
		&& points.Items[1].X == 9 && points.Items[4].X == 8 && points.Items[4].Y == 30 && points.Items[11].X == 11
		&& points.Items[11].Y == 31);
	Check("radar: the redrawn rectangle", Is(radar.unknown_rect_120C, 108, 79, 4, 3));

	// Frame 2 (10 mod 8): one past the last frame, refreshed only; a
	// redrawn rectangle right of and below the box takes it in.
	ResetRadar();
	Unsorted::CurrentFrame = 10;
	radar.unknown_rect_120C = RectangleStruct{120, 90, 5, 5};
	beacon.DrawRadar(&screen, bounds, false);
	Check("radar: frame 2, refreshed", points.Count == 12);
	Check("radar: grown to the left and up", Is(radar.unknown_rect_120C, 108, 79, 17, 16));
	// One left of and above the box: grown right and down, one pixel too
	// far each way (the quirk).
	ResetRadar();
	radar.unknown_rect_120C = RectangleStruct{100, 60, 2, 2};
	beacon.DrawRadar(&screen, bounds, false);
	Check("radar: grown right and down, one too far", Is(radar.unknown_rect_120C, 100, 60, 13, 23));
	// The join cut to the picture's rectangle.
	ResetRadar();
	radar.unknown_rect_120C = RectangleStruct{90, 40, 2, 2};
	beacon.DrawRadar(&screen, bounds, false);
	Check("radar: cut to the picture", Is(radar.unknown_rect_120C, 100, 50, 13, 33));

	// Frame 3 (11 mod 8): nothing unless to clear.
	ResetRadar();
	Unsorted::CurrentFrame = 11;
	beacon.DrawRadar(&screen, bounds, false);
	Check("radar: frame 3, nothing", points.Count == 0 && Is(radar.unknown_rect_120C, 0, 0, 0, 0));
	beacon.DrawRadar(&screen, bounds, true);
	Check("radar: frame 3 to clear, refreshed", points.Count == 12 && Is(radar.unknown_rect_120C, 108, 79, 4, 3));

	// No size: the redrawn rectangle kept, nothing refreshed.
	ResetRadar();
	Unsorted::CurrentFrame = 9;
	manager.RadarBeaconSize = Point2D{0, 3};
	radar.unknown_rect_120C = RectangleStruct{110, 60, 5, 5};
	beacon.DrawRadar(&screen, bounds, true);
	Check("radar: no width, the rectangle kept", points.Count == 0 && Is(radar.unknown_rect_120C, 110, 60, 5, 5));
	manager.RadarBeaconSize = Point2D{4, 3};

	// An odd size: half toward zero (5 x 1 from (8, 30)).
	ResetRadar();
	manager.RadarBeaconSize = Point2D{5, 1};
	beacon.DrawRadar(&screen, bounds, true);
	Check("radar: 5 x 1 from (8, 30)", points.Count == 5 && points.Items[0].X == 8 && points.Items[0].Y == 30
		&& points.Items[4].X == 12 && Is(radar.unknown_rect_120C, 108, 80, 5, 1));
	manager.RadarBeaconSize = Point2D{4, 3};

	// No animation period (the art not loaded): the executable divides by
	// zero; nothing only under FIX BeaconRadarNoPeriod.
	if constexpr (Fixes::Enabled) {
		ResetRadar();
		manager.RadarBeaconAnimPeriod = 0;
		beacon.DrawRadar(&screen, bounds, true);
		Check("radar: no period, nothing", points.Count == 0 && Is(radar.unknown_rect_120C, 0, 0, 0, 0));
		manager.RadarBeaconAnimPeriod = 8;
	}

	RadarClass::Instance.unknown_121C = nullptr;
	RadarClass::Instance.unknown_1274 = nullptr;
	RadarPicture = nullptr;
}

// The page of tests/w15a_textspy.h, its outlines recorded too.
struct Sheet : W15aText::Page
{
	using Page::Page;
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Outlines.push_back(Fill{*rect, color});
		return true;
	}
	std::vector<Fill> Outlines;
};

void TestDraw()
{
	W15aText::Font font;
	static TacticalClass view;
	view.view_bound = RectangleStruct{0, 0, 640, 400};
	view.TacticalPos = Point2D{0, 0};
	TacticalClass::Instance = &view;
	CoordStruct const where{2560, 1280, 0};
	Point2D first;
	view.CoordsToClient(&where, &first);
	// The beacon's client point at (100, 50).
	view.TacticalPos = Point2D{first.X - 100, first.Y - 50};

	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	manager.BeaconFrameCount = 4;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	ColorStruct rgb;
	HsvColor{40, 200, 220}.ToRgb(&rgb);
	unsigned const color = (static_cast<unsigned>(rgb.B) >> 3) | (static_cast<unsigned>(rgb.G) >> 2) << 5
		| (static_cast<unsigned>(rgb.R) >> 3) << 11;

	static BeaconClass beacon;
	beacon.SetCoordAndHouse(where, 0);
	MessageListClass::Instance.IsEdit = false;
	RectangleStruct const bounds{0, 0, 320, 200};

	auto const draw = [&](WideChar const * text, bool selected) {
		beacon.SetText(text);
		beacon.Bitfield = static_cast<unsigned char>(selected ? (beacon.Bitfield | BeaconClass::Flag2)
		                                                      : (beacon.Bitfield & ~BeaconClass::Flag2));
		auto * const sheet = new Sheet(320, 200);
		beacon.Draw(sheet, bounds);
		return sheet;
	};
	auto const box = [&](std::u16string const & text) {
		int width = 0;
		int height = 0;
		font.Instance.GetTextDimension(text.c_str(), &width, &height, 200);
		return RectangleStruct{100 - width / 2 - 4, 50 + 32, width + 8, height + 8};
	};

	// The text without its cursor, in a black box outlined in the house
	// colour.
	Sheet * sheet = draw(u"abc_", false);
	RectangleStruct const abc = box(u"abc");
	Check("draw: one fill, black, the box", sheet->Fills.size() == 1 && sheet->Fills[0].Color == 0
		&& Is(sheet->Fills[0].Rect, abc.X, abc.Y, abc.Width, abc.Height));
	Check("draw: outlined in the house colour", sheet->Outlines.size() == 1 && sheet->Outlines[0].Color == color
		&& Is(sheet->Outlines[0].Rect, abc.X, abc.Y, abc.Width, abc.Height));
	Check("draw: the text without the cursor, 4 in", sheet->Text(abc.X + 4, abc.Y + 4) == u"abc"
		&& sheet->Ink(abc.X + 4, abc.Y + 4) == static_cast<unsigned short>(color));
	delete sheet;

	// A trailing blank goes too; a '_' inside stays.
	sheet = draw(u"ab ", false);
	Check("draw: a trailing blank dropped", sheet->Text(box(u"ab").X + 4, 50 + 32 + 4) == u"ab");
	delete sheet;
	sheet = draw(u"a_b", false);
	Check("draw: a '_' inside kept", sheet->Text(box(u"a_b").X + 4, 50 + 32 + 4) == u"a_b");
	delete sheet;
	// Only one character goes.
	sheet = draw(u"ab _", false);
	Check("draw: only the last character", sheet->Text(box(u"ab ").X + 4, 50 + 32 + 4) == u"ab ");
	delete sheet;

	// Selected, not editing: the cursor goes; selected while editing: it
	// stays, a blank in the first half of each 500 ms.
	sheet = draw(u"ab_", true);
	Check("draw: selected, not editing", sheet->Text(box(u"ab").X + 4, 50 + 32 + 4) == u"ab");
	delete sheet;
	MessageListClass::Instance.IsEdit = true;
	sheet = draw(u"ab_", true);
	std::u16string const editing = sheet->Text(box(u"ab_").X + 4, 50 + 32 + 4);
	Check("draw: selected while editing, the cursor or its blank", editing == u"ab_" || editing == u"ab ");
	delete sheet;
	sheet = draw(u"ab_", false);
	Check("draw: editing, not selected: dropped", sheet->Text(box(u"ab").X + 4, 50 + 32 + 4) == u"ab");
	delete sheet;
	MessageListClass::Instance.IsEdit = false;

	// No text: the shape only.
	sheet = draw(u"", false);
	Check("draw: no text, no box", sheet->Fills.empty() && sheet->Outlines.empty() && sheet->Empty());
	delete sheet;

	// The box cut to the bounds.
	beacon.SetText(u"abc");
	beacon.Bitfield = static_cast<unsigned char>(beacon.Bitfield & ~BeaconClass::Flag2);
	sheet = new Sheet(320, 200);
	beacon.Draw(sheet, RectangleStruct{0, 0, 320, abc.Y + 3});
	Check("draw: the box cut to the bounds", sheet->Fills.size() == 1
		&& Is(sheet->Fills[0].Rect, abc.X, abc.Y, abc.Width, 3) && Is(sheet->Outlines[0].Rect, abc.X, abc.Y, abc.Width, 3));
	delete sheet;

	// Out of the view: nothing.
	view.TacticalPos = Point2D{first.X + 2000, first.Y};
	sheet = draw(u"abc", false);
	Check("draw: out of view, nothing", sheet->Fills.empty() && sheet->Empty());
	delete sheet;
	view.TacticalPos = Point2D{first.X - 100, first.Y - 50};

	// Fewer than two frames: the executable divides by zero; nothing only
	// under FIX BeaconDrawNoFrames.
	if constexpr (Fixes::Enabled) {
		manager.BeaconFrameCount = 1;
		sheet = draw(u"abc", false);
		Check("draw: one frame, nothing", sheet->Fills.empty() && sheet->Empty());
		delete sheet;
		manager.BeaconFrameCount = 4;
	}
	TacticalClass::Instance = nullptr;
}

} // namespace

int main()
{
	ColorScheme * const scheme = new ColorScheme; // never deleted
	scheme->BaseColor = ColorStruct{40, 200, 220};
	MakeHouse(*scheme);
	TestLoadArt();
	TestDrawRadar();
	TestDraw();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_beacon: all passed\n");
	return 0;
}
