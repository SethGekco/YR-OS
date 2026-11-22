// Wave 22b, lower range: the palette and timer initializers (read first
// thing in main), the deleting destructors of Straw, FileStraw, FilePipe,
// LinkClass and CarryoverClass (each through its base, which unchains or
// unlinks), the waypoints' vector-deleting destructor, the cells'
// distribution vector constructor, BuildingTypeClass::One_Time, the
// carry-over record's constructor and DisplayClass's constructor. Expected
// values by hand from the disassembly. Also the three event queues' and
// the aircraft tracker's initializers (read first thing as well), and the
// tracker's destructor, whose only effect is storage given back (it is run
// on a tracker holding objects, and on an empty one).
// VERIFIES 0x40D900
// VERIFIES 0x40D920
// VERIFIES 0x40D960
// VERIFIES 0x40D980
// VERIFIES 0x40D310
// VERIFIES 0x4AEC10
// VERIFIES 0x477770
// VERIFIES 0x477790
// VERIFIES 0x4E1AD0
// VERIFIES 0x473920
// VERIFIES 0x473750
// VERIFIES 0x41C490
// VERIFIES 0x4E0A00
// VERIFIES 0x45E750
// VERIFIES 0x4A8730
// VERIFIES 0x4E7EA0
// VERIFIES 0x4E7ED0
// VERIFIES 0x4E7F00
// VERIFIES 0x412870
// VERIFIES 0x4128F0
#include "w12a_typerules.h"

#include "aircraft/aircrafttrackerclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "carryover/carryoverclass.h"
#include "convert/bytepalette.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "file/filepipe.h"
#include "file/filestraw.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/discretedistributionclass.h"
#include "runtime/linkclass.h"
#include "runtime/lowervectors.h"
#include "runtime/millisecondtimerclass.h"
#include "runtime/pipe.h"
#include "runtime/straw.h"
#include "unittype/unittypeclass.h"

#include "fakes.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Filled(BytePalette const & palette, unsigned char value)
{
	for (ColorStruct const & entry : palette.Entries) {
		if (entry.R != value || entry.G != value || entry.B != value) {
			return false;
		}
	}
	return true;
}

void TestInitializers()
{
	Check("BlackPalette all black", Filled(FileSystem::BlackPalette, 0));
	Check("WhitePalette all 0xFF", Filled(FileSystem::WhitePalette, 0xFF));
	Check("Palette_885480 zero", Filled(FileSystem::Palette_885480, 0));
	Check("VOXELS_PAL zero", Filled(FileSystem::VOXELS_PAL, 0));
	Check("Lighting: constructed (ticks per millisecond set)", MillisecondTimerClass::Lighting.TicksPerMillisecond > 0.0);

	Check("OutList: empty", EventClass::OutList.Count == 0 && EventClass::OutList.Head == 0
		&& EventClass::OutList.Tail == 0 && EventClass::OutList.List[0][0] == 0 && EventClass::OutList.List[127][0] == 0);
	Check("DoList: empty", EventClass::DoList.Count == 0 && EventClass::DoList.Head == 0 && EventClass::DoList.Tail == 0
		&& EventClass::DoList.List[0x3FFF][0] == 0);
	Check("MegaMissionList: empty", EventClass::MegaMissionList.Count == 0 && EventClass::MegaMissionList.Head == 0
		&& EventClass::MegaMissionList.Tail == 0 && EventClass::MegaMissionList.List[255][0] == 0);

	AircraftTrackerClass const & tracker = AircraftTrackerClass::Instance;
	bool empty = tracker.CurrentVector.Items == nullptr && tracker.CurrentVector.Count == 0
		&& tracker.CurrentVector.CapacityIncrement == 10 && tracker.CurrentVector.IsInitialized;
	for (auto const & row : tracker.TrackerVectors) {
		for (DynamicVectorClass<TechnoClass *> const & vector : row) {
			empty = empty && vector.Items == nullptr && vector.Capacity == 0 && vector.Count == 0
				&& vector.CapacityIncrement == 10 && vector.IsInitialized && !vector.IsAllocated;
		}
	}
	Check("AircraftTrackerClass::Instance: 401 empty lists", empty);
}

void TestTrackerGone()
{
	auto * const tracker = new AircraftTrackerClass;
	static int marker = 0;
	TechnoClass * const fake = reinterpret_cast<TechnoClass *>(&marker); // never read
	tracker->TrackerVectors[3][4].AddItem(fake);
	tracker->TrackerVectors[19][19].AddItem(fake);
	tracker->CurrentVector.AddItem(fake);
	Check("tracker: holding three", tracker->TrackerVectors[3][4].Count == 1 && tracker->CurrentVector.Count == 1);
	delete tracker; // every block given back
	delete new AircraftTrackerClass;
}

void TestDeleting()
{
	// Straw: the reader of the deleted straw reads from its source.
	Straw source;
	Straw reader;
	Straw * const middle = new Straw;
	middle->Get_From(&source);
	reader.Get_From(middle);
	delete middle;
	Check("straw: unchained", reader.ChainTo == &source && source.ChainFrom == &reader);

	Straw fileReader;
	Straw * const fileStraw = new FileStraw(nullptr);
	fileReader.Get_From(fileStraw);
	delete fileStraw;
	Check("file straw: unchained, no file", fileReader.ChainTo == nullptr);

	Pipe writer;
	Pipe * const filePipe = new FilePipe(nullptr);
	writer.Put_To(filePipe);
	delete filePipe;
	Check("file pipe: unchained, no file", writer.ChainTo == nullptr);

	LinkClass first;
	LinkClass last;
	LinkClass * const link = new LinkClass;
	first.Next = link;
	link->Prev = &first;
	link->Next = &last;
	last.Prev = link;
	delete link;
	Check("link: taken out", first.Next == &last && last.Prev == &first);

	LinkClass head;
	LinkClass * const carry = new CarryoverClass(nullptr);
	head.Next = carry;
	carry->Prev = &head;
	delete carry;
	Check("carry-over: taken out", head.Next == nullptr);
}

void TestCarryover()
{
	CarryoverClass none(nullptr);
	Check("carry-over: nothing for no object", none.Kind == AbstractType::None && none.TypeIndex == 0
		&& none.Cell.X == 0 && none.Cell.Y == 0 && none.Strength == 0 && none.Country == -1
		&& none.Next == nullptr && none.Prev == nullptr);

	HouseTypeClass * const country = new HouseTypeClass("W22LLAND"); // never deleted
	HouseClass * const house = new HouseClass; // never deleted
	house->Type = country;

	FakeTechno plane(AbstractType::Aircraft);
	plane.Owner = house;
	plane.Health = 77;
	plane.Location = CoordStruct{3 * 256 + 10, 4 * 256 + 200, 50};
	CarryoverClass flying(&plane);
	Check("carry-over: an aircraft, no type index", flying.Kind == AbstractType::Aircraft && flying.TypeIndex == 0);
	Check("carry-over: country, strength, cell", flying.Country == country->ArrayIndex && flying.Strength == 77
		&& flying.Cell.X == 3 && flying.Cell.Y == 4);

	UnitTypeClass * const tank = new UnitTypeClass; // never deleted
	tank->ArrayIndex = 5;
	FakeTechno unit(AbstractType::Unit);
	unit.TypePtr = tank;
	unit.Owner = house;
	unit.Health = 300;
	unit.Location = CoordStruct{9 * 256, 1 * 256, 0};
	CarryoverClass driving(&unit);
	Check("carry-over: a unit's type index", driving.Kind == AbstractType::Unit && driving.TypeIndex == 5
		&& driving.Strength == 300 && driving.Cell.X == 9 && driving.Cell.Y == 1);
}

void TestVectors()
{
	// Three waypoints (0x0C bytes each) after the count word.
	int * const block = static_cast<int *>(::operator new(4 + 3 * 0x0C));
	block[0] = 3;
	WaypointClass * const items = reinterpret_cast<WaypointClass *>(block + 1);
	Check("waypoints: flags 0 answer the items", Delete_Waypoints(items, 0) == items);
	Check("waypoints: flags 2 answer the block, kept", Delete_Waypoints(items, 2) == block && block[0] == 3);
	Check("waypoints: flags 3 answer the block, freed", Delete_Waypoints(items, 3) == block);
	WaypointClass * const single = static_cast<WaypointClass *>(::operator new(0x0C));
	Check("waypoints: flags 1 free the one", Delete_Waypoints(single, 1) == single);

	DynamicVectorClass<CellDistributionObject> owned(4, nullptr);
	Check("distribution: a block of its own", owned.Items != nullptr && owned.Capacity == 4 && owned.IsAllocated
		&& owned.IsInitialized && owned.Count == 0 && owned.CapacityIncrement == 10);
	CellDistributionObject buffer[2];
	DynamicVectorClass<CellDistributionObject> lent(2, buffer);
	Check("distribution: the caller's buffer", lent.Items == buffer && lent.Capacity == 2 && !lent.IsAllocated
		&& lent.Count == 0 && lent.CapacityIncrement == 10);
	DynamicVectorClass<CellDistributionObject> empty(0, nullptr);
	Check("distribution: none", empty.Items == nullptr && empty.Capacity == 0 && !empty.IsAllocated);
}

void TestDisplay()
{
	int place = 0;
	int shadow = 0;
	DisplayClass::PlaceShape = &place;
	DisplayClass::ShadowShape = &shadow;
	DisplayClass * const display = new DisplayClass;
	Check("display: the shapes forgotten", DisplayClass::PlaceShape == nullptr && DisplayClass::ShadowShape == nullptr);
	Check("display: the foundations at the zero cell", display->CurrentFoundation_CenterCell.X == 0
		&& display->CurrentFoundation_CenterCell.Y == 0 && display->CurrentFoundationCopy_CenterCell.X == 0
		&& display->CurrentFoundation_Data == nullptr && display->CurrentFoundationCopy_Data == nullptr);
	Check("display: the owner indexes -1", display->CurrentBuildingOwnerArrayIndex == -1
		&& display->CurrentBuildingOwnerArrayIndexCopy == -1);
	Check("display: no superweapon aimed", display->CurrentSWTypeIndex == -1);
	Check("display: no building, no modes", display->CurrentBuilding == nullptr && display->CurrentBuildingType == nullptr
		&& !display->RepairMode && !display->SellMode && !display->PowerToggleMode && !display->PlanningMode
		&& !display->PlaceBeaconMode && !display->FollowObject && display->ObjectToFollow == nullptr);
	Check("display: no band, no saved colour", !display->DraggingRectangle && !display->unknown_bool_11D0
		&& display->SavedMouseColor.R == 0 && display->unknown_11D4.X == 0 && display->unknown_11DC.Y == 0);
	delete display;
}

} // namespace

int main()
{
	TestInitializers();
	RulesToTheEnd();

	int const types = BuildingTypeClass::Array.Count;
	BuildingTypeClass::One_Time();
	Check("BuildingTypeClass::One_Time: nothing", BuildingTypeClass::Array.Count == types);

	TestDeleting();
	TestCarryover();
	TestVectors();
	TestDisplay();
	TestTrackerGone();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
