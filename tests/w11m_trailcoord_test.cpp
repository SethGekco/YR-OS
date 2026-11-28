// The line trails' frame update, and a point along a facing (wave 11b,
// middle range).
// VERIFIES 0x556B70 (LineTrail::Update)
// VERIFIES 0x556D40 (LineTrail::UpdateAll)
// VERIFIES 0x50E3A0 (HouseClass::CoordAlong)
//
// Expected values by hand from the disassembly. The trails drawn are seen
// through the Composite surface's Lock: with no ZBuffer the line drawer
// stops right after it, once per line, at the line's left end (the drawing
// itself, 0x556C00, is verified by w12a_linetrail_test).
// CoordAlong's cases read only exact or well-separated entries of the
// executable's float sine table (separately verified): index 0 (0),
// 0x800 (1), 0x400 and 0xC00 (both float sin(pi/4), 0.70710677), 0x17FF
// and 0x1FFF (float -cos and -sin of 2 pi / 8192).
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "linetrail/linetrail.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "fakes.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// The Composite surface: records where each line locks it.
struct TrailSurface : Surface
{
	TrailSurface() : Surface(640, 400) {}
	void * Lock(int x, int y) override
	{
		Locks.push_back(Point2D{x, y});
		return nullptr;
	}
	bool Unlock() override { return true; }
	std::vector<Point2D> Locks;
};

bool Locked(TrailSurface const & surface, std::vector<Point2D> const & expected)
{
	if (surface.Locks.size() != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < expected.size(); ++i) {
		if (surface.Locks[i].X != expected[i].X || surface.Locks[i].Y != expected[i].Y) {
			return false;
		}
	}
	return true;
}

void TestUpdate()
{
	int const before = LineTrail::Array.Count;
	FakeObject owner;
	LineTrail trail;
	trail.Owner = &owner;
	owner.Location = CoordStruct{100, 200, 0};

	// Moved off the newest node (slot 0, the zero position): the ring steps
	// back to 31 and that node takes the position at 0xFF; then every node
	// drops 16, not below 0.
	trail.Update();
	Check("update: new node at 31", trail.ActiveSlot == 31 && Same(trail.Trails[31].Position, CoordStruct{100, 200, 0}));
	Check("update: it faded once", trail.Trails[31].Value == 0xFF - 16);
	bool othersZero = true;
	for (int i = 0; i < 31; ++i) {
		othersZero = othersZero && trail.Trails[i].Value == 0;
	}
	Check("update: the others stay at 0", othersZero);

	// Not moved: no new node, only the fading.
	trail.Update();
	Check("update: still", trail.ActiveSlot == 31 && trail.Trails[31].Value == 0xFF - 32);

	// Moved in Z alone: a new node at 30.
	owner.Location = CoordStruct{100, 200, 5};
	trail.Update();
	Check("update: Z alone moves", trail.ActiveSlot == 30 && Same(trail.Trails[30].Position, CoordStruct{100, 200, 5})
		&& trail.Trails[30].Value == 0xFF - 16 && trail.Trails[31].Value == 0xFF - 48);

	// Every node visited once: distinct values, each down by Decrement.
	trail.Owner = nullptr;
	trail.ActiveSlot = 9;
	trail.Decrement = 7;
	for (int i = 0; i < 32; ++i) {
		trail.Trails[i].Value = 100 + i;
	}
	trail.Trails[20].Value = 3;
	trail.Update();
	bool once = trail.ActiveSlot == 9;
	for (int i = 0; i < 32; ++i) {
		once = once && trail.Trails[i].Value == (i == 20 ? 0 : 93 + i);
	}
	Check("update: each node once, clamped at 0", once);

	// No owner: no new node however the positions stand.
	Check("update: no owner, no node", Same(trail.Trails[9].Position, CoordStruct{0, 0, 0}));

	// Slot 0 of a moved owner wraps to 31; slot 5 steps to 4.
	trail.Owner = &owner;
	trail.ActiveSlot = 5;
	trail.Decrement = 0;
	owner.Location = CoordStruct{-1, -2, -3};
	trail.Update();
	Check("update: 5 steps to 4", trail.ActiveSlot == 4 && trail.Trails[4].Value == 0xFF
		&& Same(trail.Trails[4].Position, CoordStruct{-1, -2, -3}));
	trail.Owner = nullptr;
	LineTrail::Array.Count = before;
}

void TestUpdateAll()
{
	int const before = LineTrail::Array.Count;
	static TacticalClass tactical;
	tactical.TacticalPos = Point2D{0, 0};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.0;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	TrailSurface composite;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &composite;

	// Client points (x * 60 / 2 - y * 60 / 2, x * 30 / 2 + y * 30 / 2, each
	// / 256): the owner's (2560, 2560) is (0, 300), a's old node (2560, 0)
	// is (300, 150); c's nodes (1280, 1280) and (2560, 1280) are (0, 150)
	// and (150, 225).
	FakeObject owner;
	owner.Location = CoordStruct{2560, 2560, 0};
	LineTrail * const a = new LineTrail; // owned: kept and drawn, its new node to its old one
	LineTrail * const b = new LineTrail; // ownerless, newest at 10: fades to 0, removed
	LineTrail * const c = new LineTrail; // ownerless, newest at 200: drawn to its next node
	LineTrail * const d = new LineTrail; // owned, newest at 0 after the update: kept, nothing drawn
	a->Owner = &owner;
	a->Trails[0].Position = CoordStruct{2560, 0, 0};
	b->Trails[0].Value = 10;
	c->Trails[0].Value = 200;
	c->Trails[0].Position = CoordStruct{1280, 1280, 0};
	c->Trails[1].Position = CoordStruct{2560, 1280, 0};
	d->Owner = &owner;
	d->Decrement = 0x100;
	// The executable updates a null entry before its own null test (a
	// fault, FIX LineTrailNullEntry): the gap after a is a null only with
	// the fix, else a fifth owned trail with nothing to draw (as d).
	LineTrail * const gap = Fixes::Enabled ? nullptr : new LineTrail;
	if (gap != nullptr) {
		gap->Owner = &owner;
		gap->Decrement = 0x100;
	}
	LineTrail::Array.Count = before;
	LineTrail::Array.AddItem(a);
	LineTrail::Array.AddItem(gap);
	LineTrail::Array.AddItem(b);
	LineTrail::Array.AddItem(c);
	LineTrail::Array.AddItem(d);

	LineTrail::UpdateAll();
	Check("all: drawn from the last, past the removed one and the gap (c's line, then a's)",
		Locked(composite, {{0, 150}, {0, 300}}));
	Check("all: b taken out", LineTrail::Array.Count == before + 4 && LineTrail::Array.Items[before] == a
		&& LineTrail::Array.Items[before + 1] == gap && LineTrail::Array.Items[before + 2] == c
		&& LineTrail::Array.Items[before + 3] == d);
	Check("all: each updated once", a->ActiveSlot == 31 && a->Trails[31].Value == 0xFF - 16 && c->Trails[0].Value == 184
		&& d->ActiveSlot == 31 && d->Trails[31].Value == 0);

	// c fades out over more frames, then goes too; the owned ones stay.
	c->Decrement = 100;
	composite.Locks.clear();
	LineTrail::UpdateAll();
	Check("all: c at 84, drawn", Locked(composite, {{0, 150}, {0, 300}}) && c->Trails[0].Value == 84);
	composite.Locks.clear();
	LineTrail::UpdateAll();
	Check("all: c gone", Locked(composite, {{0, 300}}) && LineTrail::Array.Count == before + 3
		&& LineTrail::Array.Items[before + 2] == d);

	LineTrail::Array.Count = before;
	delete a;
	delete d;
	if constexpr (!Fixes::Enabled) {
		delete gap;
	}
	DSurface::Composite = savedComposite;
	DSurface::ViewBounds = savedView;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
}

void TestCoordAlong()
{
	CoordStruct result{-9, -9, -9};
	CoordStruct const from{1000, 2000, 7};

	// Facing 0x3FFF: angle -0, sine 0, cosine 1: straight along +X.
	Check("along: the answer is result", HouseClass::CoordAlong(&result, from, DirStruct{0x3FFF, 0}, 256) == &result);
	Check("along: 0x3FFF, +X", Same(result, CoordStruct{1256, 2000, 7}));

	// Facing 0x2000: both read 0.70710677; 256 of it is 181.019, chopped.
	HouseClass::CoordAlong(&result, from, DirStruct{0x2000, 0}, 256);
	Check("along: 0x2000", Same(result, CoordStruct{1181, 1818, 7}));
	// Truncated toward zero on the negative side: -818.98 is -818.
	HouseClass::CoordAlong(&result, CoordStruct{-1000, -2000, -4}, DirStruct{0x2000, 0}, 256);
	Check("along: negative, truncated toward zero", Same(result, CoordStruct{-818, -2181, -4}));
	// No distance: the point itself.
	HouseClass::CoordAlong(&result, from, DirStruct{0x2000, 0}, 0);
	Check("along: distance 0", Same(result, from));

	// The facing is read signed: 0x800B is -32757, the angle 4.7114 (sine
	// index 0x17FF, -0.9999997; cosine index 0x1FFF, -0.000767): 10,000
	// along is +9,999.997 in Y and -7.67 in X. Read unsigned it would land
	// a table step later (Y 16,000).
	HouseClass::CoordAlong(&result, CoordStruct{5000, 6000, 3}, DirStruct{0x800B, 0}, 10000);
	Check("along: the facing is signed", Same(result, CoordStruct{4992, 15999, 3}));

	// The result may be the source itself.
	CoordStruct self{1000, 2000, 7};
	HouseClass::CoordAlong(&self, self, DirStruct{0x3FFF, 0}, 10);
	Check("along: in place", Same(self, CoordStruct{1010, 2000, 7}));
}

} // namespace

int main()
{
	TestUpdate();
	TestUpdateAll();
	TestCoordAlong();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
