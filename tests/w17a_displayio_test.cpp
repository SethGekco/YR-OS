// The display layer's Init_IO, the battlefield's gadget (its static
// initializer, destructor and click) and the carry-over record's load
// (wave 17a, foundation pass). Expected values by hand from the
// disassembly; the cells a click lands on are the tactical view's
// CoordsToCell of the point (converted and verified in wave 13), asked of
// the same view.
//
// VERIFIES 0x4A8930
// VERIFIES 0x4A86E0
// VERIFIES 0x4AEBB0
// VERIFIES 0x4AAC10
// VERIFIES 0x4C6320
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "display/displayclass.h"
#include "display/displaytacticalclass.h"
#include "evade/evadeclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/com.h"
#include "tactical/tacticalclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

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

// Checked first, before anything links the gadget.
void TestInitializer()
{
	DisplayTacticalClass const & gadget = DisplayTacticalClass::Instance;
	Check("initializer: the rectangle", gadget.X == 0 && gadget.Y == 0 && gadget.Width == 0 && gadget.Height == 0);
	Check("initializer: flags 0x7F, sticky", gadget.Flags == 0x7F && gadget.IsSticky && !gadget.Disabled
		&& !gadget.NeedsRedraw);
	Check("initializer: unlinked", gadget.Next == nullptr && gadget.Prev == nullptr);
}

void TestDestructor()
{
	GadgetClass first(0, 0, 1, 1, 1, false);
	auto * const gadget = new DisplayTacticalClass;
	GadgetClass last(0, 0, 1, 1, 1, false);
	gadget->AddTail(first);
	last.AddTail(first);
	GadgetClass::StuckOn = gadget;
	GadgetClass * const asGadget = gadget;
	delete asGadget; // slot 0 through the vtable
	Check("destructor: out of its list, no longer stuck on", first.Next == &last && last.Prev == &first
		&& GadgetClass::StuckOn == nullptr);
}

void TestInitIO()
{
	DisplayTacticalClass & tactical = DisplayTacticalClass::Instance;
	GadgetClass probe(0, 0, 1, 1, 1, false);
	GadgetClass stale(0, 0, 1, 1, 1, false);
	GadgetClass * const saved = DisplayClass::Buttons;

	// Armageddon mode: the list forgotten, the gadget left alone.
	tactical.Next = &stale;
	DisplayClass::Buttons = &probe;
	Unsorted::ArmageddonMode = true;
	DisplayClass::Instance.Init_IO();
	Check("Armageddon: the list forgotten", DisplayClass::Buttons == nullptr && tactical.Next == &stale);
	Unsorted::ArmageddonMode = false;

	// Otherwise the gadget unlinked without telling its neighbour and made
	// the list.
	stale.Prev = &tactical;
	DisplayClass::Buttons = &probe;
	DisplayClass::Instance.Init_IO();
	Check("Init_IO: the battlefield's gadget is the list", DisplayClass::Buttons == &tactical
		&& tactical.Next == nullptr && tactical.Prev == nullptr && stale.Prev == &tactical);
	stale.Prev = nullptr;

	// Again: listed already; the list stays the gadget alone.
	DisplayClass::Instance.Init_IO();
	Check("Init_IO again: the same list", DisplayClass::Buttons == &tactical && tactical.Next == nullptr);
	DisplayClass::Buttons = saved;
}

// A mouse at a fixed place that counts its reads.
struct FixedMouse : WWMouseClass
{
	int GetX() const override
	{
		++XReads;
		return X;
	}
	int GetY() const override
	{
		++YReads;
		return Y;
	}
	void GetCoords(Point2D * buffer) const override
	{
		++CoordReads;
		buffer->X = X;
		buffer->Y = Y;
	}
	int X = 0;
	int Y = 0;
	mutable int XReads = 0;
	mutable int YReads = 0;
	mutable int CoordReads = 0;
};

bool Same(CellStruct const & left, CellStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

void TestAction()
{
	DisplayClass & map = DisplayClass::Instance;
	TacticalClass & view = *TacticalClass::Instance; // the world's
	RectangleStruct const savedView = DSurface::ViewBounds;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	// The view's projection as tests/w12l_display_test.cpp sets it: eight
	// leptons a pixel; the cells used are off the map's rectangle (x + y at
	// most 4), so ProcessClickCoords stops after the cell. The expected
	// cells are the view's CoordsToCell of the screen position.
	Matrix3D const savedIso = view.IsoTransformMatrix;
	view.IsoTransformMatrix = Matrix3D{};
	view.IsoTransformMatrix.row[0][0] = 8.0f;
	view.IsoTransformMatrix.row[1][1] = 8.0f;
	view.IsoTransformMatrix.row[2][2] = 8.0f;
	DSurface::ViewBounds = RectangleStruct{10, 20, 640, 400};
	FixedMouse mouse;
	mouse.X = 50;
	mouse.Y = 90;
	WWMouseClass::Instance = &mouse;
	map.CurrentFoundation_Data = nullptr;
	map.CurrentFoundation_CenterCell = CellStruct{3, 0};

	// The mouse's position (the view's corner taken off, then added back
	// by ProcessClickCoords) names the cell.
	CellStruct expected{};
	Point2D const screen{50, 90};
	view.CoordsToCell(&expected, &screen);
	Check("action: the cell (1, 2)", expected.X == 1 && expected.Y == 2); // the view's answer for (50, 90)
	unsigned key = 0x1234;
	DisplayTacticalClass & gadget = DisplayTacticalClass::Instance;
	gadget.NeedsRedraw = false;
	bool const answer = gadget.Action(0x02, &key, KeyModifier{});
	Check("action: GadgetClass::Action(0, ...) answers false", !answer && !gadget.NeedsRedraw && key == 0x1234);
	Check("action: the mouse read through slots 11, 12 and 13", mouse.XReads == 1 && mouse.YReads == 1
		&& mouse.CoordReads == 1);
	Check("action: the placement's centre moved to the cell", Same(map.CurrentFoundation_CenterCell, expected));

	// Flags 0x55: the input manager's kept position, the mouse not read.
	InputManagerClass input;
	input.field_0 = 90;
	input.field_4 = 50;
	InputManagerClass::Instance = &input;
	CellStruct second{};
	Point2D const kept{90, 50};
	view.CoordsToCell(&second, &kept);
	Check("action, kept position: another cell, off the map's rectangle", !(second.X == 0 && second.Y == 0)
		&& !Same(second, expected) && second.X + second.Y <= 4);
	Check("action, kept position: false", !gadget.Action(0x10, &key, KeyModifier{}));
	Check("action, kept position: the mouse not read", mouse.XReads == 1 && mouse.YReads == 1 && mouse.CoordReads == 1);
	Check("action, kept position: the centre moved to the cell under (90, 50)",
		Same(map.CurrentFoundation_CenterCell, second));

	map.CurrentFoundation_CenterCell = CellStruct{0, 0};
	view.IsoTransformMatrix = savedIso;
	InputManagerClass::Instance = savedInput;
	WWMouseClass::Instance = savedMouse;
	DSurface::ViewBounds = savedView;
}

// Reads from bytes; read number `FailAt` (from 1) fails.
struct ReadStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		++Reads;
		if (Reads >= FailAt) {
			return static_cast<long>(0x8003001Eu);
		}
		unsigned long const left = static_cast<unsigned long>(Bytes.size()) - Position;
		unsigned long const moved = count < left ? count : left;
		std::memcpy(buffer, Bytes.data() + Position, moved);
		Position += moved;
		if (read != nullptr) {
			*read = moved;
		}
		return moved < count ? 1 : 0; // S_FALSE for a short read
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
	{
		auto const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		return 0;
	}
	std::vector<unsigned char> Bytes;
	unsigned long Position = 0;
	int FailAt = 1 << 30;
	int Reads = 0;
};

void TestEvadeLoad()
{
	EvadeClass saved;
	saved.CarryOverGlobals[0] = 1;
	saved.CarryOverGlobals[49] = 1;
	saved.CarryOverMoney = 12345;
	saved.CarryOverTimer = 900;
	saved.CarryOverDifficulty = 2;
	saved.CarryOverStage = -3;
	ReadStream stream;
	saved.Save(&stream);
	Check("evade: 0x44 bytes saved", stream.Bytes.size() == 0x44);

	EvadeClass loaded;
	loaded.CarryOverGlobals[5] = 1;
	Check("evade load: the read's answer", loaded.Load(&stream) == 0 && stream.Reads == 1);
	Check("evade load: the record back", loaded.CarryOverGlobals[0] == 1 && loaded.CarryOverGlobals[49] == 1
		&& loaded.CarryOverGlobals[5] == 0 && loaded.CarryOverMoney == 12345 && loaded.CarryOverTimer == 900
		&& loaded.CarryOverDifficulty == 2 && loaded.CarryOverStage == -3);

	// A short read: what the stream gave lands, the rest stays.
	ReadStream shorter;
	shorter.Bytes.assign(stream.Bytes.begin(), stream.Bytes.begin() + 0x38);
	EvadeClass partial;
	partial.CarryOverTimer = 7;
	partial.CarryOverStage = 8;
	Check("evade load: a short read's answer", partial.Load(&shorter) == 1);
	Check("evade load: the first 0x38 bytes", partial.CarryOverMoney == 12345 && partial.CarryOverGlobals[49] == 1
		&& partial.CarryOverTimer == 7 && partial.CarryOverStage == 8);

	// A failed read: its answer, nothing changed.
	ReadStream failing;
	failing.Bytes = stream.Bytes;
	failing.FailAt = 1;
	EvadeClass untouched;
	untouched.CarryOverMoney = 5;
	Check("evade load: a failed read", untouched.Load(&failing) == static_cast<long>(0x8003001Eu)
		&& untouched.CarryOverMoney == 5);
}

} // namespace

int main()
{
	TestInitializer();
	RulesToTheEnd();
	W10a::World world;
	TestDestructor();
	TestInitIO();
	TestAction();
	TestEvadeLoad();
	failures += W10a::failures;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w17a_displayio: all passed\n");
	return 0;
}
