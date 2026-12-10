// The open seams of the lower range closed in wave 12b (item 1 of the
// brief) and the fields other ranges waited for.
// VERIFIES 0x410960 (AbstractTypeClass::AbstractTypeClass(noinit_t))
// VERIFIES 0x41CAA0 (AircraftTypeClass::FindIndex)
// VERIFIES 0x523C90 (InfantryTypeClass::FindIndex)
// VERIFIES 0x4DA020 (FootClass::sub_4DA020)
// VERIFIES 0x4E0080 (FootClass::sub_4E0080)
// VERIFIES 0x4DBDF0 (FootClass::GetDestination)
// VERIFIES 0x4A38D0 (FileSystem::LoadWholeFileEx)
// VERIFIES 0x464AC0 (BuildingTypeClass::CanPlaceHere)
//
// Expected values by hand from the pseudocode and the disassembly. The
// string table is not loaded, so a label resolves to the table's failure
// text (StringTable::FatalText, separately verified). TechnoTypeClass's
// placement question (0x716150) is converted and runs as it is. The
// whole-file load reads a scratch file the test makes
// in its working directory (the build tree) and deletes again; no mix file
// is open, so MixFileClass::Retrieve (separately verified) reads it from
// disk into its cache.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "file/filesystem.h"
#include "foot/footclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"
#include "tube/tubeclass.h"

#include <cstdio>
#include <cstring>
#include <new>

using namespace W10a;

namespace {

void TestNoInit()
{
	AircraftTypeClass type;
	std::strcpy(type.ID, "ORCA");
	type.UIName = nullptr;
	type.ConstructNoInit();
	Check("no-init: no label: the empty string", type.UIName != nullptr && type.UIName[0] == 0);
	WideChar const * const empty = type.UIName;
	std::strcpy(type.UINameLabel, "Name:Orca");
	type.UIName = nullptr;
	type.ConstructNoInit();
	Check("no-init: a label: the table's text", type.UIName == StringTable::FatalText);
	Check("no-init: nothing else changes", std::strcmp(type.ID, "ORCA") == 0
		&& std::strcmp(type.UINameLabel, "Name:Orca") == 0);
	type.UINameLabel[0] = '\0';
	type.ConstructNoInit();
	Check("no-init: the same empty string every time", type.UIName == empty);
}

void TestFindIndex()
{
	AircraftTypeClass orca;
	AircraftTypeClass hornet;
	std::strcpy(orca.ID, "ORCA");
	std::strcpy(hornet.ID, "HORNET");
	AircraftTypeClass * planes[2] = {&orca, &hornet};
	{
		LentArray<AircraftTypeClass *> lent(AircraftTypeClass::Array, planes, 2);
		CheckIs("aircraft: found without case", AircraftTypeClass::FindIndex("hornet"), 1);
		CheckIs("aircraft: the first", AircraftTypeClass::FindIndex("ORCA"), 0);
		CheckIs("aircraft: unknown", AircraftTypeClass::FindIndex("ORC"), -1);
		CheckIs("aircraft: null", AircraftTypeClass::FindIndex(nullptr), -1);
		// No "<none>" test for aircraft: a type of that name is found.
		std::strcpy(hornet.ID, "none");
		CheckIs("aircraft: a type named none is found", AircraftTypeClass::FindIndex("NONE"), 1);
	}

	InfantryTypeClass gi;
	InfantryTypeClass none;
	std::strcpy(gi.ID, "E1");
	std::strcpy(none.ID, "none");
	InfantryTypeClass * men[2] = {&gi, &none};
	{
		LentArray<InfantryTypeClass *> lent(InfantryTypeClass::Array, men, 2);
		CheckIs("infantry: found without case", InfantryTypeClass::FindIndex("e1"), 0);
		CheckIs("infantry: unknown", InfantryTypeClass::FindIndex("E2"), -1);
		CheckIs("infantry: none is no type, even when one is so named", InfantryTypeClass::FindIndex("NONE"), -1);
		CheckIs("infantry: <none> neither", InfantryTypeClass::FindIndex("<None>"), -1);
		// The executable compares a null name unchecked.
		if constexpr (Fixes::Enabled) {
			CheckIs("infantry: null (fix)", InfantryTypeClass::FindIndex(nullptr), -1);
		}
	}
}

struct Motor : FakeLocomotion
{
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override
	{
		++Asked;
		return Heading;
	}
	CoordStruct Heading{};
	int Asked = 0;
};

void TestFoot()
{
	FakeFoot foot;
	foot.Location = CoordStruct{1000, 2000, 30};

	CellStruct out{-1, -1};
	CellStruct const in{7, -3};
	CellStruct * const answer = foot.sub_4DA020(&out, &in);
	Check("4DA020: the cell copied", answer == &out && out.X == 7 && out.Y == -3);

	Check("4E0080: no order", !foot.sub_4E0080());
	foot.ShouldEnterAbsorber = true;
	Check("4E0080: a bio reactor", foot.sub_4E0080());
	foot.ShouldEnterAbsorber = false;
	foot.ShouldEnterOccupiable = true;
	Check("4E0080: a battle bunker", foot.sub_4E0080());
	foot.ShouldEnterOccupiable = false;
	foot.ShouldGarrisonStructure = true;
	Check("4E0080: a neutral building", foot.sub_4E0080());
	foot.ShouldGarrisonStructure = false;

	// No locomotor: the executable raises E_POINTER; FIX
	// FootHeadNoLocomotor answers its own place.
	CoordStruct where{-1, -1, -1};
	if constexpr (Fixes::Enabled) {
		foot.Locomotor = nullptr;
		Check("destination: no locomotor: where it is", foot.GetDestination(&where, nullptr) == &where
			&& where.X == 1000 && where.Y == 2000 && where.Z == 30);
	}

	Motor motor;
	foot.Locomotor = &motor;
	motor.Heading = CoordStruct{300, 400, 50};
	where = CoordStruct{-1, -1, -1};
	Check("destination: where the locomotor heads", foot.GetDestination(&where, nullptr) == &where
		&& where.X == 300 && where.Y == 400 && where.Z == 50 && motor.Asked == 1);
	motor.Heading = CoordStruct{0, 0, 0};
	Check("destination: heading nowhere: where it is", foot.GetDestination(&where, nullptr) == &where
		&& where.X == 1000 && where.Y == 2000 && where.Z == 30 && motor.Asked == 2);
	motor.Heading = CoordStruct{0, 0, 5};
	foot.GetDestination(&where, nullptr);
	Check("destination: only all three zero count", where.X == 0 && where.Y == 0 && where.Z == 5);

	// In a tunnel: the centre of the tube's exit cell at height 0, the
	// locomotor not asked.
	CellStruct const entrance{3, 3};
	int const tubes = TubeClass::Array.Count;
	TubeClass * tube = new TubeClass(&entrance, 2);
	tube->ExitCell = CellStruct{9, 4};
	foot.TubeIndex = static_cast<signed char>(TubeClass::Array.Count - 1);
	motor.Asked = 0;
	foot.GetDestination(&where, nullptr);
	Check("destination: in a tunnel: the exit's centre", where.X == 9 * 256 + 128 && where.Y == 4 * 256 + 128
		&& where.Z == 0 && motor.Asked == 0);
	delete tube;
	CheckIs("tube gone", TubeClass::Array.Count, tubes);
	foot.TubeIndex = -1;
	foot.Locomotor = nullptr;
}

void TestWholeFile()
{
	char const * const name = "w12l_wholefile.bin";
	unsigned char bytes[300];
	for (int i = 0; i < 300; ++i) {
		bytes[i] = static_cast<unsigned char>(i * 13 + 1);
	}
	std::FILE * file = std::fopen(name, "wb");
	Check("whole file: scratch file made", file != nullptr);
	if (file == nullptr) {
		return;
	}
	std::fwrite(bytes, 1, sizeof(bytes), file);
	std::fclose(file);

	// MixFileClass::Retrieve finds a file on disk too: it reads it and
	// keeps it in its cache, so the caller gets the cache's block and
	// must not free it. (The function's own read, with `allocated` set,
	// runs only when Retrieve answers nothing for a file that exists:
	// when Retrieve could not get memory.)
	bool allocated = true;
	void * data = FileSystem::LoadWholeFileEx(name, allocated);
	Check("whole file: from the cache, not allocated", data != nullptr && !allocated);
	if (data != nullptr) {
		Check("whole file: the bytes", std::memcmp(data, bytes, sizeof(bytes)) == 0);
	}
	std::remove(name);
	allocated = true;
	void * const again = FileSystem::LoadWholeFileEx(name, allocated);
	Check("whole file: the cached block again, the file gone", again == data && !allocated);

	allocated = true;
	data = FileSystem::LoadWholeFileEx("w12l_no_such_file.bin", allocated);
	Check("whole file: missing: null, not allocated", data == nullptr && !allocated);
}

void TestCanPlaceHere()
{
	// TechnoTypeClass's placement question (0x716150) is converted (wave
	// 12b, upper range): the expected answers are its own.
	BuildingTypeClass yard;
	CellStruct zero{0, 0};
	CellStruct cell{3, 4};
	HouseClass * const owner = reinterpret_cast<HouseClass *>(&cell); // only compared

	yard.PlaceAnywhere = true;
	Check("place: PlaceAnywhere: true, even at the zero cell", yard.CanPlaceHere(&zero, owner));
	Check("place: through the slot", static_cast<TechnoTypeClass const &>(yard).CanPlaceHere(&zero, owner));

	yard.PlaceAnywhere = false;
	Check("place: TechnoTypeClass's answer at the zero cell, false", !yard.CanPlaceHere(&zero, owner));
	bool const expected = yard.TechnoTypeClass::CanPlaceHere(&cell, owner);
	Check("place: TechnoTypeClass's answer at (3, 4)", yard.CanPlaceHere(&cell, owner) == expected);
	Check("place: through the slot, TechnoTypeClass's answer", static_cast<TechnoTypeClass const &>(yard).CanPlaceHere(&cell,
		owner) == expected);
}

} // namespace

int main()
{
	RulesToTheEnd();
	World world; // the map the tube's destructor looks its cell up in
	TestNoInit();
	TestFindIndex();
	TestFoot();
	TestWholeFile();
	TestCanPlaceHere();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
