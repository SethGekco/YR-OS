// CellClass's loading and its save image (wave 18a). Expected values by
// hand from the disassembly: a cell saved by CellClass::Save (the image
// now CellClass's) and loaded into a new cell; the swizzle requests read
// from the swizzle manager's list.
// VERIFIES 0x4839F0
#include "w12n_common.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

using W12n::ByteStream;
using W12n::ClearSwizzles;

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

std::uintptr_t Id(void const * pointer)
{
	return reinterpret_cast<std::uintptr_t>(pointer);
}

// A cell that counts its destruction.
int cellsGone = 0;
struct Counted : CellClass
{
	~Counted() override { ++cellsGone; }
};

// A stream that fails from its `failAt`-th read on (0 for never).
struct Failing : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		++Reads;
		if (FailAt != 0 && Reads >= FailAt) {
			return static_cast<long>(static_cast<int>(0x80030003u));
		}
		return ByteStream::Read(buffer, count, read);
	}
	int Reads = 0;
	int FailAt = 0;
};

// The map: cells 0..7 by 0..7 as pointers (rows of 0x200).
std::vector<CellClass *> pointers(0x200 * 8, nullptr);

CellClass *& Slot(int x, int y)
{
	return pointers[static_cast<std::size_t>(y * 0x200 + x)];
}

DynamicVectorClass<FoggedObjectClass *> fogged;

// A cell at (5, 3) with every field set.
void Fill(CellClass & cell)
{
	cell.MapCoords = CellStruct{5, 3};
	fogged.Clear();
	fogged.AddItem(Fake<FoggedObjectClass>(0x1110));
	fogged.AddItem(Fake<FoggedObjectClass>(0x2220));
	cell.FoggedObjects = &fogged;
	cell.BridgeOwnerCell = Fake<CellClass>(0x3330);
	cell.unknown_30 = Fake<AbstractClass>(0x4440);
	cell.LightConvert = Fake<LightConvertClass>(0x5550);
	cell.IsoTileTypeIndex = 77;
	cell.AttachedTag = Fake<TagClass>(0x6660);
	cell.Rubble = Fake<BuildingTypeClass>(0x7770);
	cell.OverlayTypeIndex = 0x21;
	cell.SmudgeTypeIndex = 4;
	cell.Passability = 3;
	cell.WallOwnerIndex = 2;
	cell.InfantryOwnerIndex = 1;
	cell.AltInfantryOwnerIndex = 6;
	cell.VisibleFrame = 900;
	cell.unknown_60 = 901;
	cell.RedrawFrame = 902;
	cell.InViewportRect = RectangleStruct{-7, 8, 60, 30};
	cell.CloakedByHouses = 0x80000011u;
	for (int i = 0; i < 0x18; ++i) {
		cell.SensorsOfHouses[i] = static_cast<unsigned short>(i + 1);
		cell.DisguiseSensorsOfHouses[i] = static_cast<unsigned short>(0x100 + i);
	}
	cell.BaseSpacerOfHouses = 0x5u;
	cell.Jumpjet = Fake<FootClass>(0x8880);
	cell.FirstObject = Fake<ObjectClass>(0x9990);
	cell.AltObject = nullptr;
	cell.Land = static_cast<LandType>(7);
	cell.RadLevel = 123.25;
	cell.RadSite = Fake<RadSiteClass>(0xAAA0);
	cell.PixelFX = Fake<PixelFXClass>(0xBBB0);
	cell.OccupyHeightsCoveringMe = 2;
	cell.Intensity = 0x12345u;
	cell.Ambient = 11;
	cell.Intensity_Normal = 12;
	cell.Intensity_Terrain = 13;
	cell.Color1_Blue = 14;
	cell.Color2_Red = 15;
	cell.Color2_Green = 16;
	cell.Color2_Blue = 17;
	cell.TubeIndex = -3;
	cell.unknown_118 = 9;
	cell.IsIceGrowthAllowed = true;
	cell.SubTileIndex = 5;
	cell.Level = 4;
	cell.SlopeIndex = 12;
	cell.unknown_11D = 2;
	cell.OverlayData = 0x31;
	cell.SmudgeData = 0x32;
	cell.Visibility = -2;
	cell.Foggedness = 7;
	cell.BlockedNeighbours = 3;
	cell.OccupationFlags = 0x45u;
	cell.AltOccupationFlags = 0x46u;
	cell.AltFlags = 0x47u;
	cell.ShroudCounter = -1;
	cell.GapsCoveringThisCell = 5;
	cell.VisibilityChanged = true;
	cell.unknown_13C = 8;
	cell.Flags = 0x10000010u;
}

// The fields a load keeps as the image had them.
bool SameValues(CellClass const & a, CellClass const & b)
{
	bool same = a.MapCoords.X == b.MapCoords.X && a.MapCoords.Y == b.MapCoords.Y
		&& a.IsoTileTypeIndex == b.IsoTileTypeIndex && a.OverlayTypeIndex == b.OverlayTypeIndex
		&& a.SmudgeTypeIndex == b.SmudgeTypeIndex && a.WallOwnerIndex == b.WallOwnerIndex
		&& a.InfantryOwnerIndex == b.InfantryOwnerIndex && a.AltInfantryOwnerIndex == b.AltInfantryOwnerIndex
		&& a.VisibleFrame == b.VisibleFrame && a.unknown_60 == b.unknown_60 && a.RedrawFrame == b.RedrawFrame
		&& a.InViewportRect.X == b.InViewportRect.X && a.InViewportRect.Y == b.InViewportRect.Y
		&& a.InViewportRect.Width == b.InViewportRect.Width && a.InViewportRect.Height == b.InViewportRect.Height
		&& a.CloakedByHouses == b.CloakedByHouses && a.BaseSpacerOfHouses == b.BaseSpacerOfHouses
		&& a.Land == b.Land && a.RadLevel == b.RadLevel && a.OccupyHeightsCoveringMe == b.OccupyHeightsCoveringMe
		&& a.Intensity == b.Intensity && a.Ambient == b.Ambient && a.Intensity_Normal == b.Intensity_Normal
		&& a.Intensity_Terrain == b.Intensity_Terrain && a.Color1_Blue == b.Color1_Blue
		&& a.Color2_Red == b.Color2_Red && a.Color2_Green == b.Color2_Green && a.Color2_Blue == b.Color2_Blue
		&& a.TubeIndex == b.TubeIndex && a.unknown_118 == b.unknown_118
		&& a.IsIceGrowthAllowed == b.IsIceGrowthAllowed && a.SubTileIndex == b.SubTileIndex && a.Level == b.Level
		&& a.SlopeIndex == b.SlopeIndex && a.unknown_11D == b.unknown_11D && a.OverlayData == b.OverlayData
		&& a.SmudgeData == b.SmudgeData && a.Visibility == b.Visibility && a.Foggedness == b.Foggedness
		&& a.BlockedNeighbours == b.BlockedNeighbours && a.OccupationFlags == b.OccupationFlags
		&& a.AltOccupationFlags == b.AltOccupationFlags && a.AltFlags == b.AltFlags
		&& a.ShroudCounter == b.ShroudCounter && a.GapsCoveringThisCell == b.GapsCoveringThisCell
		&& a.VisibilityChanged == b.VisibilityChanged && a.unknown_13C == b.unknown_13C && a.Flags == b.Flags
		&& a.UniqueID == b.UniqueID;
	for (int i = 0; i < 0x18; ++i) {
		same = same && a.SensorsOfHouses[i] == b.SensorsOfHouses[i]
			&& a.DisguiseSensorsOfHouses[i] == b.DisguiseSensorsOfHouses[i];
	}
	return same;
}

bool Request(int index, std::uintptr_t id, void const * where)
{
	DynamicVectorClass<SwizzlePointerClass> const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	return index < old.Count && old.Items[index].ID == id && old.Items[index].Pointer == where;
}

// The saved cell's bytes.
std::vector<unsigned char> Saved(CellClass & source)
{
	ByteStream out;
	source.CellClass::Save(&out, 1);
	return out.Bytes;
}

void TestImage()
{
	CellClass source;
	Fill(source);
	std::vector<unsigned char> const bytes = Saved(source);
	Check("image: the address, 0x148 bytes, the count and two ids", bytes.size() == 4 + 0x148 + 12);
	ByteStream view;
	view.Bytes = bytes;
	// The image starts at 4.
	Check("image: the coordinates", view.Word(4 + 0x24) == 0x00030005u);
	Check("image: pointers as ids", view.Word(4 + 0x28) == static_cast<unsigned>(Id(&fogged))
		&& view.Word(4 + 0x2C) == 0x3330 && view.Word(4 + 0x34) == 0x5550 && view.Word(4 + 0xFC) == 0xBBB0);
	Check("image: words", view.Word(4 + 0x38) == 77 && view.Word(4 + 0x44) == 0x21 && view.Word(4 + 0x68) == 0xFFFFFFF9u
		&& view.Word(4 + 0x140) == 0x10000010u && view.Word(4 + 0x130) == 0xFFFFFFFFu);
	Check("image: halves and bytes", view.Word(4 + 0x7C) == 0x00020001u && view.Word(4 + 0xAC) == 0x01010100u
		&& view.Word(4 + 0x114) == 0xFFFD0011u && view.Word(4 + 0x118) == 0x04050109u
		&& view.Word(4 + 0x11C) == 0x3231020Cu && view.Word(4 + 0x120) == 0x000307FEu);
	double rad = 0.0;
	std::memcpy(&rad, bytes.data() + 4 + 0xF0, 8);
	Check("image: RadLevel's eight bytes", rad == 123.25);
	Check("image: the tail", view.Word(4 + 0x148) == 2 && view.Word(4 + 0x14C) == 0x1110 && view.Word(4 + 0x150) == 0x2220);
	source.FoggedObjects = nullptr;
	source.PixelFX = nullptr; // an id, not a glint: the destructor deletes one (wave 19a)
}

void TestLoad()
{
	MapClass & map = MapClass::Instance;
	map.Cells.Items = pointers.data();
	map.Cells.Capacity = static_cast<int>(pointers.size());

	CellClass source;
	Fill(source);
	ByteStream stream;
	stream.Bytes = Saved(source);
	source.FoggedObjects = nullptr;
	source.PixelFX = nullptr; // an id, not a glint: the destructor deletes one (wave 19a)

	// The cell in the map's place is deleted and replaced.
	auto * const old = new Counted;
	Slot(5, 3) = old;
	ClearSwizzles();
	auto * const cell = new CellClass;
	CellClass * const target = cell;
	Check("load: 0", target->Load(&stream) == 0);
	Check("load: all read", stream.Position == stream.Bytes.size());
	Check("load: the values", SameValues(*target, source));
	Check("load: no palette, passability 0, no PixelFX", target->LightConvert == nullptr && target->Passability == 0
		&& target->PixelFX == nullptr);
	Check("load: the map's cell replaced", cellsGone == 1 && Slot(5, 3) == target);
	Check("load: a new list of the two", target->FoggedObjects != nullptr && target->FoggedObjects != &fogged
		&& target->FoggedObjects->Count == 2 && target->FoggedObjects->CapacityIncrement == 10);
	// The requests: the two fogged objects, then +0x2C, +0x30, +0x3C, +0xE0,
	// +0xE4, +0xF8 and +0x40 (+0xE8 is null).
	DynamicVectorClass<SwizzlePointerClass> const & requests = SwizzleManagerClass::Instance.Swizzles_Old;
	Check("load: nine requests", requests.Count == 9);
	Check("load: the fogged objects'", Request(0, 0x1110, &target->FoggedObjects->Items[0])
		&& Request(1, 0x2220, &target->FoggedObjects->Items[1]));
	Check("load: the pointers' in order", Request(2, 0x3330, &target->BridgeOwnerCell)
		&& Request(3, 0x4440, &target->unknown_30) && Request(4, 0x6660, &target->AttachedTag)
		&& Request(5, 0x8880, &target->Jumpjet) && Request(6, 0x9990, &target->FirstObject)
		&& Request(7, 0xAAA0, &target->RadSite) && Request(8, 0x7770, &target->Rubble));
	Check("load: the pointers held for the swizzle", target->BridgeOwnerCell == nullptr && target->Rubble == nullptr
		&& target->FoggedObjects->Items[0] == nullptr && target->AltObject == nullptr);
	DynamicVectorClass<SwizzlePointerClass> const & here = SwizzleManagerClass::Instance.Swizzles_New;
	Check("load: the cell's own address announced", here.Count == 1 && here.Items[0].Pointer == target
		&& here.Items[0].ID == static_cast<std::uintptr_t>(static_cast<unsigned>(Id(&source))));
	ClearSwizzles();

	// Overlays 0xB3 and 0xF2 become none; 0xB4 stays.
	for (int overlay : {0xB3, 0xF2, 0xB4}) {
		CellClass plain;
		plain.MapCoords = CellStruct{1, 2};
		plain.OverlayTypeIndex = overlay;
		plain.OverlayData = 9;
		ByteStream again;
		again.Bytes = Saved(plain);
		auto * const loaded = new CellClass;
		Slot(1, 2) = nullptr;
		Check("overlay " + std::to_string(overlay) + ": 0", loaded->Load(&again) == 0);
		bool const cleared = overlay != 0xB4;
		Check("overlay " + std::to_string(overlay), loaded->OverlayTypeIndex == (cleared ? -1 : overlay)
			&& loaded->OverlayData == (cleared ? 0 : 9) && Slot(1, 2) == loaded);
		Check("overlay " + std::to_string(overlay) + ": no list, nothing more read",
			loaded->FoggedObjects == nullptr && again.Position == again.Bytes.size());
		Slot(1, 2) = nullptr;
		delete loaded;
		ClearSwizzles();
	}
	Slot(5, 3) = nullptr;
	delete target;
}

void TestFailures()
{
	CellClass source;
	Fill(source);
	std::vector<unsigned char> const bytes = Saved(source);
	source.FoggedObjects = nullptr;
	source.PixelFX = nullptr; // an id, not a glint: the destructor deletes one (wave 19a)

	// The address read failing: its answer, the cell as it was.
	Failing first;
	first.Bytes = bytes;
	first.FailAt = 1;
	auto * const cell = new CellClass;
	Slot(5, 3) = nullptr;
	Check("address fails: its answer", static_cast<unsigned>(cell->Load(&first)) == 0x80030003u);
	Check("address fails: the cell untouched", cell->OverlayTypeIndex == -1 && Slot(5, 3) == nullptr);
	ClearSwizzles();

	// The count failing: its answer; the new list is there, empty, and the
	// map is not touched.
	Failing count;
	count.Bytes = bytes;
	count.FailAt = 3;
	Check("count fails: its answer", static_cast<unsigned>(cell->Load(&count)) == 0x80030003u);
	Check("count fails: an empty list, the map untouched", cell->FoggedObjects != nullptr
		&& cell->FoggedObjects->Count == 0 && Slot(5, 3) == nullptr && cell->OverlayTypeIndex == 0x21);
	ClearSwizzles();

	// The second id failing: 0, the first kept (not swizzled), the rest
	// skipped (the map untouched, PixelFX not cleared).
	Failing id;
	id.Bytes = bytes;
	id.FailAt = 5;
	Check("id fails: 0", cell->Load(&id) == 0);
	Check("id fails: the first id kept", cell->FoggedObjects != nullptr && cell->FoggedObjects->Count == 1
		&& Id(cell->FoggedObjects->Items[0]) == 0x1110);
	Check("id fails: the rest skipped", Slot(5, 3) == nullptr && Id(cell->PixelFX) == 0xBBB0
		&& Id(cell->Rubble) == 0x7770 && SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	ClearSwizzles();
	// The ids are not objects: cleared before the cell goes.
	cell->FoggedObjects->Clear();
	cell->PixelFX = nullptr;
	delete cell;
}

} // namespace

int main()
{
	TestImage();
	TestLoad();
	TestFailures();
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w18a_cellload: all passed\n");
	return 0;
}
