// WaveClass's drawers (wave 13b, upper range). The polygon is the
// rectangle (10, 5) (20, 5) (20, 9) (10, 9): rows 5 to 8, columns 10 to 19
// (the polygon fill's own answer, checked first); drawn at (2, 3) with
// WaveStartMiddle at the origin and the view 4 rows down, that is rows 12
// to 15 and columns 12 to 21 of the surface, depth rows 8 to 11. The depth
// of row r is 0x8000 - r - 2 (LimboCoords at height 0): a word equal to it
// hides the pixel, one above shows it. Expected values by hand from the
// disassembly: the pixels touched, their order and the arguments; the
// ripples' colours are the converted shaders' (0x75EDF0, 0x760190)
// applied in that order to a copy of the surface, the laser's colours by
// hand on a 5-6-5 display. The depth buffer's straight walk (the rows
// end before its tail) keeps three pixels inside the bounds (the laser's
// none, the far edges included); the walk through GetBuffer (the buffer's
// start moved 22 rows on, so the rows run past the tail) keeps two.
// VERIFIES 0x75F9F0
// VERIFIES 0x75FA90
// VERIFIES 0x7602E0
// VERIFIES 0x7609E0
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "wave/wavepolygon.h"
#include "wave/waveclass.h"

#include <cstdio>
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

constexpr int Cols = 40;
constexpr int Rows = 32;

// A 16-bit surface over a word block; Lock answers the point's address
// (null when refused).
struct Canvas : Surface
{
	Canvas() : Surface(Cols, Rows), Words(Cols * Rows, 0) {}
	void * Lock(int x, int y) override
	{
		++Locks;
		if (Refuse) {
			return nullptr;
		}
		return Words.data() + y * Cols + x;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Cols * 2; }
	unsigned short & At(int x, int y) { return Words[static_cast<std::size_t>(y * Cols + x)]; }
	std::vector<unsigned short> Words;
	int Locks = 0;
	int Unlocks = 0;
	bool Refuse = false;
};

// The surface's words before a draw: all different.
void Paint(Canvas & canvas)
{
	for (int i = 0; i < Cols * Rows; ++i) {
		canvas.Words[static_cast<std::size_t>(i)] = static_cast<unsigned short>((i * 40503u + 12345u) >> 3);
	}
	canvas.Locks = 0;
	canvas.Unlocks = 0;
}

struct Pixel
{
	int X;
	int Y;
};

// The pixels of rows `top` to `bottom` and columns `left` to `right`, in
// the order a drawer walks them (down and right, or up and left), less
// the hidden ones.
std::vector<Pixel> Walk(int top, int bottom, int left, int right, bool backward, std::vector<Pixel> const & hidden)
{
	std::vector<Pixel> pixels;
	for (int i = 0; i <= bottom - top; ++i) {
		int const y = backward ? bottom - i : top + i;
		for (int j = 0; j <= right - left; ++j) {
			int const x = backward ? right - j : left + j;
			bool shown = true;
			for (Pixel const & h : hidden) {
				shown = shown && !(h.X == x && h.Y == y);
			}
			if (shown) {
				pixels.push_back(Pixel{x, y});
			}
		}
	}
	return pixels;
}

using Shader = void (WaveClass::*)(int, int, int, unsigned short *);

// The surface `before` with `shade` applied to `pixels` in order, the way
// a ripple drawer calls it: (x, 2, |y - 3|, the pixel).
std::vector<unsigned short> Shaded(WaveClass & wave, std::vector<unsigned short> before, Shader shade,
	std::vector<Pixel> const & pixels)
{
	for (Pixel const & p : pixels) {
		int const across = p.Y - 3 < 0 ? 3 - p.Y : p.Y - 3;
		(wave.*shade)(p.X, 2, across, &before[static_cast<std::size_t>(p.Y * Cols + p.X)]);
	}
	return before;
}

// The depth buffer: Rows rows of Cols words, the far value everywhere.
struct Depth
{
	struct Words : Surface
	{
		Words() : Surface(Cols, Rows), Block(Cols * Rows, 0xFFFF) {}
		void * Lock(int x, int y) override { return Block.data() + y * Cols + x; }
		bool Unlock() override { return true; }
		int GetPitch() const override { return Cols * 2; }
		std::vector<unsigned short> Block;
	} Surface;
	ZBuffer Buffer{};

	// `rows` rows on from the block's start: 0 for the straight walk, 22
	// to run the view's rows 8 to 11 past the tail (30, 31, 0, 1).
	explicit Depth(int rows)
	{
		Buffer.Surface = &Surface;
		Buffer.BufferOffset = rows * Cols * 2;
		Buffer.BufferHead = Surface.Block.data();
		Buffer.BufferTail = Surface.Block.data() + Cols * Rows;
		Buffer.BufferSize = Cols * Rows * 2;
		Buffer.Unknown24 = 0x8000;
		Buffer.Width = Cols;
		Buffer.Height = Rows;
	}

	// The word of surface row `y` (the view is 4 rows down).
	void Set(int x, int y, unsigned short value)
	{
		*static_cast<unsigned short *>(Buffer.GetBuffer(x, y - 4)) = value;
	}
};

// Hidden: (15, 13) (its word is row 13's depth), (16, 12) (row 12's) and
// (18, 14) (row 14's: its word is at the block's start when the rows run
// past the tail); (16, 13) has row 12's depth word, one above row 13's:
// shown.
void HideSome(Depth & depth)
{
	depth.Set(15, 13, 0x8000 - 13 - 2);
	depth.Set(16, 12, 0x8000 - 12 - 2);
	depth.Set(16, 13, 0x8000 - 12 - 2);
	depth.Set(18, 14, 0x8000 - 14 - 2);
}

std::vector<Pixel> const Hidden = {Pixel{15, 13}, Pixel{16, 12}, Pixel{18, 14}};

void Prepare(WaveClass & wave, WaveType type, int facing)
{
	wave.Type = type;
	wave.FacingIndex = facing;
	wave.WaveStartMiddle = Point2D{0, 0};
	wave.LimboCoords = CoordStruct{0, 0, 0};
	wave.MagPoints[0] = Point2D{10, 5};
	wave.MagPoints[1] = Point2D{20, 5};
	wave.MagPoints[2] = Point2D{20, 9};
	wave.MagPoints[3] = Point2D{10, 9};
	wave.PointData_Counter = 4;
	wave.PointData_Pointer = wave.MagPoints;
	wave.PointData2_X = 0;
	wave.PointData2_Y = 0;
	wave.PointData2_Pointer = nullptr;
}

Point2D const At{2, 3};

void Ripples(WaveClass & wave, Canvas & canvas)
{
	// The polygon's rows, as the fill gives them.
	{
		Prepare(wave, WaveType::Sonic, 2);
		PolygonPointList const polygon{4, wave.MagPoints};
		PolygonSpanList rows{};
		ConvexPolygonSpans(&polygon, &rows);
		bool same = rows.Length == 4 && rows.YStart == 5 && rows.Spans != nullptr;
		for (int i = 0; same && i < 4; ++i) {
			same = rows.Spans[i].XStart == 10 && rows.Spans[i].XEnd == 19;
		}
		Check("the polygon: rows 5 to 8, columns 10 to 19", same);
		::operator delete(rows.Spans);
	}

	RectangleStruct const wide{0, 0, 40, 32};
	RectangleStruct const tight{13, 10, 10, 6};

	// Sonic, FacingIndex 2 (east): down and right; the whole polygon.
	{
		Depth depth(0);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 2);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawSonic(&At, &wide);
		std::vector<Pixel> const pixels = Walk(12, 15, 12, 21, false, Hidden);
		Check("sonic: 37 pixels shaded down and right", pixels.size() == 37
			&& canvas.Words == Shaded(wave, before, &WaveClass::ShadeSonicPixel, pixels));
		// The order shows: walked the other way the ripple reads pixels
		// already drawn.
		Check("sonic: the order matters here",
			canvas.Words != Shaded(wave, before, &WaveClass::ShadeSonicPixel, Walk(12, 15, 12, 21, true, Hidden)));
		Check("sonic: locked and unlocked once, the rows freed", canvas.Locks == 1 && canvas.Unlocks == 1
			&& wave.PointData2_Pointer == nullptr && wave.PointData2_X == 4 && wave.PointData2_Y == 5);
		Check("sonic: the offsets set (pitch 40 words, east)", wave.PitchData[0] == -40 && wave.PitchData[2] == 1
			&& wave.ColorData[2] == 1 && wave.ColorData[7] == 2 && wave.ColorData[12] == 3);
	}

	// Tight bounds, straight walk: three pixels in (rows 13 to 13,
	// columns 16 to 20).
	{
		Depth depth(0);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 2);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawSonic(&At, &tight);
		Check("sonic: three pixels inside the bounds", canvas.Words
			== Shaded(wave, before, &WaveClass::ShadeSonicPixel, Walk(13, 13, 16, 20, false, Hidden)));
	}

	// Tight bounds, the rows past the tail: two pixels in (rows 12 to 14,
	// columns 15 to 21), each word asked for (wrapped to the head).
	{
		Depth depth(22);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 2);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawSonic(&At, &tight);
		Check("sonic: past the tail, two pixels inside the bounds", canvas.Words
			== Shaded(wave, before, &WaveClass::ShadeSonicPixel, Walk(12, 14, 15, 21, false, Hidden)));
		Check("sonic: past the tail, row 14's words at the block's start",
			depth.Surface.Block[0 * Cols + 18] == 0x8000 - 14 - 2);
	}

	// LIBRARY Delta6 (Phobos 0.6): past the tail, three pixels in as the
	// straight walk (rows 13 to 13, columns 16 to 20).
	{
		Depth depth(22);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 2);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		Library::Select(Library::Id::Delta6);
		wave.DrawSonic(&At, &tight);
		bool const three = canvas.Words
			== Shaded(wave, before, &WaveClass::ShadeSonicPixel, Walk(13, 13, 16, 20, false, Hidden));
		Library::Clear();
		Check("delta6 sonic: past the tail, three pixels inside the bounds", three);
	}

	// Magnetron, FacingIndex 0 (north): up and left.
	{
		Depth depth(0);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Magnetron, 0);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawMagnetron(&At, &wide);
		std::vector<Pixel> const pixels = Walk(12, 15, 12, 21, true, Hidden);
		Check("magnetron: shaded up and left", canvas.Words
			== Shaded(wave, before, &WaveClass::ShadeMagneticPixel, pixels));
		Check("magnetron: the order matters here", canvas.Words
			!= Shaded(wave, before, &WaveClass::ShadeMagneticPixel, Walk(12, 15, 12, 21, false, Hidden)));
		Check("magnetron: freed", wave.PointData2_Pointer == nullptr && canvas.Unlocks == 1);
	}

	// Sonic, FacingIndex 6 (west), past the tail: up and left, two in.
	{
		Depth depth(22);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 6);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawSonic(&At, &tight);
		Check("sonic west: past the tail, up and left", canvas.Words
			== Shaded(wave, before, &WaveClass::ShadeSonicPixel, Walk(12, 14, 15, 21, true, Hidden)));
	}

	// Magnetron, FacingIndex 7, straight walk, tight bounds.
	{
		Depth depth(0);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Magnetron, 7);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawMagnetron(&At, &tight);
		Check("magnetron north-west: three pixels inside", canvas.Words
			== Shaded(wave, before, &WaveClass::ShadeMagneticPixel, Walk(13, 13, 16, 20, true, Hidden)));
	}

	// The rows cut at the bounds' bottom (14), the walk keeping to rows 3
	// to 11: nothing.
	{
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 2);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		RectangleStruct const shallow{0, 0, 40, 14};
		wave.DrawSonic(&At, &shallow);
		Check("sonic: rows past the bounds, none inside: nothing", canvas.Words == before);
	}

	// No lock: nothing, no rows made, no unlock.
	{
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 2);
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		canvas.Refuse = true;
		wave.DrawSonic(&At, &wide);
		canvas.Refuse = false;
		Check("sonic: no lock, nothing", canvas.Words == before && canvas.Locks == 1 && canvas.Unlocks == 0
			&& wave.PointData2_Pointer == nullptr && wave.PointData2_X == 0);
	}

	// No polygon (a single point): unlocked, nothing.
	{
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Sonic, 2);
		wave.PointData_Counter = 1;
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawSonic(&At, &wide);
		Check("sonic: no rows, unlocked, nothing", canvas.Words == before && canvas.Locks == 1 && canvas.Unlocks == 1);
	}
}

// 0x4208 (red 64, green 64, blue 64 as bytes) at LaserEC 160: red 64 +
// 40 = 104, blue 64 + 60 = 124, green kept: 0x6A0F. At 0xFFFF everything
// is cut to 255: 0xFFFF again.
void Lasers(WaveClass & wave, Canvas & canvas)
{
	auto fill = [&](unsigned short value) {
		for (unsigned short & word : canvas.Words) {
			word = value;
		}
		canvas.Locks = 0;
		canvas.Unlocks = 0;
	};
	// Which pixels changed, in reading order.
	auto changed = [&](unsigned short value) {
		std::vector<Pixel> pixels;
		for (int y = 0; y < Rows; ++y) {
			for (int x = 0; x < Cols; ++x) {
				if (canvas.At(x, y) != 0x4208) {
					if (canvas.At(x, y) != value) {
						pixels.push_back(Pixel{-1, -1});
					}
					pixels.push_back(Pixel{x, y});
				}
			}
		}
		return pixels;
	};
	auto same = [](std::vector<Pixel> const & a, std::vector<Pixel> const & b) {
		if (a.size() != b.size()) {
			return false;
		}
		for (std::size_t i = 0; i < a.size(); ++i) {
			if (a[i].X != b[i].X || a[i].Y != b[i].Y) {
				return false;
			}
		}
		return true;
	};

	RectangleStruct const wide{0, 0, 40, 32};

	// Not at the highest detail: nothing, not even a lock.
	{
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Laser, 3);
		wave.LaserEC = 160;
		fill(0x4208);
		GameOptionsClass::Instance.DetailLevel = 1;
		wave.DrawLaser(&At, &wide);
		Check("laser: detail 1, nothing", changed(0x6A0F).empty() && canvas.Locks == 0);
	}
	GameOptionsClass::Instance.DetailLevel = 2;

	// Every pixel in front of the depth buffer.
	{
		Depth depth(0);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Laser, 6);
		wave.LaserEC = 160;
		fill(0x4208);
		wave.DrawLaser(&At, &wide);
		Check("laser: 37 pixels, redder and bluer", same(changed(0x6A0F), Walk(12, 15, 12, 21, false, Hidden)));
		Check("laser: unlocked, freed", canvas.Locks == 1 && canvas.Unlocks == 1 && wave.PointData2_Pointer == nullptr);
	}

	// The bounds' far edges are drawn on: columns 14 to 19 of a rectangle
	// 5 wide from 14, rows 12 and 13 of one 13 high.
	{
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::BigLaser, 2);
		wave.LaserEC = 160;
		fill(0x4208);
		RectangleStruct const bounds{14, 0, 5, 13};
		wave.DrawLaser(&At, &bounds);
		Check("laser: the far edges included", same(changed(0x6A0F), Walk(12, 13, 14, 19, false, {})));
	}

	// Past the tail: two pixels inside (columns 16 and 17; rows 12 to 15
	// of a rectangle 2 to 38).
	{
		Depth depth(22);
		HideSome(depth);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Laser, 2);
		wave.LaserEC = 160;
		fill(0x4208);
		RectangleStruct const bounds{14, 0, 5, 40};
		wave.DrawLaser(&At, &bounds);
		Check("laser: past the tail, two pixels in", same(changed(0x6A0F), Walk(12, 15, 16, 17, false, {Pixel{16, 12}})));
	}

	// White stays white (everything cut to 255).
	{
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Laser, 2);
		wave.LaserEC = 160;
		fill(0xFFFF);
		wave.DrawLaser(&At, &wide);
		bool white = true;
		for (unsigned short word : canvas.Words) {
			white = white && word == 0xFFFF;
		}
		Check("laser: white is cut to white", white && canvas.Unlocks == 1);
	}

	// LaserEC 16: red + 4, blue + 6 (0x4208: red 68 -> 8, blue 70 -> 8;
	// unchanged words), LaserEC 40: red + 10 -> 74 -> 9, blue + 15 -> 79
	// -> 9: 0x4A09.
	{
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, WaveType::Laser, 2);
		wave.LaserEC = 16;
		fill(0x4208);
		wave.DrawLaser(&At, &wide);
		Check("laser: 16 too little to show", changed(0x4208).empty());
		Prepare(wave, WaveType::Laser, 2);
		wave.LaserEC = 40;
		wave.DrawLaser(&At, &wide);
		Check("laser: 40", same(changed(0x4A09), Walk(12, 15, 12, 21, false, {})));
	}
}

// DrawIt: the drawer of the Type (fog of war on: no place is fogged).
void Dispatch(WaveClass & wave, Canvas & canvas)
{
	RectangleStruct const wide{0, 0, 40, 32};
	ScenarioClass::Instance->SpecialFlags |= static_cast<unsigned>(ScenarioFlag::FogOfWar);
	struct Case
	{
		WaveType Type;
		char const * Name;
	};
	Case const cases[] = {{WaveType::Sonic, "DrawIt: sonic"}, {WaveType::BigLaser, "DrawIt: big laser"},
		{WaveType::Laser, "DrawIt: laser"}, {WaveType::Magnetron, "DrawIt: magnetron"}};
	for (Case const & c : cases) {
		Depth depth(0);
		ZBuffer::Instance = &depth.Buffer;
		Prepare(wave, c.Type, 2);
		wave.LaserEC = 160;
		Paint(canvas);
		std::vector<unsigned short> const before = canvas.Words;
		wave.DrawIt(&At, &wide);
		std::vector<unsigned short> const drawn = canvas.Words;
		canvas.Words = before;
		Prepare(wave, c.Type, 2);
		if (c.Type == WaveType::Sonic) {
			wave.DrawSonic(&At, &wide);
		} else if (c.Type == WaveType::Magnetron) {
			wave.DrawMagnetron(&At, &wide);
		} else {
			wave.DrawLaser(&At, &wide);
		}
		Check(c.Name, drawn == canvas.Words && drawn != before);
	}
	ScenarioClass::Instance->SpecialFlags = 0;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Surface * const savedTemp = DSurface::Temp;
	RectangleStruct const savedView = DSurface::ViewBounds;
	ZBuffer * const savedDepth = ZBuffer::Instance;
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;

	Canvas canvas;
	DSurface::Temp = &canvas;
	DSurface::ViewBounds = RectangleStruct{0, 4, 40, 28};
	{
		WaveClass wave; // makes the tables
		Ripples(wave, canvas);
		Lasers(wave, canvas);
		Dispatch(wave, canvas);
	}

	GameOptionsClass::Instance.DetailLevel = savedDetail;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
	ZBuffer::Instance = savedDepth;
	DSurface::ViewBounds = savedView;
	DSurface::Temp = savedTemp;
	ScenarioClass::Instance = savedScenario;

	if (failures == 0) {
		std::printf("w13u_wavedraw: all passed\n");
		return 0;
	}
	return 1;
}
