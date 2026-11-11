// SmudgeClass and SmudgeTypeClass.
// VERIFIES 0x6B4A50 (SmudgeClass::SmudgeClass)
// VERIFIES 0x6B4FA0 (SmudgeClass::~SmudgeClass, deleting)
// VERIFIES 0x6B4F50 (SmudgeClass::GetClassID)
// VERIFIES 0x6B4F00 (SmudgeClass::Save)
// VERIFIES 0x6B4F20 (SmudgeClass::GetType)
// VERIFIES 0x6B4F30 (SmudgeClass::Size)
// VERIFIES 0x6B4F40 (SmudgeClass::WhatAmI)
// VERIFIES 0x6B4F90 (SmudgeClass::DrawIt)
// VERIFIES 0x6B4BE0 (SmudgeClass::Mark)
// VERIFIES 0x6B5260 (SmudgeTypeClass::SmudgeTypeClass)
// VERIFIES 0x6B6160 (SmudgeTypeClass::~SmudgeTypeClass, deleting)
// VERIFIES 0x6B58D0 (SmudgeTypeClass::GetClassID)
// VERIFIES 0x6B57F0 (SmudgeTypeClass::ComputeCRC)
// VERIFIES 0x6B6130 (SmudgeTypeClass::WhatAmI)
// VERIFIES 0x6B6140 (SmudgeTypeClass::Size)
// VERIFIES 0x6B6150 (SmudgeTypeClass::GetArrayIndex)
// VERIFIES 0x6B5550 (SmudgeTypeClass::SpawnAtMapCoords)
// VERIFIES 0x6B55C0 (SmudgeTypeClass::CreateObject)
// VERIFIES 0x6B5440 (SmudgeTypeClass::FindIndex)
// VERIFIES 0x6B5910 (SmudgeTypeClass::FindOrAllocate)
// VERIFIES 0x6B5490 (SmudgeTypeClass::LoadFromIniList)
// VERIFIES 0x6B5F80 (SmudgeTypeClass::CanPlaceHere)
// VERIFIES 0x6B6080 (SmudgeTypeClass::PlaceAt)
// VERIFIES 0x6B59A0 (SmudgeTypeClass::CreateRandomBurn)
// VERIFIES 0x6B5C90 (SmudgeTypeClass::CreateRandomCrater)
// VERIFIES 0x67C3A0 (VectorClass<SmudgeTypeClass const *>::VectorClass)
// Expected values worked out by hand from the pseudocode and the
// disassembly; the random picks are checked against a second generator
// with the same seed. The cell's smudge fields (CellClass::SmudgeTypeIndex
// / SmudgeData) are checked only when the cell header declares them.
#include "fakes.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "smudge/smudgeclass.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"
#include "trigger/destroyedobjects.h"

#include <cstddef>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// The cell's smudge fields, when the cell header has them.
template<class Cell>
bool HasSmudgeFields(Cell const * cell)
{
	if constexpr (requires { cell->SmudgeTypeIndex; cell->SmudgeData; }) {
		return true;
	} else {
		(void)cell;
		return false;
	}
}

template<class Cell>
int SmudgeIndexOf(Cell const * cell)
{
	if constexpr (requires { cell->SmudgeTypeIndex; }) {
		return cell->SmudgeTypeIndex;
	} else {
		(void)cell;
		return -1;
	}
}

template<class Cell>
int SmudgeDataOf(Cell const * cell)
{
	if constexpr (requires { cell->SmudgeData; }) {
		return cell->SmudgeData;
	} else {
		(void)cell;
		return 0;
	}
}

template<class Cell>
void ClearSmudge(Cell * cell)
{
	if constexpr (requires { cell->SmudgeTypeIndex; cell->SmudgeData; }) {
		cell->SmudgeTypeIndex = -1;
		cell->SmudgeData = 0;
	} else {
		(void)cell;
	}
}

// The scenario, the rules, a view, two tile types (0 can take smudges, 1
// cannot) and a map 10 wide and 20 high, on which cells (8, 6) to (11, 9)
// are legal.
struct World
{
	World() : Cells(0x40000, nullptr), Storage(64)
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		TacticalClass::Instance = &Tactical;
		Soft.Morphable = true;
		Hard.Morphable = false;
		Tiles[0] = &Soft;
		Tiles[1] = &Hard;
		IsometricTileTypeClass::Array.Items = Tiles;
		IsometricTileTypeClass::Array.Count = 2;
		MapClass::Instance.CellItems = Cells.data();
		MapClass::Instance.CellCapacity = static_cast<int>(Cells.size());
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 20};
		for (int y = 4; y < 12; ++y) {
			for (int x = 4; x < 12; ++x) {
				At(x, y);
			}
		}
	}
	~World()
	{
		IsometricTileTypeClass::Array.Items = nullptr;
		IsometricTileTypeClass::Array.Count = 0;
		MapClass::Instance.CellItems = nullptr;
		MapClass::Instance.CellCapacity = 0;
		TacticalClass::Instance = nullptr;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	TacticalClass Tactical{};
	IsometricTileTypeClass Soft, Hard;
	IsometricTileTypeClass * Tiles[2];
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A stream over a byte vector.
struct MemStream : IStream
{
	long Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		(void)buffer;
		(void)count;
		if (read != nullptr) {
			*read = 0;
		}
		return 0;
	}
	long Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (Fail) {
			return static_cast<long>(0x80004005u);
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	bool Fail = false;
};

unsigned Word(std::vector<unsigned char> const & bytes, std::size_t offset)
{
	return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8
		| static_cast<unsigned>(bytes[offset + 2]) << 16 | static_cast<unsigned>(bytes[offset + 3]) << 24;
}

// How many cells were marked for redraw since the last call: each one is
// queued for the radar once (the queue is emptied here).
int Redrawn()
{
	int const count = RadarClass::Instance.unknown_cells_1224.Count;
	RadarClass::Instance.unknown_cells_1224.Count = 0;
	return count;
}

// Deletes the smudge objects the placing left queued for destruction.
void Sweep(int from)
{
	while (DestroyedObjects.Count > from) {
		AbstractClass * const gone = DestroyedObjects.Items[DestroyedObjects.Count - 1];
		--DestroyedObjects.Count;
		delete gone;
	}
}

void TestTypeSlots()
{
	TheWorld();
	static SmudgeTypeClass plain;
	Check("type: kind", plain.WhatAmI() == AbstractType::SmudgeType && static_cast<int>(plain.WhatAmI()) == 0x1E);
	CheckIs("type: size", plain.Size(), 0x2A4);
	plain.ArrayIndex = 17;
	CheckIs("type: array index", plain.GetArrayIndex(), 17);
	ClassID id{};
	Check("type: class id", plain.GetClassID(&id) == 0 && id.Data1 == 0x5AF2CE78u && id.Data2 == 0x0634 && id.Data3 == 0x11D2
		&& id.Data4[0] == 0xAC && id.Data4[1] == 0xA4 && id.Data4[2] == 0x00 && id.Data4[3] == 0x60
		&& id.Data4[4] == 0x08 && id.Data4[5] == 0x05 && id.Data4[6] == 0x5B && id.Data4[7] == 0xB5);
	Check("type: class id without a place", static_cast<int>(plain.GetClassID(nullptr)) == static_cast<int>(0x80004003u));

	// The checksum: the base's part, then index, crater, burn, width,
	// height in that order.
	plain.Crater = true;
	plain.Burn = false;
	plain.Width = 3;
	plain.Height = 2;
	CRCEngine got;
	plain.ComputeCRC(got);
	CRCEngine want;
	plain.AbstractTypeClass::ComputeCRC(want);
	want(17);
	want(true);
	want(false);
	want(3);
	want(2);
	Check("type: checksum", got() == want());
	plain.Burn = true;
	CRCEngine other;
	plain.ComputeCRC(other);
	Check("type: checksum sees the burn flag", other() != want());
	plain.ArrayIndex = -1;
}

void TestTypeConstructor()
{
	TheWorld();
	int const before = SmudgeTypeClass::Array.Count;
	static SmudgeTypeClass first("W9U_CR1");
	Check("ctor: listed, index found", SmudgeTypeClass::Array.Count == before + 1
		&& SmudgeTypeClass::Array.Items[before] == &first && first.ArrayIndex == before);
	Check("ctor: one cell, neither crater nor burn", first.Width == 1 && first.Height == 1 && !first.Crater && !first.Burn);
	Check("ctor: flags", first.RadarInvisible && !first.Selectable && !first.LegalTarget && first.Insignificant
		&& first.Immune && !first.AllowCellContent);
	Check("ctor: the name", std::strcmp(first.ID, "W9U_CR1") == 0);

	// FindIndex: case-insensitive; null and unknown names find nothing.
	CheckIs("find: by name", SmudgeTypeClass::FindIndex("w9u_cr1"), before);
	CheckIs("find: unknown", SmudgeTypeClass::FindIndex("W9U_NOPE"), -1);
	CheckIs("find: null", SmudgeTypeClass::FindIndex(nullptr), -1);

	// FindOrAllocate: the existing type; "none" and "<none>" are nobody;
	// a new name makes a type.
	Check("allocate: an existing type is answered", SmudgeTypeClass::FindOrAllocate("w9u_CR1") == &first
		&& SmudgeTypeClass::Array.Count == before + 1);
	Check("allocate: none", SmudgeTypeClass::FindOrAllocate("NONE") == nullptr
		&& SmudgeTypeClass::FindOrAllocate("<None>") == nullptr && SmudgeTypeClass::Array.Count == before + 1);
	SmudgeTypeClass * const made = SmudgeTypeClass::FindOrAllocate("W9U_CR2");
	Check("allocate: a new type", made != nullptr && made != &first && SmudgeTypeClass::Array.Count == before + 2
		&& made->ArrayIndex == before + 1 && std::strcmp(made->ID, "W9U_CR2") == 0);

	// The destructor: the image goes although the type never said it was
	// its own, the type leaves the list (those behind move up; their
	// ArrayIndex is not renumbered).
	static SmudgeTypeClass last("W9U_CR3");
	Check("ctor: a third", last.ArrayIndex == before + 2);
	if (made != nullptr) {
		made->Image = static_cast<SHPStruct *>(::operator new(16));
		made->ImageAllocated = false;
		delete made;
		Check("dtor: left the list", SmudgeTypeClass::Array.Count == before + 2
			&& SmudgeTypeClass::Array.Items[before] == &first && SmudgeTypeClass::Array.Items[before + 1] == &last);
		Check("dtor: the others keep their index", last.ArrayIndex == before + 2);
		CheckIs("find: after the removal", SmudgeTypeClass::FindIndex("W9U_CR3"), before + 1);
	}
}

void TestLoadFromIniList()
{
	TheWorld();
	static SmudgeTypeClass themed("w9usmg");
	static SmudgeTypeClass plain("w9usmp");
	themed.Theater = true;
	plain.Theater = false;
	static SHPStruct old{};
	themed.Image = &old;
	plain.Image = &old;
	std::remove("w9usmg.URB");
	std::remove("w9usmp.URB");
	unsigned char const bytes[10] = {0, 0, 9, 0, 7, 0, 1, 0, 0xC1, 0xC2};
	for (char const * name : {"w9usmg.URB", "w9usmp.URB"}) {
		std::FILE * const file = std::fopen(name, "wb");
		Check("the image file can be written", file != nullptr);
		if (file != nullptr) {
			std::fwrite(bytes, 1, sizeof bytes, file);
			std::fclose(file);
		}
	}
	// Theater 2 is urban: "URB".
	SmudgeTypeClass::LoadFromIniList(2);
	Check("load: the theater file is read whole", themed.Image != nullptr && themed.Image != &old
		&& std::memcmp(themed.Image, bytes, sizeof bytes) == 0);
	Check("load: the flag is left alone", !themed.ImageAllocated);
	Check("load: a type without the Theater flag is skipped", plain.Image == &old);
	// No such file (the snow theater's): the image becomes null.
	SHPStruct * const loaded = themed.Image;
	SmudgeTypeClass::LoadFromIniList(1);
	Check("load: a missing file gives no image", themed.Image == nullptr);
	::operator delete(loaded);
	// A theater outside the table reads nothing.
	themed.Image = &old;
	SmudgeTypeClass::LoadFromIniList(6);
	SmudgeTypeClass::LoadFromIniList(-1);
	Check("load: a theater outside the six", themed.Image == &old);
	themed.Image = nullptr;
	plain.Image = nullptr;
	themed.Theater = false;
	std::remove("w9usmg.URB");
	std::remove("w9usmp.URB");
}

void TestPlacing()
{
	World & world = TheWorld();
	static SmudgeTypeClass one("W9U_ONE");
	static SmudgeTypeClass wide("W9U_WIDE");
	wide.Width = 3;
	wide.Height = 2;
	CellStruct const at{8, 6};
	CellClass & origin = world.At(8, 6);

	Check("can place: a clear cell", one.CanPlaceHere(&at, false));
	Check("can place: 3 x 2 clear cells", wide.CanPlaceHere(&at, false));
	// A slope under any of the cells refuses.
	world.At(10, 7).SlopeIndex = 3;
	Check("can place: a slope in the last cell", !wide.CanPlaceHere(&at, false) && one.CanPlaceHere(&at, false));
	world.At(10, 7).SlopeIndex = 0;
	// An overlay.
	world.At(9, 6).OverlayTypeIndex = 4;
	Check("can place: an overlay", !wide.CanPlaceHere(&at, false));
	world.At(9, 6).OverlayTypeIndex = -1;
	// A tile that takes no smudge; a tile index outside the list reads
	// tile 0.
	world.At(8, 7).IsoTileTypeIndex = 1;
	Check("can place: a hard tile", !wide.CanPlaceHere(&at, false));
	world.At(8, 7).IsoTileTypeIndex = 2;
	Check("can place: a tile index past the list counts as tile 0", wide.CanPlaceHere(&at, false));
	world.At(8, 7).IsoTileTypeIndex = -5;
	Check("can place: so does a negative one", wide.CanPlaceHere(&at, false));
	world.At(8, 7).IsoTileTypeIndex = 0;
	// A building, unless ignored.
	{
		bool const savedActive = Game::IsActive;
		Game::IsActive = true; // CellClass::GetBuilding finds nothing otherwise
		FakeBuilding building;
		building.InLimbo = false;
		origin.FirstObject = &building;
		Check("can place: a building refuses", !one.CanPlaceHere(&at, false));
		Check("can place: unless buildings are ignored", one.CanPlaceHere(&at, true));
		origin.FirstObject = nullptr;
		Game::IsActive = savedActive;
	}
	// Quirk: only the origin is tested against the map's edge. (4, 4) is
	// outside (4 + 4 is not above the width 10); from (8, 6) a smudge
	// reaching illegal cells is still allowed.
	CellStruct const outside{4, 4};
	Check("can place: an origin outside the map", !one.CanPlaceHere(&outside, false));
	static SmudgeTypeClass huge("W9U_HUGE");
	huge.Width = 4;
	huge.Height = 6; // rows 6 to 11; (11, 11) is on the map's far side still
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 4}; // now x + y may be 18 at most
	Check("can place: cells past the edge are not tested", huge.CanPlaceHere(&at, false));
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 20};
	// An existing smudge refuses (when the cell carries the field).
	if (HasSmudgeFields(&origin)) {
		wide.ArrayIndex = 5;
		CellStruct const second{8, 8};
		wide.PlaceAt(&second);
		Check("place: every cell takes the type", SmudgeIndexOf(&world.At(8, 8)) == 5 && SmudgeIndexOf(&world.At(10, 9)) == 5
			&& SmudgeIndexOf(&world.At(11, 8)) == -1 && SmudgeIndexOf(&world.At(8, 10)) == -1);
		Check("place: the cell's number within the smudge", SmudgeDataOf(&world.At(8, 8)) == 0
			&& SmudgeDataOf(&world.At(10, 8)) == 2 && SmudgeDataOf(&world.At(8, 9)) == 3 && SmudgeDataOf(&world.At(10, 9)) == 5);
		Check("can place: a cell that holds a smudge", !one.CanPlaceHere(&second, false));
		for (int y = 8; y < 10; ++y) {
			for (int x = 8; x < 11; ++x) {
				ClearSmudge(&world.At(x, y));
			}
		}
	} else {
		std::printf("note: CellClass::SmudgeTypeIndex / SmudgeData are not declared; the cell checks are off\n");
	}
	// PlaceAt marks every cell for redraw.
	{
		int const savedAreas = Drawing::DirtyAreas.Count;
		int const savedQueued = RadarClass::Instance.unknown_cells_1224.Count;
		Redrawn();
		CellStruct const second{8, 8};
		wide.PlaceAt(&second);
		CheckIs("place: six cells redrawn", Redrawn(), 6);
		Drawing::DirtyAreas.Count = savedAreas;
		RadarClass::Instance.unknown_cells_1224.Count = savedQueued;
		for (int y = 8; y < 10; ++y) {
			for (int x = 8; x < 11; ++x) {
				ClearSmudge(&world.At(x, y));
			}
		}
	}
	wide.ArrayIndex = SmudgeTypeClass::Array.FindItemIndex(&wide);
}

void TestObject()
{
	World & world = TheWorld();
	bool const savedActive = Game::IsActive;
	int const savedInit = Unsorted::ScenarioInit;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	int const savedAreas = Drawing::DirtyAreas.Count;
	int const savedQueued = RadarClass::Instance.unknown_cells_1224.Count;
	int const savedDestroyed = DestroyedObjects.Count;
	static SmudgeTypeClass type("W9U_OBJ");
	type.Width = 2;
	type.Height = 1;
	int const before = SmudgeClass::Array.Count;

	// The zero coordinates: listed, put nowhere.
	{
		SmudgeClass loose(&type, CoordStruct{0, 0, 0}, 3);
		Check("object: listed", SmudgeClass::Array.Count == before + 1 && SmudgeClass::Array.Items[before] == &loose);
		Check("object: put nowhere", loose.InLimbo && !loose.IsOnMap && loose.IsAlive && SmudgeClass::PlacingOwnerIndex == -1);
		Check("object: kind and size", loose.WhatAmI() == AbstractType::Smudge && static_cast<int>(loose.WhatAmI()) == 0x1D
			&& loose.Size() == 0xB0);
		Check("object: its type", loose.GetType() == &type && loose.Type == &type);
		ClassID id{};
		Check("object: class id", loose.GetClassID(&id) == 0 && id.Data1 == 0x0E272DC5u && id.Data2 == 0x9C0F
			&& id.Data3 == 0x11D1 && id.Data4[0] == 0xB7 && id.Data4[1] == 0x09 && id.Data4[2] == 0x00
			&& id.Data4[3] == 0xA0 && id.Data4[4] == 0x24 && id.Data4[5] == 0xDD && id.Data4[6] == 0xAF && id.Data4[7] == 0xD1);
		Check("object: class id without a place", static_cast<int>(loose.GetClassID(nullptr)) == static_cast<int>(0x80004003u));
		// DrawIt does nothing (and needs nothing).
		loose.DrawIt(nullptr, nullptr);

		// Save: the object's address, then 0xB0 bytes of image with the
		// type's id at +0xAC; the dirty flag cleared on request.
		MemStream stream;
		loose.Dirty = true;
		Check("save: ok", loose.Save(&stream, 0) == 0 && loose.Dirty);
		Check("save: four bytes and the image", stream.Bytes.size() == 4 + 0xB0
			&& Word(stream.Bytes, 0) == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&loose))
			&& Word(stream.Bytes, 4 + 0xAC) == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&type)));
		Check("save: clears the dirty flag when asked", loose.Save(&stream, 1) == 0 && !loose.Dirty);
		Check("save: without a stream", static_cast<int>(loose.Save(nullptr, 1)) == static_cast<int>(0x80004003u));
		stream.Fail = true;
		loose.Dirty = true;
		Check("save: a failed write is answered, the flag stays", static_cast<int>(loose.Save(&stream, 1)) < 0 && loose.Dirty);

		// Mark on an object in limbo: ObjectClass refuses.
		Check("mark: in limbo", !loose.Mark(MarkType::Down));
		// The destructor (the game is not running: no Limbo).
		Game::IsActive = false;
	}
	Check("dtor: left the list", SmudgeClass::Array.Count == before);

	// Placed: the smudge is written into the cells and the object, its
	// work done, queued for destruction.
	Game::IsActive = true;
	Unsorted::ScenarioInit = 0;
	Unsorted::ArmageddonMode = false;
	type.ArrayIndex = 9;
	{
		CoordStruct const where{8 * 256 + 128, 6 * 256 + 128, 0};
		SmudgeClass * const smudge = new SmudgeClass(&type, where, 4);
		Check("placed: the owner index is put back", SmudgeClass::PlacingOwnerIndex == -1);
		Check("placed: the object is finished", !smudge->IsAlive && !smudge->IsOnMap && smudge->InLimbo);
		Check("placed: queued for destruction", DestroyedObjects.Count == savedDestroyed + 1
			&& DestroyedObjects.Items[savedDestroyed] == smudge);
		if (HasSmudgeFields(&world.At(8, 6))) {
			Check("placed: both cells hold the type", SmudgeIndexOf(&world.At(8, 6)) == 9 && SmudgeIndexOf(&world.At(9, 6)) == 9
				&& SmudgeDataOf(&world.At(8, 6)) == 0 && SmudgeDataOf(&world.At(9, 6)) == 1
				&& SmudgeIndexOf(&world.At(10, 6)) == -1);
		}
		Sweep(savedDestroyed);
		Check("placed: the swept object left the list", SmudgeClass::Array.Count == before);

		// A second smudge on the same cells finds them taken (when the
		// cell carries the field): the object goes all the same.
		Redrawn();
		SmudgeClass * const again = new SmudgeClass(&type, where, -1);
		Check("placed twice: the object is finished", !again->IsAlive && DestroyedObjects.Count == savedDestroyed + 1);
		int const twice = Redrawn();
		if (HasSmudgeFields(&world.At(8, 6))) {
			CheckIs("placed twice: no cell is redrawn", twice, 0);
		}
		Sweep(savedDestroyed);
		// During scenario set-up the cells are not asked.
		Unsorted::ScenarioInit = 1;
		world.At(8, 6).SlopeIndex = 2; // would refuse
		SmudgeClass * const forced = new SmudgeClass(&type, where, -1);
		CheckIs("set-up: placed without asking", Redrawn(), 2);
		Check("set-up: the object is finished", !forced->IsAlive);
		Sweep(savedDestroyed);
		// So in Armageddon mode.
		Unsorted::ScenarioInit = 0;
		Unsorted::ArmageddonMode = true;
		new SmudgeClass(&type, where, -1);
		CheckIs("armageddon: placed without asking", Redrawn(), 2);
		Sweep(savedDestroyed);
		Unsorted::ArmageddonMode = false;
		// Otherwise the slope refuses: nothing is drawn, the object goes.
		SmudgeClass * const refused = new SmudgeClass(&type, where, -1);
		CheckIs("refused: no cell is redrawn", Redrawn(), 0);
		Check("refused: the object is finished all the same", !refused->IsAlive);
		Sweep(savedDestroyed);
		world.At(8, 6).SlopeIndex = 0;
		ClearSmudge(&world.At(8, 6));
		ClearSmudge(&world.At(9, 6));
	}

	// A smudge that cannot be put on the map (the game is not running):
	// removed again, and the owner index is not put back.
	Game::IsActive = false;
	{
		CoordStruct const where{8 * 256 + 128, 6 * 256 + 128, 0};
		SmudgeClass * const failed = new SmudgeClass(&type, where, 6);
		Check("failed: removed", !failed->IsAlive && DestroyedObjects.Count == savedDestroyed + 1
			&& DestroyedObjects.Items[savedDestroyed] == failed);
		CheckIs("failed: the owner index stays", SmudgeClass::PlacingOwnerIndex, 6);
		SmudgeClass::PlacingOwnerIndex = -1;
		Sweep(savedDestroyed);
	}

	// Mark: only Down and ChangeRedraw place; the others answer false
	// although ObjectClass acted.
	Game::IsActive = true;
	{
		SmudgeClass * const marked = new SmudgeClass(&type, CoordStruct{0, 0, 0}, -1);
		marked->InLimbo = false;
		marked->Location = CoordStruct{10 * 256 + 128, 8 * 256 + 128, 0};
		marked->IsOnMap = true;
		Check("mark: Up is ObjectClass's and answers false", !marked->Mark(MarkType::Up) && !marked->IsOnMap && marked->IsAlive);
		Check("mark: Change answers false", !marked->Mark(MarkType::Change) && marked->IsAlive);
		Redrawn();
		Check("mark: ChangeRedraw places", marked->Mark(MarkType::ChangeRedraw) && !marked->IsOnMap && !marked->IsAlive);
		CheckIs("mark: two cells redrawn", Redrawn(), 2);
		if (HasSmudgeFields(&world.At(10, 8))) {
			Check("mark: the cells from the object's cell on", SmudgeIndexOf(&world.At(10, 8)) == 9
				&& SmudgeIndexOf(&world.At(11, 8)) == 9);
		}
		ClearSmudge(&world.At(10, 8));
		ClearSmudge(&world.At(11, 8));
		Sweep(savedDestroyed);
	}

	// The type's two creators.
	{
		ObjectClass * const made = type.CreateObject(nullptr);
		SmudgeClass * const smudge = dynamic_cast<SmudgeClass *>(made);
		Check("create object: a smudge put nowhere", smudge != nullptr && smudge->Type == &type && smudge->InLimbo
			&& smudge->IsAlive && SmudgeClass::Array.Count == before + 1 && DestroyedObjects.Count == savedDestroyed);
		delete made;
		Check("create object: gone again", SmudgeClass::Array.Count == before);
		CellStruct cell{10, 8};
		Redrawn();
		Check("spawn: true", type.SpawnAtMapCoords(&cell, nullptr));
		Check("spawn: placed at the cell", DestroyedObjects.Count == savedDestroyed + 1 && Redrawn() == 2);
		if (DestroyedObjects.Count == savedDestroyed + 1) {
			SmudgeClass * const spawned = static_cast<SmudgeClass *>(DestroyedObjects.Items[savedDestroyed]);
			Check("spawn: the middle of the cell on the ground", spawned->Location.X == 10 * 256 + 128
				&& spawned->Location.Y == 8 * 256 + 128 && spawned->Location.Z == 0);
		}
		ClearSmudge(&world.At(10, 8));
		ClearSmudge(&world.At(11, 8));
		Sweep(savedDestroyed);
	}

	type.ArrayIndex = SmudgeTypeClass::Array.FindItemIndex(&type);
	Drawing::DirtyAreas.Count = savedAreas;
	RadarClass::Instance.unknown_cells_1224.Count = savedQueued;
	Game::IsActive = savedActive;
	Unsorted::ScenarioInit = savedInit;
	Unsorted::ArmageddonMode = savedArmageddon;
}

void TestRandom()
{
	World & world = TheWorld();
	bool const savedActive = Game::IsActive;
	int const savedInit = Unsorted::ScenarioInit;
	int const savedAreas = Drawing::DirtyAreas.Count;
	int const savedQueued = RadarClass::Instance.unknown_cells_1224.Count;
	int const savedDestroyed = DestroyedObjects.Count;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 0;

	// Only these four are of a kind while the test runs: the others made
	// above are neither burn nor crater.
	static SmudgeTypeClass burnSmall("W9U_BS"), burnBig("W9U_BB"), craterSmall("W9U_CS"), craterBig("W9U_CB");
	burnSmall.Burn = true;
	burnBig.Burn = true;
	burnBig.Width = 2;
	burnBig.Height = 2;
	craterSmall.Crater = true;
	craterBig.Crater = true;
	craterBig.Width = 2;
	craterBig.Height = 2;
	CoordStruct const where{8 * 256 + 20, 6 * 256 + 200, 0};
	auto LastType = [savedDestroyed]() -> SmudgeTypeClass * {
		if (DestroyedObjects.Count != savedDestroyed + 1) {
			return nullptr;
		}
		return static_cast<SmudgeClass *>(DestroyedObjects.Items[savedDestroyed])->Type;
	};
	auto Tidy = [&world, savedDestroyed]() {
		Sweep(savedDestroyed);
		for (int y = 6; y < 8; ++y) {
			for (int x = 8; x < 10; ++x) {
				ClearSmudge(&world.At(x, y));
			}
		}
	};

	// The zero cell: nothing, not even a draw.
	world.Scenario.Random = Randomizer(77u);
	Randomizer twin(77u);
	Check("random: the zero cell", !SmudgeTypeClass::CreateRandomBurn(CoordStruct{255, 255, 0}, 100, 100, false)
		&& DestroyedObjects.Count == savedDestroyed);
	Check("random: nothing drawn for the zero cell", world.Scenario.Random.Random() == twin.Random());

	// Small: the one-cell type is the only one that fits; one draw
	// (RandomRanged(0, 0)).
	world.Scenario.Random = Randomizer(78u);
	twin = Randomizer(78u);
	Check("burn, small: answers false", !SmudgeTypeClass::CreateRandomBurn(where, 30, 30, false));
	Check("burn, small: the one-cell burn", LastType() == &burnSmall);
	twin.RandomRanged(0, 0);
	Check("burn, small: one draw", world.Scenario.Random.Random() == twin.Random());
	Tidy();
	Check("crater, small: the one-cell crater", !SmudgeTypeClass::CreateRandomCrater(where, 30, 30, false)
		&& LastType() == &craterSmall);
	Tidy();

	// Big: only the types more than one cell each way.
	Check("burn, big: the 2 x 2 burn", !SmudgeTypeClass::CreateRandomBurn(where, 30, 30, true) && LastType() == &burnBig);
	Tidy();
	Check("crater, big: the 2 x 2 crater", !SmudgeTypeClass::CreateRandomCrater(where, 30, 30, true) && LastType() == &craterBig);
	Tidy();

	// Small with a wide and high picture (above 60 and 50): both fit, the
	// generator picks between the two in list order.
	for (unsigned seed = 1; seed <= 6; ++seed) {
		world.Scenario.Random = Randomizer(seed);
		twin = Randomizer(seed);
		SmudgeTypeClass::CreateRandomBurn(where, 61, 51, false);
		SmudgeTypeClass * const expected = twin.RandomRanged(0, 1) == 0 ? &burnSmall : &burnBig;
		if (LastType() != expected) {
			std::printf("FAIL burn, any size: seed %u\n", seed);
			++failures;
		}
		Tidy();
	}
	// At exactly 60 x 50 the size rule still holds.
	SmudgeTypeClass::CreateRandomBurn(where, 60, 51, false);
	Check("burn: a width of 60 is not above 60", LastType() == &burnSmall);
	Tidy();
	SmudgeTypeClass::CreateRandomBurn(where, 61, 50, false);
	Check("burn: a height of 50 is not above 50", LastType() == &burnSmall);
	Tidy();

	// No type of the wanted size: any that can be placed. A slope under
	// the second column keeps the 2 x 2 type out; "big" then falls back to
	// the one-cell type.
	world.At(9, 6).SlopeIndex = 1;
	SmudgeTypeClass::CreateRandomBurn(where, 30, 30, true);
	Check("burn, big: falls back to what can be placed", LastType() == &burnSmall);
	Tidy();
	// Nothing can be placed: nothing is made.
	world.At(8, 6).SlopeIndex = 1;
	Check("burn: nothing can be placed", !SmudgeTypeClass::CreateRandomBurn(where, 30, 30, false)
		&& DestroyedObjects.Count == savedDestroyed);
	world.At(8, 6).SlopeIndex = 0;
	world.At(9, 6).SlopeIndex = 0;
	// Negative coordinates divide toward zero: (-255, 6 cells) is cell
	// (0, 6), which is outside this map.
	Check("burn: a cell off the map", !SmudgeTypeClass::CreateRandomBurn(CoordStruct{-255, 6 * 256, 0}, 30, 30, false)
		&& DestroyedObjects.Count == savedDestroyed);

	burnSmall.Burn = false;
	burnBig.Burn = false;
	craterSmall.Crater = false;
	craterBig.Crater = false;
	Drawing::DirtyAreas.Count = savedAreas;
	RadarClass::Instance.unknown_cells_1224.Count = savedQueued;
	Game::IsActive = savedActive;
	Unsorted::ScenarioInit = savedInit;
}

void TestVector()
{
	// The vector constructor's instantiation for the type lists.
	VectorClass<SmudgeTypeClass const *> empty(0, nullptr);
	Check("vector: empty", empty.Items == nullptr && empty.Capacity == 0 && empty.IsInitialized && !empty.IsAllocated);
	SmudgeTypeClass const * buffer[3] = {};
	VectorClass<SmudgeTypeClass const *> lent(3, buffer);
	Check("vector: a lent buffer", lent.Items == buffer && lent.Capacity == 3 && !lent.IsAllocated);
	VectorClass<SmudgeTypeClass const *> owned(5, nullptr);
	Check("vector: its own block", owned.Items != nullptr && owned.Capacity == 5 && owned.IsAllocated);
	// A buffer with a capacity of 0 is not taken.
	VectorClass<SmudgeTypeClass const *> none(0, buffer);
	Check("vector: no capacity, no buffer", none.Items == nullptr && !none.IsAllocated);
}

} // namespace

int main()
{
	TestTypeSlots();
	TestTypeConstructor();
	TestLoadFromIniList();
	TestPlacing();
	TestObject();
	TestRandom();
	TestVector();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
