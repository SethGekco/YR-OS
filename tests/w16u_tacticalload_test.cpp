// TacticalClass's Load slot (wave 16b, upper range): a view saved by its
// Save slot through the in-memory stream of tests/w15u_memstorage.h and
// read back. Expected values by hand from the disassembly of 0x6DBD20 and
// 0x6D1E30: the image words at their offsets (4 bytes of id in front), the
// countdown restarted on the system clock with nothing left, the
// selectables dropped, the visible cells handed to the swizzle manager up
// to their count, and the view moved to TacticalCoord1 as SetTacticalCoord
// moves it (the clamp box and origin worked as in w15g_tacticalscan_test).
// VERIFIES 0x6DBD20
#include "w15u_memstorage.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/systemtimer.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

struct Tape
{
	std::vector<unsigned char> Bytes;
	int Live = 0;
	int Commits = 0;
	W15uStorage::MemoryStream * Open() { return new W15uStorage::MemoryStream(Bytes, Live, Commits); }
	unsigned Word(std::size_t at) const
	{
		return Bytes[at] | Bytes[at + 1] << 8 | Bytes[at + 2] << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
};

// A stream whose reads fail.
struct Failing : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(0x80030003u); }
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long, unsigned long *) override { return static_cast<long>(0x80004005u); }
};

std::vector<unsigned> Requests()
{
	std::vector<unsigned> ids;
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = 0; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

long LoadFrom(TacticalClass & view, Tape & tape)
{
	W15uStorage::MemoryStream * const in = tape.Open();
	long const result = view.Load(in);
	in->Release();
	return result;
}

void Test()
{
	TacticalClass * const savedInstance = TacticalClass::Instance;
	MapClass & map = MapClass::Instance;
	RectangleStruct const savedMapRect = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;
	RectangleStruct const savedView = DSurface::ViewBounds;
	RectangleStruct const savedBound = TacticalClass::view_bound;
	// The clamp box of w15g_tacticalscan_test: X -190 .. 190, Y 130 .. 455.
	map.MapRect = RectangleStruct{0, 0, 10, 10};
	map.VisibleRect = RectangleStruct{1, 1, 8, 8};
	DSurface::ViewBounds = RectangleStruct{0, 0, 100, 50};
	TacticalClass::view_bound = RectangleStruct{0, 0, 200, 100};

	TacticalClass * const source = new TacticalClass();
	source->ScreenText[0] = u'H';
	source->ScreenText[1] = u'i';
	source->EndGameGraphicsFrame = 12;
	source->ZoomInFactor = 0.75;
	source->field_D8 = 0.25f;
	source->VisibleCellCount = 2;
	source->VisibleCells[0] = Fake<CellClass>(0x1000);
	source->VisibleCells[1] = Fake<CellClass>(0x2000);
	source->VisibleCells[2] = Fake<CellClass>(0x3000); // past the count
	source->TacticalCoord1 = Point2D{500, 0};
	source->TacticalCoord2 = Point2D{7, 9};
	source->Band = LTRBStruct{1, 2, 3, 4};
	source->MouseFrameIndex = 6;
	source->StartTime.StartTime = 100;
	source->StartTime.TimeLeft = 30;
	source->SelectableCount = 5;
	source->Redrawing = false;
	source->field_E14 = 99;

	Tape tape;
	W15uStorage::MemoryStream * const out = tape.Open();
	Check("save: 0", source->Save(out, 0) == 0);
	out->Release();
	Check("save: the id and 0xE18 bytes of image", tape.Bytes.size() == 4 + 0xE18 && tape.Word(0) == IdOf(source));
	std::uint64_t const zoom = std::bit_cast<std::uint64_t>(0.75);
	Check("save: the words at their offsets", tape.Bytes.size() == 4 + 0xE18 && tape.Word(4 + 0xA4) == 12
		&& tape.Word(4 + 0xC0) == static_cast<unsigned>(zoom) && tape.Word(4 + 0xC4) == static_cast<unsigned>(zoom >> 32)
		&& tape.Word(4 + 0xD8) == std::bit_cast<std::uint32_t>(0.25f) && tape.Word(4 + 0xE0) == 2
		&& tape.Word(4 + 0xE4) == 0x1000 && tape.Word(4 + 0xE8) == 0x2000 && tape.Word(4 + 0xEC) == 0x3000
		&& tape.Word(4 + 0xD64) == 500 && tape.Word(4 + 0xD78) == 9 && tape.Word(4 + 0xDA4) == 100
		&& tape.Word(4 + 0xDAC) == 30 && tape.Word(4 + 0xDB0) == 5 && tape.Word(4 + 0xE14) == 99
		&& tape.Bytes[4 + 0x24] == 'H' && tape.Bytes[4 + 0x26] == 'i');

	TacticalClass * const loaded = new TacticalClass();
	loaded->SelectableCount = 3;
	ClearSwizzles();
	unsigned const before = SystemTimer::GetTime();
	Check("load: 0", LoadFrom(*loaded, tape) == 0);
	unsigned const after = SystemTimer::GetTime();
	Check("load: the saved fields back", loaded->ScreenText[0] == u'H' && loaded->ScreenText[1] == u'i'
		&& loaded->ScreenText[2] == 0 && loaded->EndGameGraphicsFrame == 12 && loaded->ZoomInFactor == 0.75
		&& loaded->field_D8 == 0.25f && loaded->VisibleCellCount == 2 && loaded->Band.Left == 1
		&& loaded->Band.Bottom == 4 && loaded->MouseFrameIndex == 6 && loaded->field_E14 == 99);
	Check("load: the countdown restarted on the system clock, nothing left",
		static_cast<unsigned>(loaded->StartTime.StartTime) >= before
			&& static_cast<unsigned>(loaded->StartTime.StartTime) <= after && loaded->StartTime.TimeLeft == 0);
	Check("load: no selectables", loaded->SelectableCount == 0);
	Check("load: the counted cells to the swizzle manager",
		Requests() == (std::vector<unsigned>{0x1000, 0x2000}) && loaded->VisibleCells[0] == nullptr
			&& loaded->VisibleCells[1] == nullptr);
	Check("load: a cell past the count keeps its saved id", loaded->VisibleCells[2] == Fake<CellClass>(0x3000));
	auto const & mine = SwizzleManagerClass::Instance.Swizzles_New;
	Check("load: the object stands for the saved one", mine.Count == 1 && mine.Items[0].ID == IdOf(source)
		&& mine.Items[0].Pointer == loaded);
	// (500, 0) clamped to (190, 130); the corner less half of 200 x 100.
	Check("load: the view clamped to the map", loaded->TacticalCoord1.X == 190 && loaded->TacticalCoord1.Y == 130
		&& loaded->TacticalCoord2.X == 190 && loaded->TacticalCoord2.Y == 130);
	Check("load: the origin and a redraw", loaded->TacticalPos.X == 90 && loaded->TacticalPos.Y == 80
		&& loaded->ContainingMapCoords.Width == 200 / 60 + 2 && loaded->ContainingMapCoords.Height == 100 / 15 + 4
		&& loaded->Redrawing);
	ClearSwizzles();

	// Armageddon: the saved point is taken unclamped.
	Unsorted::ArmageddonMode = true;
	Check("load, Armageddon: 0", LoadFrom(*loaded, tape) == 0);
	Unsorted::ArmageddonMode = false;
	Check("load, Armageddon: unclamped", loaded->TacticalCoord1.X == 500 && loaded->TacticalCoord1.Y == 0
		&& loaded->TacticalCoord2.X == 500 && loaded->TacticalPos.X == 400 && loaded->TacticalPos.Y == -50);
	ClearSwizzles();

	// A failed read: answered as it is, nothing more done.
	loaded->SelectableCount = 4;
	loaded->Redrawing = false;
	loaded->TacticalCoord1 = Point2D{1, 2};
	Failing reader;
	Check("load: a failed read answers its HRESULT", loaded->Load(&reader) == static_cast<long>(0x80030003u));
	Check("load: after a failed read nothing changed", loaded->SelectableCount == 4 && !loaded->Redrawing
		&& loaded->TacticalCoord1.X == 1 && loaded->TacticalCoord2.X == 500);
	ClearSwizzles();

	delete loaded;
	delete source;
	TacticalClass::Instance = savedInstance;
	map.MapRect = savedMapRect;
	map.VisibleRect = savedVisible;
	DSurface::ViewBounds = savedView;
	TacticalClass::view_bound = savedBound;
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
