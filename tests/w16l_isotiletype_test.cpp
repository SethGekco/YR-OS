// IsometricTileTypeClass's COM, saving, CRC and pointer slots and its
// footprint (wave 16b). Expected values by hand from the disassembly; the
// CRC is checked against the same engine fed the fields the asm names, in
// its order.
// VERIFIES 0x549D90
// VERIFIES 0x549C80
// VERIFIES 0x549D70
// VERIFIES 0x549DD0
// VERIFIES 0x549B70
// VERIFIES 0x549B50
// VERIFIES 0x544D30
// VERIFIES 0x54A140
// VERIFIES 0x54A150
// VERIFIES 0x54A160
// VERIFIES 0x543AB0
// VERIFIES 0x543AA0
// VERIFIES 0x543A90
// VERIFIES 0x543990
// VERIFIES 0x5439F0
#include "w12a_typerules.h"
#include "w15u_memstorage.h"

#include "abstracttype/abstracttypeclass.h"
#include "animtype/animtypeclass.h"
#include "core/basicstructures.h"
#include "isotile/isometrictileclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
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

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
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

// A stream whose every read and write fails.
struct Failing : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(0x80030003u); }
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long, unsigned long *) override { return static_cast<long>(0x80004005u); }
};

void TestSmallSlots()
{
	IsometricTileTypeClass tile;
	tile.ArrayIndex = 41;
	Check("WhatAmI: 18", tile.WhatAmI() == AbstractType::IsotileType && static_cast<int>(tile.WhatAmI()) == 18);
	Check("Size: 0x30C", tile.Size() == 0x30C);
	Check("GetArrayIndex: +0x294", tile.GetArrayIndex() == 41);

	ClassID id{};
	Check("GetClassID: null", tile.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("GetClassID: 0", tile.GetClassID(&id) == 0);
	unsigned char const expected[16] = {0x7A, 0xCE, 0xF2, 0x5A, 0x34, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08,
		0x05, 0x5B, 0xB5};
	Check("GetClassID: the bytes at 0x7E95F0", std::memcmp(&id, expected, 16) == 0);

	CoordStruct source{1, -2, 3};
	CoordStruct dest{};
	Check("vt_entry_6C: the copy", tile.vt_entry_6C(&dest, &source) == &dest && dest.X == 1 && dest.Y == -2
		&& dest.Z == 3);
}

void TestPointerExpired()
{
	IsometricTileTypeClass tile;
	IsometricTileTypeClass other;
	AnimTypeClass * const anims[3] = {Fake<AnimTypeClass>(0x1000), Fake<AnimTypeClass>(0x2000),
		Fake<AnimTypeClass>(0x3000)};
	for (AnimTypeClass * anim : anims) {
		AnimTypeClass::Array.AddItem(anim);
	}
	tile.NextVariant = &other;
	tile.TileAnimIndex = 1;
	tile.PointerExpired(anims[0], true);
	Check("PointerExpired: another anim type", tile.TileAnimIndex == 1 && tile.NextVariant == &other);
	tile.PointerExpired(anims[1], false);
	Check("PointerExpired: the tile's anim type", tile.TileAnimIndex == -1 && tile.NextVariant == &other);
	tile.PointerExpired(&other, true);
	Check("PointerExpired: the next variant", tile.NextVariant == nullptr && tile.TileAnimIndex == -1);
	// -1 is not looked up.
	tile.PointerExpired(nullptr, true);
	Check("PointerExpired: null against none", tile.NextVariant == nullptr && tile.TileAnimIndex == -1);
	AnimTypeClass::Array.Clear();
}

void TestCrc()
{
	IsometricTileTypeClass variant;
	variant.UniqueID = 777;
	IsometricTileTypeClass tile;
	tile.UniqueID = 5;
	tile.ArrayIndex = 9;
	tile.MarbleMadnessTile = 10;
	tile.NonMarbleMadnessTile = 11;
	tile.unknown_2A0 = 12;
	tile.CellColors.AddItem(nullptr);
	tile.CellColors.AddItem(nullptr);
	tile.NextVariant = &variant;
	tile.ToSnowTheater = 13;
	tile.ToTemperateTheater = 14;
	tile.TileAnimIndex = 15;
	tile.TileOffset = Point2D{16, 17};
	tile.TileAttachesTo = 18;
	tile.TileZAdjust = 19;
	tile.unknown_2DC = 20;
	tile.Morphable = true;
	tile.ShadowCaster = false;
	tile.CellsAcross = 21;
	tile.CellsDown = 22;
	tile.unknown_2EC = 23;
	tile.VariantCount = 24;

	CRCEngine expected;
	tile.AbstractTypeClass::ComputeCRC(expected);
	int const words1[5] = {9, 10, 11, 12, 2};
	for (int word : words1) {
		expected(word);
	}
	expected(777);
	int const words2[5] = {13, 14, 18, 19, 20};
	for (int word : words2) {
		expected(word);
	}
	expected(true);
	expected(false);
	int const words3[4] = {21, 22, 23, 24};
	for (int word : words3) {
		expected(word);
	}
	CRCEngine got;
	tile.ComputeCRC(got);
	Check("ComputeCRC: the fields in the asm's order", got() == expected());

	// TileAnimIndex and TileOffset are not counted; unknown_2EC is.
	CRCEngine moved;
	tile.TileAnimIndex = 99;
	tile.TileOffset = Point2D{-1, -1};
	tile.ComputeCRC(moved);
	Check("ComputeCRC: the anim and its offset not counted", moved() == expected());
	CRCEngine changed;
	tile.unknown_2EC = 0;
	tile.ComputeCRC(changed);
	Check("ComputeCRC: +0x2EC counted", changed() != expected());

	// Without a next variant nothing stands in for its id.
	tile.unknown_2EC = 23;
	tile.NextVariant = nullptr;
	CRCEngine none;
	tile.AbstractTypeClass::ComputeCRC(none);
	for (int word : words1) {
		none(word);
	}
	for (int word : words2) {
		none(word);
	}
	none(true);
	none(false);
	for (int word : words3) {
		none(word);
	}
	CRCEngine gotNone;
	tile.ComputeCRC(gotNone);
	Check("ComputeCRC: no next variant", gotNone() == none());
	tile.CellColors.Clear();
}

// A tile file in memory: the header, then one pointer per cell.
struct TileBlock
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[130];
};

void TestFoundation()
{
	static IsoTileCellImage cell;
	static TileBlock block;
	block.Header.CellsAcross = 3;
	block.Header.CellsDown = 2;
	for (IsoTileCellImage *& slot : block.Cells) {
		slot = nullptr;
	}
	block.Cells[0] = &cell;
	block.Cells[2] = &cell;
	block.Cells[4] = &cell;
	block.Cells[5] = &cell;

	IsometricTileTypeClass tile;
	tile.CellsAcross = 3;
	tile.CellsDown = 2;
	// Without a file the executable reads through the null image (a
	// fault): FIX IsoTileFoundationBound only.
	if constexpr (Fixes::Enabled) {
		Check("GetFoundationData: without a file, the end mark (fix)",
			tile.GetFoundationData(false)[0] == CellStruct(0x7FFF, 0x7FFF));
	}

	tile.Image = reinterpret_cast<SHPStruct *>(&block);
	CellStruct const * const cells = tile.GetFoundationData(true);
	Check("GetFoundationData: the cells with pictures", cells[0] == CellStruct(0, 0) && cells[1] == CellStruct(2, 0)
		&& cells[2] == CellStruct(1, 1) && cells[3] == CellStruct(2, 1) && cells[4] == CellStruct(0x7FFF, 0x7FFF));
	// The type's counts rule, not the file's.
	tile.CellsAcross = 2;
	tile.CellsDown = 2;
	CellStruct const * const two = tile.GetFoundationData(false);
	Check("GetFoundationData: the type's counts", two[0] == CellStruct(0, 0) && two[1] == CellStruct(0, 1)
		&& two[2] == CellStruct(0x7FFF, 0x7FFF) && two == cells);
	// The executable writes on past the static's 120 places for more
	// cells: FIX IsoTileFoundationBound keeps 119 cells and the mark.
	if constexpr (Fixes::Enabled) {
		for (IsoTileCellImage *& slot : block.Cells) {
			slot = &cell;
		}
		tile.CellsAcross = 125;
		tile.CellsDown = 1;
		CellStruct const * const many = tile.GetFoundationData(false);
		Check("GetFoundationData: 119 cells at most (fix)", many[118] == CellStruct(118, 0)
			&& many[119] == CellStruct(0x7FFF, 0x7FFF));
	}
	tile.Image = nullptr;
}

void TestSaveLoad()
{
	IsometricTileTypeClass variant;
	IsometricTileTypeClass tile;
	tile.UniqueID = 321;
	tile.ArrayIndex = 7;
	tile.MarbleMadnessTile = 8;
	tile.NonMarbleMadnessTile = 9;
	tile.unknown_2A0 = 10;
	tile.NextVariant = &variant;
	tile.ToSnowTheater = 11;
	tile.ToTemperateTheater = 12;
	tile.TileAnimIndex = 13;
	tile.TileOffset = Point2D{14, -15};
	tile.TileAttachesTo = 16;
	tile.TileZAdjust = 17;
	tile.unknown_2DC = 18;
	tile.Morphable = true;
	tile.ShadowCaster = true;
	tile.AllowToPlace = true;
	tile.RequiredByRMG = false;
	tile.CellsAcross = 19;
	tile.CellsDown = 20;
	tile.unknown_2EC = 21;
	tile.VariantCount = 22;
	tile.DemandLoad = true;
	std::strcpy(tile.FileName, "clear01.tem");
	tile.AllowBurrowing = true;
	tile.AllowTiberium = true;
	tile.unknown_308 = 23;
	tile.CellColors.AddItem(nullptr);
	tile.Dirty = true;

	Tape tape;
	W15uStorage::MemoryStream * out = tape.Open();
	Check("tile save: 0", tile.Save(out, 1) == 0 && !tile.Dirty);
	out->Release();
	Check("tile save: the id and the image", tape.Bytes.size() == 4 + 0x30C && tape.Word(4 + 0x294) == 7
		&& tape.Word(4 + 0x298) == 8 && tape.Word(4 + 0x2A0) == 10 && tape.Word(4 + 0x2A4) == 0
		&& tape.Word(4 + 0x2AC) == 10 && tape.Bytes[4 + 0x2B0] == 1 && tape.Bytes[4 + 0x2B1] == 1
		&& tape.Word(4 + 0x2B4) == 1 && tape.Word(4 + 0x2B8) == 10 && tape.Word(4 + 0x2C8) == 13
		&& tape.Word(4 + 0x2D0) == static_cast<unsigned>(-15) && tape.Bytes[4 + 0x2E0] == 1
		&& tape.Bytes[4 + 0x2E2] == 1 && tape.Bytes[4 + 0x2E3] == 0 && tape.Word(4 + 0x2F0) == 22
		&& tape.Bytes[4 + 0x2F4] == 1 && std::memcmp(&tape.Bytes[4 + 0x2F5], "clear01.tem", 12) == 0
		&& tape.Bytes[4 + 0x305] == 1 && tape.Bytes[4 + 0x306] == 1 && tape.Bytes[4 + 0x307] == 0
		&& tape.Word(4 + 0x308) == 23);
	unsigned const variantId = tape.Word(4 + 0x2BC);
	Check("tile save: the next variant as an id", variantId != 0);

	// The converts' places are nulled, the count kept.
	LightConvertClass::Array.AddItem(nullptr);
	LightConvertClass::Array.AddItem(nullptr);
	int const swizzles = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	IsometricTileTypeClass loaded;
	loaded.CellColors.AddItem(nullptr); // dropped by the loading constructor
	unsigned short ** const dropped = loaded.CellColors.Items;
	W15uStorage::MemoryStream * in = tape.Open();
	Check("tile load: 0", loaded.Load(in) == 0);
	in->Release();
	Check("tile load: the fields back", loaded.UniqueID == 321 && loaded.ArrayIndex == 7
		&& loaded.MarbleMadnessTile == 8 && loaded.NonMarbleMadnessTile == 9 && loaded.unknown_2A0 == 10
		&& loaded.ToSnowTheater == 11 && loaded.ToTemperateTheater == 12 && loaded.TileAnimIndex == 13
		&& loaded.TileOffset.X == 14 && loaded.TileOffset.Y == -15 && loaded.TileAttachesTo == 16
		&& loaded.TileZAdjust == 17 && loaded.unknown_2DC == 18 && loaded.Morphable && loaded.ShadowCaster
		&& loaded.AllowToPlace && !loaded.RequiredByRMG && loaded.CellsAcross == 19 && loaded.CellsDown == 20
		&& loaded.unknown_2EC == 21 && loaded.VariantCount == 22 && loaded.DemandLoad
		&& std::strcmp(loaded.FileName, "clear01.tem") == 0 && loaded.AllowBurrowing && loaded.AllowTiberium
		&& loaded.unknown_308 == 23);
	Check("tile load: the colour list made anew", loaded.CellColors.Count == 0 && loaded.CellColors.Items == nullptr
		&& loaded.CellColors.Capacity == 0 && loaded.CellColors.IsInitialized && !loaded.CellColors.IsAllocated
		&& loaded.CellColors.CapacityIncrement == 10 && loaded.Image == nullptr);
	auto const & requests = SwizzleManagerClass::Instance.Swizzles_Old;
	Check("tile load: the next variant asked for", requests.Count == swizzles + 1
		&& static_cast<unsigned>(requests.Items[swizzles].ID) == variantId);
	Check("tile load: the converts' places", LightConvertClass::Array.Count == 2
		&& LightConvertClass::Array.Items[0] == nullptr && LightConvertClass::Array.Items[1] == nullptr);
	::operator delete(dropped); // the block the loading constructor dropped

	Failing failing;
	Check("tile save: a failed write answers its HRESULT", tile.Save(&failing, 0) == static_cast<long>(0x80004005u));
	IsometricTileTypeClass unread;
	unread.CellColors.AddItem(nullptr);
	Check("tile load: a failed read answers its HRESULT, nothing made anew",
		unread.Load(&failing) == static_cast<long>(0x80030003u) && unread.CellColors.Count == 1);
	unread.CellColors.Clear();
	tile.CellColors.Clear();
	tile.NextVariant = nullptr; // the destructor deletes its variant (real since wave 20a)
	LightConvertClass::Array.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

// The placed tile: its slots and a round trip.
void TestTile()
{
	IsometricTileTypeClass type;
	IsometricTileClass tile;
	tile.Type = &type;
	tile.UniqueID = 4321;
	tile.Health = 77;
	Check("tile WhatAmI: 17", static_cast<int>(tile.WhatAmI()) == 17 && tile.WhatAmI() == AbstractType::Isotile);
	Check("tile Size: 0xB0", tile.Size() == 0xB0);
	ClassID id{};
	Check("tile GetClassID: null", tile.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	unsigned char const expected[16] = {0xC0, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24,
		0xDD, 0xAF, 0xD1};
	Check("tile GetClassID: the bytes", tile.GetClassID(&id) == 0 && std::memcmp(&id, expected, 16) == 0);

	tile.Dirty = true;
	Tape tape;
	W15uStorage::MemoryStream * out = tape.Open();
	Check("tile object save: 0", tile.Save(out, 1) == 0 && !tile.Dirty);
	out->Release();
	unsigned const typeId = tape.Word(4 + 0xAC);
	Check("tile object save: the id and the image", tape.Bytes.size() == 4 + 0xB0 && tape.Word(4 + 0x10) == 4321
		&& tape.Word(4 + 0x6C) == 77 && typeId != 0
		&& typeId == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&type)));
	auto const & requests = SwizzleManagerClass::Instance.Swizzles_Old;
	int const before = requests.Count;
	IsometricTileClass loaded;
	W15uStorage::MemoryStream * in = tape.Open();
	Check("tile object load: 0", loaded.Load(in) == 0);
	in->Release();
	bool asked = false;
	for (int i = before; i < requests.Count; ++i) {
		asked = asked || static_cast<unsigned>(requests.Items[i].ID) == typeId;
	}
	Check("tile object load: the fields back, the type asked for", loaded.UniqueID == 4321 && loaded.Health == 77
		&& asked && loaded.Type == nullptr); // the manager clears the pointer until it is processed
	Failing failing;
	Check("tile object save: a failed write", tile.Save(&failing, 0) == static_cast<long>(0x80004005u));
	int const count = requests.Count;
	IsometricTileClass unread;
	Check("tile object load: a failed read, nothing asked for",
		unread.Load(&failing) == static_cast<long>(0x80030003u) && requests.Count == count);
	loaded.Type = nullptr;
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // type destructors announce themselves (wave 20a)
	TestSmallSlots();
	TestPointerExpired();
	TestCrc();
	TestFoundation();
	TestSaveLoad();
	TestTile();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w16l_isotiletype_test: all passed\n");
	return 0;
}
