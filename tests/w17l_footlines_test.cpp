// VERIFIES 0x4DC060
// VERIFIES 0x4DC340
// FootClass's lines to its target or destination (wave 17b, lower range),
// run by their qualified names on the wave 10a ground through a recording
// surface. Expected values by hand from the disassembly. The client points
// come from TacticalClass::CoordsToClient's formula (30 (X - Y) / 256
// across, 15 (X + Y) / 256 down) with the view's Y (20) added; a raised end
// is placed with CoordsToClient itself at the expected height. The pulse
// reads the clock: its colour and dash phase are checked against the clock
// read just before and just after the call.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "platform/time.h"
#include "runtime/timer.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "ui/shapebuttonclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

bool Same(Point2D const & a, Point2D const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// What the recording surface was asked, in order: 'F' FillRect, 'L'
// DrawLine, 'D' DrawDashedLine_.
struct Event
{
	char Kind = 0;
	Point2D A{};
	Point2D B{};
	RectangleStruct Rect{};
	unsigned Color = 0;
	bool const * Pattern = nullptr;
	int Offset = 0;
	bool Flag = false;
};

bool IsLine(Event const & event, char kind, Point2D a, Point2D b, unsigned color)
{
	return event.Kind == kind && Same(event.A, a) && Same(event.B, b) && event.Color == color;
}

bool IsFill(Event const & event, RectangleStruct rect, unsigned color)
{
	return event.Kind == 'F' && Same(event.Rect, rect) && event.Color == color;
}

struct Pen : Surface
{
	Pen() : Surface(640, 400) {}
	bool IsDSurface() const override { return true; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Event event;
		event.Kind = 'F';
		event.Rect = rect;
		event.Color = color;
		Events.push_back(event);
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Event event;
		event.Kind = 'L';
		event.A = *start;
		event.B = *end;
		event.Color = color;
		Events.push_back(event);
		return true;
	}
	int DrawDashedLine_(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset,
		bool unknown) override
	{
		Event event;
		event.Kind = 'D';
		event.A = *start;
		event.B = *end;
		event.Color = static_cast<unsigned>(color);
		event.Pattern = pattern;
		event.Offset = offset;
		event.Flag = unknown;
		Events.push_back(event);
		return 0;
	}
	void * Lock(int x, int y) override
	{
		(void)x;
		(void)y;
		return nullptr;
	}
	bool Unlock() override { return true; }
	std::vector<Event> Events;
};

// The mouse palette: words, entry 3 magenta (0xF81F: red 248, green 0 (the
// byte shift drops it), blue 248), entry 8 green (0x07E0: 0, 252, 0); as
// bytes 0x37 and 0x56.
struct Palette
{
	BytePalette Colours{};
	BSurface Pixels16{1, 1};
	ConvertClass Convert{Colours, Colours, &Pixels16, 1, true};
	unsigned char Bytes[256] = {};
	Palette()
	{
		static_cast<unsigned short *>(Convert.PaletteData)[3] = 0xF81F;
		static_cast<unsigned short *>(Convert.PaletteData)[8] = 0x07E0;
		Bytes[3] = 0x37;
		Bytes[8] = 0x56;
	}
	void UseBytes()
	{
		SavedData = Convert.PaletteData;
		Convert.BytesPerPixel = 1;
		Convert.PaletteData = Bytes;
	}
	void UseWords()
	{
		Convert.BytesPerPixel = 2;
		Convert.PaletteData = SavedData;
	}
	void * SavedData = nullptr;
};

// A vehicle whose turret position (slot 192) is scripted.
struct Turreted : FakeUnit
{
	CoordStruct * vt_entry_300(CoordStruct * result, int weaponIndex) const override
	{
		++TurretAsked;
		LastTurretWeapon = weaponIndex;
		*result = Turret;
		return result;
	}
	CoordStruct Turret{};
	mutable int TurretAsked = 0;
	mutable int LastTurretWeapon = -1;
};

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

// (150, 150) and (210, 150) on the screen, (150, 170) and (210, 170) with
// the view's Y.
CoordStruct const From{1920, 640, 0};
Point2D const Start{150, 170};
Point2D const End{210, 170};

// The 5:6:5 shifts.
void Shifts565()
{
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
}

unsigned Pack(ColorStruct const & c)
{
	return (static_cast<unsigned>(c.R) >> 3) << 11 | (static_cast<unsigned>(c.G) >> 2) << 5 | static_cast<unsigned>(c.B) >> 3;
}

// The pulse at clock `t`: the colour toward white for the first 512 ms of
// each 1,024, rising then falling; the phase (-t >> 5) & 15.
bool IsPulse(Event const & event, unsigned t, ColorStruct house)
{
	unsigned ratio = t & 0x3FF;
	if ((ratio & 0x200) == 0) {
		if ((ratio & 0x100) != 0) {
			ratio ^= 0xFF;
		}
		AdjustColor(house, static_cast<int>(ratio & 0xFF), ColorStruct{0xFF, 0xFF, 0xFF});
	}
	return event.Color == Pack(house) && event.Offset == (static_cast<int>(0u - t) >> 5 & 0xF);
}

void Run(Palette & palette)
{
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{10, 20, 300, 200};
	Surface * const savedComposite = DSurface::Composite;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette.Convert;
	Pen pen;
	DSurface::Composite = &pen;
	int const savedBridge = Unsorted::BridgeHeight;
	Unsorted::BridgeHeight = 416;
	CDTimerClass const savedTimer = TechnoClass::Timer_B0EA80;

	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.Color = ColorStruct{200, 100, 40};
	UnitTypeClass type("W17LLINE");
	Turreted unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, From);
	unit.Turret = From;
	CellClass * const far = CellAt(8, 1); // (2176, 384): not a legal cell
	unsigned const magenta = 0xF81F;
	unsigned const green = 0x07E0;

	auto ready = [&]() {
		pen.Events.clear();
		unit.Target = nullptr;
		unit.Destination = nullptr;
		unit.unknown_abstract_array_588.Clear();
		unit.TurretAsked = 0;
		TechnoClass::Timer_B0EA80 = CDTimerClass{};
	};

	// --- 0x4DC060 -----------------------------------------------------------

	ready();
	unit.FootClass::DrawActionLines(true, true);
	Check("action lines: neither target nor destination, nothing", pen.Events.empty());

	// To the destination: Location to its centre, colour 3, dashed as told.
	ready();
	unit.Destination = far;
	unit.FootClass::DrawActionLines(true, false);
	Check("action lines: to the destination", pen.Events.size() == 3
		&& IsFill(pen.Events[0], RectangleStruct{148, 168, 3, 3}, magenta)
		&& IsFill(pen.Events[1], RectangleStruct{208, 168, 3, 3}, magenta)
		&& IsLine(pen.Events[2], 'L', Start, End, magenta));
	ready();
	unit.Destination = far;
	unit.FootClass::DrawActionLines(true, true);
	Check("action lines: dashed as told", pen.Events.size() == 3 && IsLine(pen.Events[2], 'D', Start, End, magenta));

	// The timer: stopped with no time, nothing unless forced; running, the
	// line; run out, nothing.
	ready();
	unit.Destination = far;
	unit.FootClass::DrawActionLines(false, false);
	Check("action lines: timer stopped, nothing", pen.Events.empty());
	ready();
	unit.Destination = far;
	TechnoClass::Timer_B0EA80.StartTime = Unsorted::CurrentFrame - 10;
	TechnoClass::Timer_B0EA80.TimeLeft = 25;
	unit.FootClass::DrawActionLines(false, false);
	Check("action lines: timer running, drawn", pen.Events.size() == 3);
	ready();
	unit.Destination = far;
	TechnoClass::Timer_B0EA80.StartTime = Unsorted::CurrentFrame - 25;
	TechnoClass::Timer_B0EA80.TimeLeft = 25;
	unit.FootClass::DrawActionLines(false, false);
	Check("action lines: timer run out, nothing", pen.Events.empty());

	// The last queued destination wins over Destination.
	ready();
	unit.Destination = CellAt(3, 3);
	unit.unknown_abstract_array_588.AddItem(CellAt(4, 4));
	unit.unknown_abstract_array_588.AddItem(far);
	unit.FootClass::DrawActionLines(true, false);
	Check("action lines: the last queued one", pen.Events.size() == 3 && IsLine(pen.Events[2], 'L', Start, End, magenta));

	// A legal bridge-head cell: the end raised to the bridge height.
	ready();
	CellClass * const bridge = CellAt(6, 3); // (1664, 896): (90, 170) before the rise
	bridge->Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	unit.Destination = bridge;
	unit.FootClass::DrawActionLines(true, false);
	CoordStruct raised{6 * 256 + 128, 3 * 256 + 128, MapClass::Instance.GetZPos(CoordStruct{6 * 256 + 128, 3 * 256 + 128, 0}) + 416};
	Point2D high;
	TacticalClass::Instance->CoordsToClient(&raised, &high);
	high.Y += 20;
	CoordStruct flat{raised.X, raised.Y, 0};
	Point2D low;
	TacticalClass::Instance->CoordsToClient(&flat, &low);
	low.Y += 20;
	Check("action lines: raised over a bridge head", pen.Events.size() == 3 && !Same(high, low)
		&& IsLine(pen.Events[2], 'L', Start, high, magenta));
	bridge->Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);

	// A target: from the turret (weapon 0) to the aim point, colour 8, never
	// dashed; the destination is not looked at.
	ready();
	unit.Target = far;
	unit.Destination = CellAt(3, 3);
	unit.FootClass::DrawActionLines(true, true);
	Check("action lines: to the target", pen.Events.size() == 3 && unit.TurretAsked == 1 && unit.LastTurretWeapon == 0
		&& IsFill(pen.Events[0], RectangleStruct{148, 168, 3, 3}, green) && IsLine(pen.Events[2], 'L', Start, End, green));

	// A byte palette: entry 3 (0x37) unpacked and packed again.
	ready();
	unit.Destination = far;
	palette.UseBytes();
	unit.FootClass::DrawActionLines(true, false);
	palette.UseWords();
	Check("action lines: a byte palette", pen.Events.size() == 3 && IsLine(pen.Events[2], 'L', Start, End, 0x37));

	// --- 0x4DC340 -----------------------------------------------------------

	unsigned const owner = Pack(house.Color);
	ready();
	unit.FootClass::DrawPulsingActionLine();
	Check("pulse: neither, nothing", pen.Events.empty());

	ready();
	unit.Destination = far;
	unsigned const before = Platform_TimeGetTime();
	unit.FootClass::DrawPulsingActionLine();
	unsigned const after = Platform_TimeGetTime();
	Check("pulse: boxes in the owner's colour, then the dashes", pen.Events.size() == 3
		&& IsFill(pen.Events[0], RectangleStruct{148, 168, 3, 3}, owner)
		&& IsFill(pen.Events[1], RectangleStruct{208, 168, 3, 3}, owner)
		&& pen.Events[2].Kind == 'D' && Same(pen.Events[2].A, Start) && Same(pen.Events[2].B, End));
	Check("pulse: the colour and phase of the clock", pen.Events.size() == 3
		&& (IsPulse(pen.Events[2], before, house.Color) || IsPulse(pen.Events[2], after, house.Color)));
	Check("pulse: its own copy of the long dash, no flag", pen.Events.size() == 3 && pen.Events[2].Pattern != nullptr
		&& pen.Events[2].Pattern != Surface::PatternLong
		&& std::memcmp(pen.Events[2].Pattern, Surface::PatternLong, 16) == 0 && !pen.Events[2].Flag);
	// The timer does not count here.
	TechnoClass::Timer_B0EA80.StartTime = Unsorted::CurrentFrame - 25;
	TechnoClass::Timer_B0EA80.TimeLeft = 25;
	pen.Events.clear();
	unit.FootClass::DrawPulsingActionLine();
	Check("pulse: no timer asked", pen.Events.size() == 3);

	// The target: from the turret to the aim point.
	ready();
	unit.Target = far;
	unit.Turret = CoordStruct{From.X, From.Y, 0};
	unit.FootClass::DrawPulsingActionLine();
	Check("pulse: to the target", pen.Events.size() == 3 && unit.TurretAsked == 1 && unit.LastTurretWeapon == 0
		&& Same(pen.Events[2].A, Start) && Same(pen.Events[2].B, End));

	// Out of view (both ends left of it): the boxes (cut to nothing), no
	// line.
	ready();
	Place(unit, CoordStruct{0, 0, 0});
	unit.Destination = CellAt(0, 2); // (128, 640): (-60, 65)
	unit.FootClass::DrawPulsingActionLine();
	Check("pulse: out of view, empty boxes only", pen.Events.size() == 2 && pen.Events[0].Kind == 'F'
		&& Same(pen.Events[0].Rect, RectangleStruct{0, 0, 0, 0}) && pen.Events[1].Kind == 'F');
	Place(unit, From);

	ready();
	unit.InLimbo = true;
	unit.IsOnMap = false;
	TechnoClass::Timer_B0EA80 = savedTimer;
	Unsorted::BridgeHeight = savedBridge;
	ShapeButtonClass::PalettePal = savedPal;
	DSurface::Composite = savedComposite;
	DSurface::ViewBounds = savedBounds;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	Shifts565();
	static Palette palette;
	Run(palette);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
