// The radar's state switches (wave 15g) and the vectors of its tracked
// objects. Expected values by hand from the disassembly. The sounds the
// switches play (VocClass::PlayGlobal, 0x750920, tested in w8l_audio_test)
// are not heard here: voices are off.
// VERIFIES 0x656BE0
// VERIFIES 0x656CB0
// VERIFIES 0x656DE0
// VERIFIES 0x656DF0
// VERIFIES 0x656E50
// VERIFIES 0x656E90
// VERIFIES 0x658DE0
// VERIFIES 0x658970
// VERIFIES 0x658B10
// VERIFIES 0x658890
// VERIFIES 0x658A70
// VERIFIES 0x6588C0
// VERIFIES 0x658AF0
// VERIFIES 0x6588E0
// VERIFIES 0x658910
// VERIFIES 0x658AA0
// VERIFIES 0x658C20
// VERIFIES 0x658C60
// VERIFIES 0x658D10
#include "w12a_typerules.h"

#include "audio/vocclass.h"
#include "radar/radarclass.h"
#include "session/sessionclass.h"

#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Tracked = RadarClass::TrackedObject;

TechnoClass * Fake(int n)
{
	return reinterpret_cast<TechnoClass *>(static_cast<std::uintptr_t>(0x1000 * n));
}

void TestActivate()
{
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_14AC = 0;
	radar.Activate(true, true);
	Check("activate: from 0 to 3", radar.unknown_14AC == 3);
	radar.unknown_14AC = 2;
	radar.Activate(true, false);
	Check("activate: from 2 to 3", radar.unknown_14AC == 3);
	radar.unknown_14AC = 1;
	radar.Activate(true, true);
	Check("activate: open stays open", radar.unknown_14AC == 1);
	radar.unknown_14AC = 4;
	radar.Activate(true, true);
	Check("activate: opening stays", radar.unknown_14AC == 4);
	radar.Activate(false, true);
	Check("deactivate: to 2 whatever it was", radar.unknown_14AC == 2);
}

void TestModes()
{
	RadarClass & radar = RadarClass::Instance;
	SessionClass::Instance.GameMode = 0;
	radar.unknown_14B4 = -1;

	// Already shown: nothing.
	radar.unknown_14B0 = 2;
	radar.unknown_14AC = 1;
	radar.SetMode(2, true);
	Check("mode: already shown", radar.unknown_14B0 == 2 && radar.unknown_14AC == 1 && radar.unknown_14B4 == -1);

	// Showing 3 (or 4 with anything but 3 asked) while the state is not 5:
	// the mode is only remembered.
	radar.unknown_14B0 = 3;
	radar.unknown_14AC = 1;
	radar.SetMode(1, true);
	Check("mode: 3 showing, remembered", radar.unknown_14B0 == 3 && radar.unknown_14B4 == 1);
	radar.unknown_14B0 = 4;
	radar.unknown_14B4 = -1;
	radar.SetMode(2, true);
	Check("mode: 4 showing, remembered", radar.unknown_14B0 == 4 && radar.unknown_14B4 == 2);
	// 4 showing and 3 asked: switched (open: state 4, 0x19 frames).
	radar.unknown_14B4 = -1;
	radar.SetMode(3, true);
	Check("mode: 4 showing, 3 asked", radar.unknown_14B0 == 3 && radar.unknown_14AC == 4 && radar.unknown_14FC == 0x19
		&& radar.unknown_14B4 == -1);
	// State 5 lets it through.
	radar.unknown_14AC = 5;
	radar.SetMode(2, true);
	Check("mode: state 5 switches", radar.unknown_14B0 == 2 && radar.unknown_14AC == 4);

	// Mode 0: deactivated.
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 1;
	radar.SetMode(0, false);
	Check("mode 0: deactivated", radar.unknown_14B0 == 0 && radar.unknown_14AC == 2);

	// Mode 1, closed: activated as available.
	radar.IsAvailableNow = true;
	radar.unknown_14AC = 0;
	radar.SetMode(1, false);
	Check("mode 1, closed, available: activating", radar.unknown_14B0 == 1 && radar.unknown_14AC == 3);
	radar.IsAvailableNow = false;
	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 1;
	radar.SetMode(1, false);
	Check("mode 1, open, not available: deactivated", radar.unknown_14B0 == 1 && radar.unknown_14AC == 2);
	// Mode 1, open and available: state 4, 0x19 frames.
	radar.IsAvailableNow = true;
	radar.unknown_14B0 = 2;
	radar.unknown_14AC = 1;
	radar.unknown_14FC = 0;
	radar.SetMode(1, false);
	Check("mode 1, open: state 4", radar.unknown_14B0 == 1 && radar.unknown_14AC == 4 && radar.unknown_14FC == 0x19);

	// Mode 4: only the mode.
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 0;
	radar.SetMode(4, true);
	Check("mode 4: only the mode", radar.unknown_14B0 == 4 && radar.unknown_14AC == 0);

	// Modes 2 and 3, closed: activated.
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 2;
	radar.SetMode(2, true);
	Check("mode 2, closed: activating", radar.unknown_14B0 == 2 && radar.unknown_14AC == 3);
}

void TestAvailable()
{
	RadarClass & radar = RadarClass::Instance;
	radar.IsAvailableNow = false;
	Check("available: no", !radar.IsAvailable());
	// The same: nothing.
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 0;
	radar.SetAvailable(false);
	Check("available: unchanged, nothing", radar.unknown_14AC == 0);
	// Mode 1 showing: activated as the new availability.
	radar.SetAvailable(true);
	Check("available: mode 1, activated", radar.IsAvailable() && radar.unknown_14AC == 3 && radar.unknown_14B0 == 1);
	radar.SetAvailable(false);
	Check("available: mode 1, deactivated", !radar.IsAvailable() && radar.unknown_14AC == 2);
	// Another mode: SetMode(1) (closed, so activated as available).
	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 0;
	radar.SetAvailable(true);
	Check("available: mode 0, switched to 1", radar.unknown_14B0 == 1 && radar.unknown_14AC == 3);

	radar.unknown_14B0 = 2;
	radar.unknown_14AC = 1;
	Check("mode 2 showing", radar.IsShowingMode2());
	radar.unknown_14AC = 4;
	Check("mode 2 opening: not showing", !radar.IsShowingMode2());
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 1;
	Check("mode 1: not mode 2", !radar.IsShowingMode2());

	radar.unknown_bool_14D9 = false;
	radar.unknown_bool_14DA = false;
	radar.QueueRedraw(false);
	Check("redraw: queued, not full", radar.unknown_bool_14D9 && !radar.unknown_bool_14DA);
	radar.QueueRedraw(true);
	Check("redraw: full", radar.unknown_bool_14D9 && radar.unknown_bool_14DA);
	radar.QueueRedraw(false);
	Check("redraw: full stays", radar.unknown_bool_14DA);
}

void TestVectors()
{
	// The constructor over a buffer: the first three words of each element
	// zeroed, the fourth left.
	Tracked buffer[3];
	for (Tracked & entry : buffer) {
		entry = Tracked{Fake(9), Point2D{9, 9}, Fake(9)};
	}
	{
		DynamicVectorClass<Tracked> over(3, buffer);
		Check("ctor: the buffer, not owned", over.Items == buffer && over.Capacity == 3 && !over.IsAllocated
			&& over.Count == 0 && over.CapacityIncrement == 10);
		Check("ctor: three words zeroed, the fourth kept", buffer[1].Object == nullptr && buffer[1].Position.X == 0
			&& buffer[1].Position.Y == 0 && buffer[1].Object2 == Fake(9));
	}
	Check("dtor: a buffer not owned left alone", buffer[0].Object2 == Fake(9));

	auto * vector = new DynamicVectorClass<Tracked>(2, nullptr);
	Check("ctor: a block of its own", vector->Items != nullptr && vector->IsAllocated && vector->Capacity == 2);
	vector->AddItem(Tracked{Fake(1), Point2D{1, 2}, Fake(1)});
	vector->AddItem(Tracked{Fake(2), Point2D{3, 4}, Fake(2)});
	// A third: grown by 10 (SetCapacity, the old two copied).
	vector->AddItem(Tracked{Fake(3), Point2D{5, 6}, Fake(3)});
	Check("grow: by 10, kept", vector->Capacity == 12 && vector->Count == 3 && vector->Items[0].Object == Fake(1)
		&& vector->Items[1].Position.Y == 4 && vector->Items[2].Object2 == Fake(3));
	Check("grow: the new elements zeroed", vector->Items[3].Object == nullptr && vector->Items[11].Position.X == 0);

	// Find compares the first three words.
	Check("find: by object and position", vector->FindItemIndex(Tracked{Fake(2), Point2D{3, 4}, nullptr}) == 1);
	Check("find: another position", vector->FindItemIndex(Tracked{Fake(2), Point2D{3, 5}, Fake(2)}) == -1);
	VectorClass<Tracked> & plain = *vector;
	Check("find (VectorClass): over the capacity's zeroed tail", plain.VectorClass<Tracked>::FindItemIndex(Tracked{nullptr, Point2D{0, 0}, Fake(7)}) == 3);
	Check("item index", vector->GetItemIndex(&vector->Items[2]) == 2);
	Tracked const got = vector->GetItem(1);
	Check("get item", got.Object == Fake(2) && got.Position.X == 3 && got.Object2 == Fake(2));

	// Equality: the same capacity and every element's three words.
	DynamicVectorClass<Tracked> other(12, nullptr);
	for (int i = 0; i < 3; ++i) {
		other.Items[i] = vector->Items[i];
	}
	other.Items[0].Object2 = Fake(8);
	Check("equal: the fourth word ignored", static_cast<VectorClass<Tracked> &>(other) == plain);
	other.Items[1].Position.X = 7;
	Check("equal: a position differs", !(static_cast<VectorClass<Tracked> &>(other) == plain));

	// Shrinking: the count cut to the capacity (the dynamic form).
	vector->SetCapacity(2, nullptr);
	Check("shrink: the count cut", vector->Capacity == 2 && vector->Count == 2 && vector->Items[1].Object == Fake(2));
	// The plain form keeps the count it has not got.
	plain.VectorClass<Tracked>::SetCapacity(1, nullptr);
	Check("shrink (VectorClass): the first kept", plain.Capacity == 1 && plain.Items[0].Object == Fake(1)
		&& vector->Count == 2);
	// Capacity 0: cleared.
	vector->SetCapacity(0, nullptr);
	Check("set capacity 0: cleared", vector->Items == nullptr && vector->Capacity == 0 && vector->Count == 0);
	vector->AddItem(Tracked{Fake(4), Point2D{0, 1}, Fake(4)});
	vector->Clear();
	Check("clear (dynamic): nothing left", vector->Items == nullptr && vector->Count == 0 && vector->Capacity == 0);
	other.VectorClass<Tracked>::Clear();
	Check("clear (VectorClass)", other.Items == nullptr && other.Capacity == 0);
	delete vector; // the deleting destructor
}

} // namespace

int main()
{
	RulesToTheEnd();
	VocClass::VoicesEnabled = false;
	TestActivate();
	TestModes();
	TestAvailable();
	TestVectors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
