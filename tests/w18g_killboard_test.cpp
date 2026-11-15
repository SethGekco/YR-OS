// The radar's kill board (wave 18g): RadarClass::DrawKillBoard, printed
// through the real text code on a w15a_textspy.h page that is the sidebar
// surface (its Lock answers the pixel asked for, so the shape's run tells
// where it went; its DrawLine records the line), the shape drawn through
// the real CC_Draw_Shape with a w12u_shapespy.h palette and sprite.
// Expected values by hand from the disassembly: the radar at x 610, y 30,
// 140 wide, the board's rows at 30 + 13 + 9 n; right-aligned text ends at
// 610 + 140 - 2 = 748 (one column a character in the spy font).
// VERIFIES 0x653FA0
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "radar/radarclass.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "w12u_shapespy.h"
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

// The sidebar surface: the text page, its Lock at the pixel asked for and
// its lines recorded.
struct Board : W15aText::Page
{
	struct Line
	{
		Point2D Start;
		Point2D End;
		unsigned Color;
	};

	Board() : Page(800, 200) {}

	void * Lock(int x, int y) override { return &Pixels[static_cast<std::size_t>(y * Width + x)]; }
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Lines.push_back(Line{*start, *end, color});
		return true;
	}

	// The pixel a pointer into the page is.
	Point2D PixelOf(void const * at) const
	{
		int const index = static_cast<int>(static_cast<unsigned short const *>(at) - Pixels.data());
		return Point2D{index % Width, index / Width};
	}

	std::vector<Line> Lines;
};

ColorScheme * Scheme(char const * id, unsigned char value)
{
	ColorScheme * const scheme = new ColorScheme; // appends itself to Array; one shade
	scheme->ID = static_cast<char *>(std::malloc(std::strlen(id) + 1));
	std::strcpy(scheme->ID, id);
	scheme->BaseColor = ColorStruct{0, 0, value}; // grey of that value
	return scheme;
}

// The ink a scheme prints in (calibrated through the text code, which is
// not under test).
unsigned short InkOf(ColorScheme * scheme)
{
	W15aText::Page probe(16, 8);
	RectangleStruct const box{0, 0, 16, 8};
	Point2D const at{0, 0};
	Point2D out;
	Fancy_Text_Print_Wide(&out, u"A", &probe, &box, &at, scheme, nullptr, 0);
	return probe.Ink(0, 0);
}

WideChar * WideCopy(char16_t const * text)
{
	std::size_t n = 0;
	while (text[n] != 0) {
		++n;
	}
	auto * const copy = new WideChar[n + 1];
	for (std::size_t i = 0; i <= n; ++i) {
		copy[i] = text[i];
	}
	return copy;
}

void SetLabel(CSFLabel & label, char const * name, int index)
{
	std::memset(&label, 0, sizeof(label));
	std::strcpy(label.Name, name);
	label.NumValues = 1;
	label.FirstValueIndex = index;
}

void LoadTable()
{
	auto * const labels = new CSFLabel[2];
	SetLabel(labels[0], "TXT_KILLS_COLON", 0);
	SetLabel(labels[1], "TXT_NAME_COLON", 1);
	auto ** const values = new WideChar *[2];
	values[0] = WideCopy(u"Kills:");
	values[1] = WideCopy(u"Name:");
	auto ** const extras = new char *[2];
	extras[0] = nullptr;
	extras[1] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::MaxLabelLen = 15;
	StringTable::IsLoaded = true;
}

void SetName(HouseClass & house, char16_t const * name)
{
	std::size_t n = 0;
	for (; name[n] != 0; ++n) {
		house.UIName[n] = name[n];
	}
	house.UIName[n] = 0;
}

} // namespace

int main()
{
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	W15aText::Font font;
	Board board;
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &board;
	bool const savedActive = TabClass::Instance.IsSidebarActive;

	// The radar's convert and shape: frame 0x20 of a 33-frame sprite.
	ShapeSpy::Palette radarPalette;
	ShapeSpy::Sprite sprite(4, 2, 0x21);
	ConvertClass * const savedConvert = OwnerDraw::RadarConvert;
	OwnerDraw::RadarConvert = radarPalette.Get();
	RadarClass & radar = RadarClass::Instance;
	void * const savedShape = RadarClass::AnimationShape;
	RadarClass::AnimationShape = sprite.Get();

	// SIDEBAR.PAL: colour 14 is 0x1234 as a word, 0x5A as a byte.
	ShapeSpy::Palette sidebarPalette;
	ConvertClass * const savedSidebarPal = FileSystem::SIDEBAR_PAL;
	FileSystem::SIDEBAR_PAL = sidebarPalette.Get();
	void * const savedData = sidebarPalette.Get()->PaletteData;
	int const savedBytes = sidebarPalette.Get()->BytesPerPixel;
	unsigned short words[32] = {};
	words[14] = 0x1234;
	unsigned char bytes[32] = {};
	bytes[14] = 0x5A;
	sidebarPalette.Get()->PaletteData = words;
	sidebarPalette.Get()->BytesPerPixel = 2;

	radar.unknown_11E4 = 600;
	radar.unknown_11EC = 20;
	radar.unknown_11F0 = 610;
	radar.unknown_11F4 = 30;
	radar.unknown_11F8 = 140;

	LoadTable();
	ColorScheme * const grey = Scheme("Grey", 90);
	ColorScheme * const red = Scheme("Red", 40);
	ColorScheme * const blue = Scheme("Blue", 200);
	unsigned short const greyInk = InkOf(grey);
	unsigned short const redInk = InkOf(red);
	unsigned short const blueInk = InkOf(blue);

	// The houses: ann (red, 9 kills), a hole, a country that is not a
	// multiplayer one, a defeated house without a name (12 kills) and a
	// 20-character name (blue, none). The totals after each array are not
	// counted.
	// The countries are never deleted (their destructor announces them to
	// the rules).
	HouseTypeClass & country = *new HouseTypeClass;
	country.Multiplay = true;
	HouseTypeClass & passive = *new HouseTypeClass;
	passive.Multiplay = false;
	HouseClass ann;
	HouseClass other;
	HouseClass beaten;
	HouseClass longName;
	ann.Type = &country;
	other.Type = &passive;
	beaten.Type = &country;
	longName.Type = &country;
	ann.ColorSchemeIndex = 1;
	other.ColorSchemeIndex = 1;
	beaten.ColorSchemeIndex = 2;
	longName.ColorSchemeIndex = 2;
	SetName(ann, u"ann");
	SetName(other, u"other");
	SetName(beaten, u"");
	SetName(longName, u"ABCDEFGHIJKLMNOPQRST");
	ann.KilledUnitsOfHouses[0] = 3;
	ann.KilledBuildingsOfHouses[5] = 4;
	ann.KilledUnitsOfHouses[19] = 2;
	ann.TotalKilledUnits = 100;
	ann.TotalKilledBuildings = 100;
	beaten.Defeated = true;
	beaten.KilledBuildingsOfHouses[19] = 12;
	other.KilledUnitsOfHouses[0] = 7;
	HouseClass * houses[5] = {&ann, nullptr, &other, &beaten, &longName};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 5;

	// The sidebar hidden: nothing.
	TabClass::Instance.IsSidebarActive = false;
	ShapeSpy::Runs().clear();
	radar.DrawKillBoard();
	Check("hidden: nothing drawn", board.Empty() && board.Lines.empty() && ShapeSpy::Runs().empty());

	TabClass::Instance.IsSidebarActive = true;
	radar.DrawKillBoard();

	// The shape: one run of frame 0x20 at (600, 20).
	bool shapeOk = ShapeSpy::Runs().size() == 1;
	if (shapeOk) {
		ShapeSpy::Run const & run = ShapeSpy::Runs()[0];
		int frame = -1;
		int column = -1;
		Point2D const pixel = board.PixelOf(run.Dst);
		shapeOk = run.Owner == &radarPalette && sprite.Owns(run.Src, frame, column) && frame == 0x20
			&& pixel.X == 600 && pixel.Y == 20;
	}
	Check("shape: frame 0x20 of the radar's at (600, 20)", shapeOk);

	// The headers on row 32, Grey.
	Check("header: Name:", board.Text(610, 32) == u"Name:" && board.Ink(610, 32) == greyInk);
	Check("header: Kills: ends at 748", board.Text(742, 32) == u"Kills:" && board.Column(741, 32) == 0
		&& board.Ink(742, 32) == greyInk);

	// The line on row 39, 610 to 749, colour 14 of the 16-bit palette.
	Check("line", board.Lines.size() == 1 && board.Lines[0].Start.X == 610 && board.Lines[0].Start.Y == 39
		&& board.Lines[0].End.X == 749 && board.Lines[0].End.Y == 39 && board.Lines[0].Color == 0x1234);

	// ann on row 43: 3 + 4 + 2 = 9 kills, " 9" ending at 748.
	Check("ann: name", board.Text(610, 43) == u"ann" && board.Ink(610, 43) == redInk);
	Check("ann: kills", board.Text(746, 43) == u" 9" && board.Column(745, 43) == 0 && board.Ink(746, 43) == redInk);
	// The defeated house on row 52: underscores, 12, in Grey.
	Check("beaten: name", board.Text(610, 52) == u"________" && board.Ink(610, 52) == greyInk);
	Check("beaten: kills", board.Text(746, 52) == u"12" && board.Ink(746, 52) == greyInk);
	// The long name on row 61: 18 characters and a full stop.
	Check("long: name cut", board.Text(610, 61) == u"ABCDEFGHIJKLMNOPQR." && board.Ink(610, 61) == blueInk);
	Check("long: kills", board.Text(746, 61) == u" 0");
	// Nothing on row 70: the other country was passed over.
	bool below = true;
	for (int x = 0; x < 800; ++x) {
		for (int y = 70; y < 200; ++y) {
			below = below && board.At(x, y) == W15aText::Page::Blank;
		}
	}
	Check("nothing below the last house", below);
	Check("nothing printed over", board.Fills.empty());

	// An 8-bit sidebar palette: the line takes the byte.
	board.Clear();
	board.Lines.clear();
	sidebarPalette.Get()->PaletteData = bytes;
	sidebarPalette.Get()->BytesPerPixel = 1;
	radar.DrawKillBoard();
	Check("8-bit line colour", board.Lines.size() == 1 && board.Lines[0].Color == 0x5A);

	sidebarPalette.Get()->PaletteData = savedData;
	sidebarPalette.Get()->BytesPerPixel = savedBytes;
	FileSystem::SIDEBAR_PAL = savedSidebarPal;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	for (HouseClass * house : {&ann, &other, &beaten, &longName}) {
		house->Type = nullptr;
	}
	delete blue;
	delete red;
	delete grey;
	StringTable::Unload();
	RadarClass::AnimationShape = savedShape;
	OwnerDraw::RadarConvert = savedConvert;
	TabClass::Instance.IsSidebarActive = savedActive;
	DSurface::Sidebar = savedSidebar;
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
