// The ion cannon's blast, wave 16b (middle range): the ripple frames, the
// update that shoves and tilts the units around the impact, the drawing
// that bends the picture under the ripple, and the two list walks.
//
// Expected values: the ripple pixels, the frame sums and the two tilts
// from a small Python model of the executable's functions (Math::sqrt's
// and Math::sin's tables rebuilt as runtime/math.cpp builds them, the
// arithmetic run with round-to-nearest; the nearest rounding boundary in
// frame 7 is 4e-4 away, far beyond the last-bit difference of the chopped
// arithmetic); everything else by hand from the disassembly. The first
// frame's strike (animations, MapClass::DamageArea, the flash) needs a
// whole map and is not run here.
#include "fakes.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "graphics/zbuffer.h"
#include "ionblast/ionblastclass.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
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

unsigned char RipplePixel(int frame, int x, int y)
{
	auto const * const bits = static_cast<unsigned char const *>(IonBlastClass::Ripples[frame]->Buffer.Block);
	return bits[y * 0x200 + x];
}

// The four mirrored pixels of quarter point (x, y) all hold `value`.
bool Mirrored(int frame, int x, int y, unsigned char value)
{
	return RipplePixel(frame, 256 + x, 128 + y) == value && RipplePixel(frame, 256 - x, 128 + y) == value
		&& RipplePixel(frame, 256 + x, 128 - y) == value && RipplePixel(frame, 256 - x, 128 - y) == value;
}

void FrameSums(int frame, int & written, long & sum)
{
	written = 0;
	sum = 0;
	for (int i = 0; i < 0x20000; ++i) {
		unsigned char const value = RipplePixel(frame, i % 0x200, i / 0x200);
		written += value != 0xFF ? 1 : 0;
		sum += value;
	}
}

void TestRipples()
{
	IonBlastClass::Init_Ripples();
	Check("ripples: made", IonBlastClass::RipplesMade);
	bool all = true;
	for (BSurface * picture : IonBlastClass::Ripples) {
		all = all && picture != nullptr && picture->GetWidth() == 0x200 && picture->GetHeight() == 0x100
			&& picture->GetBytesPerPixel() == 1 && picture->LockLevel == 1; // quirk: left locked
	}
	Check("ripples: 80 pictures of 512 x 256 bytes, each left locked", all);

	// Frame 0: the band is [-57, 0]; only the centre, whose wave
	// (sin(38 * 0.11) * 3.5 + 3) + 0.5 = 0.484 truncates to ring 0.
	Check("frame 0: the centre is ring 0", RipplePixel(0, 256, 128) == 0);
	Check("frame 0: the rest untouched", RipplePixel(0, 257, 128) == 0xFF && RipplePixel(0, 0, 0) == 0xFF
		&& RipplePixel(0, 511, 255) == 0xFF);

	// Frame 1: [-48.465, 7.1125]. Centre 2.613 -> height 2 -> RingIndex(0,
	// 2) = 15; (4, 0) 1.202 -> 1 -> 4; (7, 0) 0.506 -> 0; (0, 3) is 6
	// away (vertical distances count twice): 0.701 -> 0; (8, 0) and
	// (0, 4) are 8 away, past the band.
	Check("frame 1: centre ring 15", RipplePixel(1, 256, 128) == 15);
	Check("frame 1: (4, 0) ring 4, mirrored", Mirrored(1, 4, 0, 4));
	Check("frame 1: (7, 0) ring 0", Mirrored(1, 7, 0, 0));
	Check("frame 1: (0, 3) ring 0", Mirrored(1, 0, 3, 0));
	Check("frame 1: (5, 1) ring 0", Mirrored(1, 5, 1, 0));
	Check("frame 1: 8 away untouched", Mirrored(1, 8, 0, 0xFF) && Mirrored(1, 0, 4, 0xFF));
	int written = 0;
	long sum = 0;
	FrameSums(1, written, sum);
	Check("frame 1: 77 pixels written, sum 33403906", written == 77 && sum == 33403906);

	// Frame 7: [2.745, 49.7875]. (41, 0) 2.023 -> 15; (30, 0) 4.390 ->
	// RingIndex(0, 4) = 61; (20, 10) 28.28 away, 4.615 -> 61; (10, 0)
	// 2.437 -> 15; (2, 0) inside the band's inner edge.
	Check("frame 7: (41, 0) ring 15", Mirrored(7, 41, 0, 15));
	Check("frame 7: (30, 0) ring 61", Mirrored(7, 30, 0, 61));
	Check("frame 7: (20, 10) ring 61", Mirrored(7, 20, 10, 61));
	Check("frame 7: (10, 0) ring 15", Mirrored(7, 10, 0, 15));
	Check("frame 7: (2, 0) untouched", Mirrored(7, 2, 0, 0xFF));
	FrameSums(7, written, sum);
	Check("frame 7: 3880 pixels written, sum 32545014", written == 3880 && sum == 32545014);
	// Frame 20: [113.7, 142.25]; (120, 30) is 134.16 away: 1.183 -> 4.
	Check("frame 20: (120, 30) ring 4", Mirrored(20, 120, 30, 4));
	FrameSums(20, written, sum);
	Check("frame 20: 11516 pixels written, sum 30575072", written == 11516 && sum == 30575072);

	BSurface * const first = IonBlastClass::Ripples[0];
	IonBlastClass::Init_Ripples();
	Check("ripples: made once", IonBlastClass::Ripples[0] == first);

	IonBlastClass::Free_Ripples();
	all = true;
	for (BSurface * picture : IonBlastClass::Ripples) {
		all = all && picture == nullptr;
	}
	Check("free: every picture gone", all);
	Check("free: still marked made", IonBlastClass::RipplesMade);
	IonBlastClass::Init_Ripples();
	Check("free: so no new ones (quirk)", IonBlastClass::Ripples[0] == nullptr);
}

// A ripple frame of the test's own: 0xFF but for the pixels set.
BSurface * Planted(int frame)
{
	auto * const picture = new BSurface(0x200, 0x100, 1, nullptr);
	picture->Fill(0xFFu);
	IonBlastClass::Ripples[frame] = picture;
	return picture;
}

void Plant(BSurface * picture, int x, int y, int value)
{
	static_cast<unsigned char *>(picture->Buffer.Block)[y * 0x200 + x] = static_cast<unsigned char>(value);
}

// A 512 x 512 map with real cells around (cx, cy).
struct Board
{
	Board(int cx, int cy, int spread) : Cells(0x40000, nullptr), Storage(static_cast<std::size_t>((2 * spread + 1) * (2 * spread + 1)))
	{
		SavedItems = MapClass::Instance.Cells.Items;
		SavedCapacity = MapClass::Instance.Cells.Capacity;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		int used = 0;
		for (int y = cy - spread; y <= cy + spread; ++y) {
			for (int x = cx - spread; x <= cx + spread; ++x) {
				CellClass & cell = Storage[static_cast<std::size_t>(used++)];
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
	}
	~Board()
	{
		for (CellClass & cell : Storage) {
			cell.FirstObject = nullptr;
		}
		MapClass::Instance.Cells.Items = SavedItems;
		MapClass::Instance.Cells.Capacity = SavedCapacity;
	}
	// Puts `object` at the head of its cell's list.
	void Place(ObjectClass & object, int x, int y)
	{
		CellClass & cell = *Cells[static_cast<std::size_t>(y * 0x200 + x)];
		object.NextObject = cell.FirstObject;
		cell.FirstObject = &object;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	CellClass ** SavedItems = nullptr;
	int SavedCapacity = 0;
};

// The one tactical view of the tests (its constructor makes itself
// TacticalClass::Instance).
TacticalClass & TheTactical()
{
	static TacticalClass tactical;
	return tactical;
}

struct View
{
	explicit View(Point2D position)
	{
		TacticalClass & tactical = TheTactical();
		Saved = TacticalClass::Instance;
		TacticalClass::Instance = &tactical;
		tactical.TacticalPos = position;
		SavedFactor = TacticalClass::HeightToPixelFactor;
		TacticalClass::HeightToPixelFactor = 0.0;
		SavedBound = TacticalClass::view_bound;
		TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
	}
	~View()
	{
		TacticalClass::Instance = Saved;
		TacticalClass::HeightToPixelFactor = SavedFactor;
		TacticalClass::view_bound = SavedBound;
	}
	TacticalClass * Saved = nullptr;
	double SavedFactor = 0.0;
	RectangleStruct SavedBound{};
};

// A unit of the test: kind, place, facing, and a type with a voxel.
struct Unit
{
	Unit(AbstractType kind, UnitTypeClass & type, CoordStruct location) : Foot(kind)
	{
		Foot.TypePtr = &type;
		Foot.Location = location;
		Foot.PrimaryFacing.SetCurrent(DirStruct{0x3FFF, 0});
		Foot.SpeedPercentage = 1.0;
		Foot.AngleRotatedSideways = 9.0f;
		Foot.AngleRotatedForwards = 9.0f;
	}
	bool Untouched() const
	{
		return Foot.SpeedPercentage == 1.0 && !Foot.IonRippleBump && Foot.AngleRotatedSideways == 9.0f
			&& Foot.AngleRotatedForwards == 9.0f;
	}
	FakeFoot Foot;
};

void TestUpdate()
{
	View const view(Point2D{0, 0});
	Board board(20, 20, 4);
	// Kept for the whole run (a type's destructor announces itself to the
	// rules, which these tests do not have).
	static UnitTypeClass & loaded = *new UnitTypeClass;
	static UnitTypeClass & unread = *new UnitTypeClass;
	VoxLib goodVoxel;
	VoxLib badVoxel;
	badVoxel.Initialized = true; // the file could not be read
	loaded.MainVoxel.VXL = &goodVoxel;
	unread.MainVoxel.VXL = &badVoxel;

	// The impact in the middle of cell (20, 20); its screen point is
	// (0, 615). One cell east is 30 right and 15 down: 33.54 away, so 41
	// with the 8, ripple pixel (297, 128); two cells south is (-60, 30),
	// 67 + 8 = 75 (pixel 331); three cells south-east (0, 90), 98 (pixel
	// 354); four cells east (120, 60), 142 (pixel 398).
	CoordStruct const centre{20 * 256 + 128, 20 * 256 + 128, 0};
	IonBlastClass blast(centre);
	blast.Lifetime = 5;
	BSurface * const ripple = Planted(5);
	Plant(ripple, 297, 128, 15); // RingOffset(15) = (0, 2)
	Plant(ripple, 331, 128, 0);
	Plant(ripple, 398, 128, 15);

	Unit east(AbstractType::Unit, loaded, CoordStruct{centre.X + 256, centre.Y, 0});            // ring 15
	Unit south(AbstractType::Infantry, loaded, CoordStruct{centre.X, centre.Y + 512, 0});       // ring 0
	Unit north(AbstractType::Unit, loaded, CoordStruct{centre.X, centre.Y - 512, 0});           // ring 0
	Unit corner(AbstractType::Unit, loaded, CoordStruct{centre.X + 768, centre.Y + 768, 0});    // 0xFF
	Unit building(AbstractType::Building, loaded, CoordStruct{centre.X + 256, centre.Y, 0});   // not a foot kind
	Unit unreadVoxel(AbstractType::Unit, unread, CoordStruct{centre.X + 256, centre.Y, 0});    // ring 15, no voxel
	Unit far(AbstractType::Unit, loaded, CoordStruct{centre.X + 1024, centre.Y, 0});           // outside the 7 x 7
	board.Place(east.Foot, 21, 20);
	board.Place(building.Foot, 21, 20);
	board.Place(unreadVoxel.Foot, 21, 20);
	board.Place(south.Foot, 20, 22);
	board.Place(north.Foot, 20, 18);
	board.Place(corner.Foot, 23, 23);
	board.Place(far.Foot, 24, 20);

	blast.Update();
	Check("update: one frame older", blast.Lifetime == 6);
	// East: ring 15 stops it and sets the byte (2 * 2, so true); facing
	// 0x3FFF is angle 0 (sin 0, cos 1); the direction (-1, 0) gives ahead
	// -1 and side 0; the wave's slope 256 away on frame 5 is -0.06453.
	Check("update: east stopped", east.Foot.SpeedPercentage == 0.0 && east.Foot.IonRippleBump);
	Check("update: east tilted forwards", east.Foot.AngleRotatedForwards == -0.4054643511772156f
		&& east.Foot.AngleRotatedSideways == 0.0f);
	// South: ring 0 does not stop it; the direction (0, 1) gives ahead 0
	// and side 1 (no flip); the slope 512 away is 0.034344.
	Check("update: south not stopped", south.Foot.SpeedPercentage == 1.0 && !south.Foot.IonRippleBump);
	Check("update: south tilted sideways", south.Foot.AngleRotatedSideways == 0.21579138934612274f
		&& south.Foot.AngleRotatedForwards == 0.0f);
	// North: the direction (0, -1); the side comes out 1 and turning it
	// back misses the direction by 2, so it flips.
	Check("update: north tilted the other way", north.Foot.AngleRotatedSideways == -0.21579138934612274f
		&& north.Foot.AngleRotatedForwards == 0.0f && north.Foot.SpeedPercentage == 1.0);
	Check("update: 0xFF leaves it alone", corner.Untouched());
	Check("update: a building kind is skipped", building.Untouched());
	Check("update: an unread voxel is stopped, not tilted", unreadVoxel.Foot.SpeedPercentage == 0.0
		&& unreadVoxel.Foot.IonRippleBump && unreadVoxel.Foot.AngleRotatedSideways == 9.0f
		&& unreadVoxel.Foot.AngleRotatedForwards == 9.0f);
	Check("update: four cells away is not looked at", far.Untouched());
	// Each foot within reach locked the frame once (east, unread, south,
	// north, corner): never unlocked.
	Check("update: the frame stays locked (quirk)", ripple->LockLevel == 5);

	// The psychic dominator's blast: only older.
	east.Foot.SpeedPercentage = 1.0;
	blast.DisableIonBeam = 1;
	blast.Update();
	Check("update: no beam, only older", blast.Lifetime == 7 && east.Foot.SpeedPercentage == 1.0 && ripple->LockLevel == 5);

	// FIX IonUpdateNoRipples: no frame, nothing read (the executable reads
	// through the null surface).
	if constexpr (Fixes::Enabled) {
		blast.DisableIonBeam = 0;
		blast.Update();
		Check("update: no frame 7, nothing done", blast.Lifetime == 8 && east.Foot.SpeedPercentage == 1.0);
	} else {
		blast.Lifetime = 8; // one frame older, as the update would leave it
	}

	// At 0x4F frames the blast goes.
	int const count = IonBlastClass::Array.Count;
	auto * const old = new IonBlastClass(centre);
	old->Lifetime = 0x4F;
	Check("update: the old one listed", IonBlastClass::Array.Count == count + 1);
	old->Update(); // frees it
	Check("update: at 0x4F it leaves the list", IonBlastClass::Array.Count == count
		&& IonBlastClass::Array.Items[count - 1] == &blast);

	// UpdateAll: from the last to the first; one leaves on the way.
	auto * const first = new IonBlastClass(centre);
	auto * const last = new IonBlastClass(centre);
	first->DisableIonBeam = 1;
	last->DisableIonBeam = 1;
	first->Lifetime = 3;
	last->Lifetime = 0x4F;
	blast.DisableIonBeam = 1;
	IonBlastClass::UpdateAll();
	Check("update all: the last one gone, the others older", IonBlastClass::Array.Count == count + 1
		&& IonBlastClass::Array.Items[count] == first && first->Lifetime == 4 && blast.Lifetime == 9);
	delete first;

	loaded.MainVoxel.VXL = nullptr;
	unread.MainVoxel.VXL = nullptr;
	IonBlastClass::Free_Ripples();
}

unsigned short Pattern(int x, int y)
{
	return static_cast<unsigned short>(y * 640 + x + 1);
}

unsigned short & PixelAt(BSurface & surface, int x, int y)
{
	return static_cast<unsigned short *>(surface.Buffer.Block)[y * 640 + x];
}

// The pixels of `surface` that no longer hold Pattern.
int Changed(BSurface & surface)
{
	int changed = 0;
	for (int y = 0; y < 400; ++y) {
		for (int x = 0; x < 640; ++x) {
			changed += PixelAt(surface, x, y) != Pattern(x, y) ? 1 : 0;
		}
	}
	return changed;
}

struct Screen
{
	explicit Screen(int depthRows) : Temp(640, 400), Depth(RectangleStruct{0, 0, 640, depthRows})
	{
		for (int y = 0; y < 400; ++y) {
			for (int x = 0; x < 640; ++x) {
				PixelAt(Temp, x, y) = Pattern(x, y);
			}
		}
		SavedTemp = DSurface::Temp;
		DSurface::Temp = &Temp;
		SavedViewBounds = DSurface::ViewBounds;
		DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
		SavedDepth = ZBuffer::Instance;
		ZBuffer::Instance = &Depth;
		SavedDetail = GameOptionsClass::Instance.DetailLevel;
		GameOptionsClass::Instance.DetailLevel = 2;
	}
	~Screen()
	{
		DSurface::Temp = SavedTemp;
		DSurface::ViewBounds = SavedViewBounds;
		ZBuffer::Instance = SavedDepth;
		GameOptionsClass::Instance.DetailLevel = SavedDetail;
		Depth.ReleaseSurface();
	}
	unsigned short & DepthAt(int x, int y) { return *static_cast<unsigned short *>(Depth.GetBuffer(x, y)); }
	BSurface Temp;
	ZBuffer Depth;
	Surface * SavedTemp = nullptr;
	RectangleStruct SavedViewBounds{};
	ZBuffer * SavedDepth = nullptr;
	int SavedDetail = 0;
};

// The blast at (2560, 2560, 0) is at map pixel (0, 300); the view at
// (-300, 100) puts it on screen at (300, 200), so the ripple's picture
// covers (44, 72) to (555, 327) whole. RingOffset(1) is (1, -1), which on
// a pitch of 1280 bytes is -1279, moved twice: one pixel right, two rows
// up. RingOffset(15) is (0, 2): four rows down.
void DrawScene(int depthRows, char const * path)
{
	char label[96];
	Screen screen(depthRows);
	View const view(Point2D{-300, 100});
	IonBlastClass blast(CoordStruct{2560, 2560, 0});
	blast.Lifetime = 3;
	BSurface * const ripple = Planted(3);
	Plant(ripple, 100, 50, 1);   // (144, 122) from (145, 120)
	Plant(ripple, 200, 100, 15); // (244, 172) from (244, 176)
	Plant(ripple, 300, 60, 1);   // (344, 132): nearer depth word, kept
	Plant(ripple, 10, 10, 0);    // ring 0: kept
	Plant(ripple, 400, 20, 1);   // (444, 92): depth word equal to the ripple's, kept
	Plant(ripple, 401, 21, 1);   // (445, 93): one beyond, drawn
	screen.DepthAt(344, 132) = 0;
	// The ripple's depth: 0x8000 - AdjustForZ(0) (0) - 72 - 3, one less
	// each row: row 20 is 0x8000 - 95, row 21 0x8000 - 96.
	screen.DepthAt(444, 92) = 0x8000 - 95;
	screen.DepthAt(445, 93) = 0x8000 - 95;

	IonBlastClass::DrawAll();
	std::snprintf(label, sizeof label, "draw (%s): offsets for pitch 1280", path);
	Check(label, IonBlastClass::PixelOffsetsPitch == 1280 && IonBlastClass::PixelOffsets[0] == 0
		&& IonBlastClass::PixelOffsets[1] == -1279 && IonBlastClass::PixelOffsets[15] == 2560
		&& IonBlastClass::PixelOffsets[288] == -8 * 1280 + 7);
	std::snprintf(label, sizeof label, "draw (%s): three pixels bent", path);
	Check(label, Changed(screen.Temp) == 3 && PixelAt(screen.Temp, 144, 122) == Pattern(145, 120)
		&& PixelAt(screen.Temp, 244, 172) == Pattern(244, 176) && PixelAt(screen.Temp, 445, 93) == Pattern(446, 91));
	std::snprintf(label, sizeof label, "draw (%s): both unlocked", path);
	Check(label, screen.Temp.LockLevel == 0 && ripple->LockLevel == 0);

	// Not again for the same pitch.
	IonBlastClass::PixelOffsets[0] = 99;
	IonBlastClass::DrawAll();
	Check("draw: offsets kept for the same pitch", IonBlastClass::PixelOffsets[0] == 99);
	IonBlastClass::PixelOffsets[0] = 0;
	IonBlastClass::Free_Ripples();
}

void TestDraw()
{
	// A depth buffer as tall as the view: the rows are read in a run.
	DrawScene(400, "run");
	// A shorter one: the rectangle's rows run past the buffer's tail, so
	// each depth word is asked for.
	DrawScene(300, "each word");

	Screen screen(400);
	IonBlastClass blast(CoordStruct{2560, 2560, 0});
	blast.Lifetime = 3;
	BSurface * const ripple = Planted(3);
	Plant(ripple, 100, 50, 1);
	{
		View const view(Point2D{-300, 100});
		GameOptionsClass::Instance.DetailLevel = 1;
		blast.Draw();
		Check("draw: only at detail level 2", Changed(screen.Temp) == 0);
		GameOptionsClass::Instance.DetailLevel = 2;
		// FIX IonDrawNoRipple: no frame, nothing drawn (the executable
		// reads through the null surface).
		if constexpr (Fixes::Enabled) {
			blast.Lifetime = 4;
			blast.Draw();
			Check("draw: no frame, nothing drawn", Changed(screen.Temp) == 0);
			blast.Lifetime = 3;
		}
	}
	{
		View const view(Point2D{-2000, 100});
		blast.Draw();
		Check("draw: off screen, nothing", Changed(screen.Temp) == 0 && ripple->LockLevel == 0);
	}
	{
		// On screen at (300, 100): the top 28 rows of the picture are
		// clipped off. Picture row 28 is screen row 0, whose ring point
		// two rows up is off the surface (kept with FIX
		// IonDrawOutsideSurface; the executable reads whatever lies
		// there); row 30 is screen row 2, which reads row 0.
		if constexpr (Fixes::Enabled) {
			View const view(Point2D{-300, 200});
			Plant(ripple, 100, 50, 0xFF);
			Plant(ripple, 100, 28, 1);
			Plant(ripple, 100, 30, 1);
			blast.Draw();
			Check("draw: clipped at the top; the ring point above the surface kept",
				Changed(screen.Temp) == 1 && PixelAt(screen.Temp, 144, 2) == Pattern(145, 0));
		}
	}
	IonBlastClass::Free_Ripples();
}

} // namespace

int main()
{
	// VERIFIES 0x53D330
	// VERIFIES 0x53D550
	TestRipples();
	// VERIFIES 0x53CBE0
	// VERIFIES 0x53D310
	TestUpdate();
	// VERIFIES 0x53D580
	// VERIFIES 0x53D850
	TestDraw();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
