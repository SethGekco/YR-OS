// The terrain type's own slots, its foundation table and SideClass's Save
// and class id (wave 15a, rules agent). Expected values by hand from the
// pseudocode and the disassembly: the table's rows from 0x71D580's stores
// (0xB0EDC0 on, 0x28 bytes a row), the class ids from the four dwords
// each GetClassID stores, the floor height of a flat cell two levels up
// as 2 * 104 = 208 leptons (the w6l bullet type test's set-up).
// VERIFIES 0x71D580
// VERIFIES 0x71E360
// VERIFIES 0x71E260
// VERIFIES 0x71E1D0
// VERIFIES 0x71E240
// VERIFIES 0x71E340
// VERIFIES 0x71E140
// VERIFIES 0x71E350
// VERIFIES 0x71DEA0
// VERIFIES 0x71E0D0
// VERIFIES 0x71DDD0
// VERIFIES 0x71DE10
// VERIFIES 0x6A48A0
// VERIFIES 0x6A4740
#include "game/globals.h"
#include "runtime/fixes.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "w12a_typerules.h"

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

// A stream that keeps what is written and reads it back in order.
struct Tape : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t at) const
	{
		return Bytes[at] | Bytes[at + 1] << 8 | Bytes[at + 2] << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
};

bool Cell(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

bool SameId(ClassID const & id, unsigned data1, unsigned short data2, unsigned short data3,
	unsigned char const (&data4)[8])
{
	return id.Data1 == data1 && id.Data2 == data2 && id.Data3 == data3 && std::memcmp(id.Data4, data4, 8) == 0;
}

void TestFoundations()
{
	CellStruct const (&table)[23][10] = TerrainTypeClass::Foundations;
	Check("foundations: 1x1", Cell(table[0][0], 0, 0) && Cell(table[0][1], 0x7FFF, 0x7FFF));
	Check("foundations: 2x1 and 1x2", Cell(table[1][1], 1, 0) && Cell(table[1][2], 0x7FFF, 0x7FFF)
		&& Cell(table[2][1], 0, 1) && Cell(table[2][2], 0x7FFF, 0x7FFF));
	Check("foundations: 2x2", Cell(table[3][3], 1, 1) && Cell(table[3][4], 0x7FFF, 0x7FFF) && Cell(table[3][5], 0, 0));
	Check("foundations: 2x3 and 3x2", Cell(table[4][5], 1, 2) && Cell(table[4][6], 0x7FFF, 0x7FFF)
		&& Cell(table[5][2], 2, 0) && Cell(table[5][5], 2, 1) && Cell(table[5][6], 0x7FFF, 0x7FFF));
	Check("foundations: 3x3 fills its row", Cell(table[6][8], 2, 2) && Cell(table[6][9], 0x7FFF, 0x7FFF));
	Check("foundations: 4x2", Cell(table[7][3], 3, 0) && Cell(table[7][7], 3, 1) && Cell(table[7][8], 0x7FFF, 0x7FFF)
		&& Cell(table[7][9], 0, 0));
	bool empty = true;
	for (int row = 8; row < 22; ++row) {
		for (int i = 0; i < 10; ++i) {
			empty = empty && Cell(table[row][i], 0, 0);
		}
	}
	Check("foundations: the other fourteen are zero", empty);
	if constexpr (Fixes::Enabled) {
		Check("foundations: the added end row (FIX FoundationTableEnd)", Cell(table[22][0], 0x7FFF, 0x7FFF));
	} else {
		Check("foundations: no end after the table", Cell(table[22][0], 0, 0));
	}
}

void TestSlots()
{
	TerrainTypeClass type;
	ClassID id{};
	unsigned char const terrainTail[8] = {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5};
	Check("terrain class id: E_POINTER", type.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("terrain class id", type.GetClassID(&id) == 0 && SameId(id, 0x5AF2CE7Bu, 0x0634, 0x11D2, terrainTail));
	Check("terrain size: 700", type.Size() == 700);
	type.ArrayIndex = 17;
	AbstractClass const & abstract = type;
	Check("terrain array index", abstract.GetArrayIndex() == 17);

	// The CRC: AbstractTypeClass's part and the eight fields, nothing of
	// ObjectTypeClass's (Strength and Armor do not count).
	type.WaterBound = true;
	type.Foundation = 3;
	type.IsAnimated = true;
	type.AnimationRate = 6;
	type.AnimationProbability = 0.25f;
	CRCEngine expected;
	type.AbstractTypeClass::ComputeCRC(expected);
	expected(17);
	expected(true);
	expected(false);
	expected(false);
	expected(3);
	expected(true);
	expected(6);
	expected(0.25f);
	CRCEngine got;
	type.ComputeCRC(got);
	Check("terrain crc: the fields", got() == expected());
	type.Strength = 999;
	type.Armor = 3;
	CRCEngine again;
	type.ComputeCRC(again);
	Check("terrain crc: ObjectTypeClass's fields do not count", again() == expected());
	type.SpawnsTiberium = true;
	CRCEngine changed;
	type.ComputeCRC(changed);
	Check("terrain crc: SpawnsTiberium counts", changed() != expected());

	// Slot 27 with no cells: InvalidCell, a flat cell two levels up.
	int const savedHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;
	CellClass ** const savedItems = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	MapClass::InvalidCell.Level = 2;
	MapClass::InvalidCell.SlopeIndex = 0;
	ObjectTypeClass const & slots = type;
	CoordStruct source{300, 700, 500};
	CoordStruct dest{1, 2, 3};
	Check("terrain slot 27: the answer is the destination", slots.vt_entry_6C(&dest, &source) == &dest);
	Check("terrain slot 27: above the floor is left alone", dest.X == 300 && dest.Y == 700 && dest.Z == 500);
	source.Z = 208;
	slots.vt_entry_6C(&dest, &source);
	Check("terrain slot 27: on the floor stays", dest.Z == 208);
	source.Z = -50;
	slots.vt_entry_6C(&dest, &source);
	Check("terrain slot 27: below the floor is the floor", dest.X == 300 && dest.Y == 700 && dest.Z == 208);
	MapClass::InvalidCell.Level = 0;
	MapClass::Instance.Cells.Items = savedItems;
	MapClass::Instance.Cells.Capacity = savedCapacity;
	Unsorted::LevelHeight = savedHeight;

	// Slots 32 and 35 make terrain objects; TerrainClass is abstract here
	// (GameNew answers null, the allocation failure), so they make none.
	ObjectTypeClass & maker = type;
	CellStruct where{3, 4};
	Check("terrain slot 32: nothing made while TerrainClass is abstract",
		GameNewWorks<TerrainClass> || !maker.SpawnAtMapCoords(&where, nullptr));
	Check("terrain slot 35: nothing made while TerrainClass is abstract",
		GameNewWorks<TerrainClass> || maker.CreateObject(nullptr) == nullptr);
}

void TestDestructor()
{
	int const before = TerrainTypeClass::Array.Count;
	TerrainTypeClass * const type = new TerrainTypeClass("W15RGONE");
	Check("terrain destructor: listed", TerrainTypeClass::Array.Count == before + 1);
	if constexpr (Fixes::Enabled) {
		type->Image = reinterpret_cast<SHPStruct *>(0x1234); // FIX TerrainImageNotFreed: forgotten, not freed
	} else {
		type->Image = static_cast<SHPStruct *>(::operator new(16)); // freed
	}
	delete type;
	Check("terrain destructor: the type leaves Array", TerrainTypeClass::Array.Count == before
		&& TerrainTypeClass::Array.FindItemIndex(type) == -1);
}

void TestLoadFromINI()
{
	TerrainTypeClass * const type = TerrainTypeClass::FindOrAllocate("W15RVEINT");
	if (type == nullptr) {
		Check("terrain ini: made", false);
		return;
	}
	// A theater type's shape is the theater's (ObjectTypeClass's part asks
	// the scenario for it).
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	scenario.Theater = 0;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance->TreeStrength = 77;
	CCINIClass::INI_Art.WriteString("W15RVEINT", "Foundation", "2x2");
	CCINIClass::INI_Art.WriteString("W15RVEINT", "Theater", "yes");
	CCINIClass ini;
	ini.WriteString("W15RVEINT", "IsVeinhole", "yes");
	ini.WriteString("W15RVEINT", "SpawnsTiberium", "true");
	ini.WriteString("W15RVEINT", "RadarColor", "10,20,30");
	ini.WriteString("W15RVEINT", "IsAnimated", "yes");
	ini.WriteString("W15RVEINT", "AnimationRate", "4");
	ini.WriteString("W15RVEINT", "AnimationProbability", "0.1");
	ini.WriteString("W15RVEINT", "TemperateOccupationBits", "3");
	Check("terrain ini: true", type->LoadFromINI(&ini));
	Check("terrain ini: Strength -1 is the rules' TreeStrength", type->Strength == 77);
	Check("terrain ini: a veinhole is no logic and a legal target", type->IsVeinhole && !type->IsLogic
		&& type->LegalTarget);
	Check("terrain ini: bools", type->SpawnsTiberium && !type->WaterBound && !type->IsFlammable && type->IsAnimated);
	Check("terrain ini: the foundation from the art", type->Foundation == 3
		&& type->FoundationData == TerrainTypeClass::Foundations[3]);
	Check("terrain ini: radar colour", type->RadarColor.R == 10 && type->RadarColor.G == 20 && type->RadarColor.B == 30);
	// 0.1 is scanned as the float 0.1f and comes back as it.
	Check("terrain ini: numbers", type->AnimationRate == 4 && type->AnimationProbability == 0.1f
		&& type->TemperateOccupationBits == 3 && type->SnowOccupationBits == 7);

	// No section: ObjectTypeClass's answer, false.
	CCINIClass empty;
	TerrainTypeClass * const bare = TerrainTypeClass::FindOrAllocate("W15RBARET");
	Check("terrain ini: no section, false", bare != nullptr && !bare->LoadFromINI(&empty) && bare->Strength == -1);

	// Not a theater type: "<ImageFile>.SHP" is fetched; there is no such
	// file here, so MixFileClass::Retrieve answers null, there is no image
	// to take a colour from, and RadarColor without a key is kept.
	TerrainTypeClass * const plain = TerrainTypeClass::FindOrAllocate("W15RPLAINT");
	CCINIClass section;
	section.WriteString("W15RPLAINT", "WaterBound", "yes");
	if (plain != nullptr) {
		plain->RadarColor = ColorStruct{5, 6, 7};
		Check("terrain ini: plain, true", plain->LoadFromINI(&section));
		Check("terrain ini: no file, no shape", plain->Image == nullptr && plain->WaterBound && plain->Foundation == 0
			&& plain->FoundationData == TerrainTypeClass::Foundations[0]);
		Check("terrain ini: the colour kept", plain->RadarColor.R == 5 && plain->RadarColor.G == 6
			&& plain->RadarColor.B == 7);
	}
	RulesClass::Instance->TreeStrength = 25;
	ScenarioClass::Instance = savedScenario;
}

void TestSaveLoad()
{
	TerrainTypeClass type("W15RSAVET");
	type.Foundation = 6;
	type.AnimationRate = 9;
	type.AnimationProbability = 0.5f;
	type.SnowOccupationBits = 5;
	type.IsFlammable = true;
	type.RadarColor = ColorStruct{1, 2, 3};
	Tape tape;
	Check("terrain save: 0", type.Save(&tape, 0) == 0);
	// The address, then Size() bytes of image.
	Check("terrain save: 4 + 700 bytes", tape.Bytes.size() == 4 + 0x2BC);
	Check("terrain save: the fields in the image", tape.Bytes.size() == 4 + 0x2BC && tape.Word(4 + 0x298) == 6
		&& tape.Word(4 + 0x2A0) == 9 && tape.Bytes[4 + 0x2B2] == 1 && tape.Bytes[4 + 0x29E] == 3);

	TerrainTypeClass loaded;
	int const swizzlesNew = SwizzleManagerClass::Instance.Swizzles_New.Count;
	Check("terrain load: 0", loaded.Load(&tape) == 0);
	Check("terrain load: the fields back", loaded.Foundation == 6 && loaded.AnimationRate == 9
		&& loaded.AnimationProbability == 0.5f && loaded.SnowOccupationBits == 5 && loaded.IsFlammable
		&& loaded.RadarColor.B == 3);
	Check("terrain load: the foundation's entry", loaded.FoundationData == TerrainTypeClass::Foundations[6]);
	(void)swizzlesNew;
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
}

void TestSide()
{
	SideClass side;
	side.HouseTypes.AddItem(4);
	side.HouseTypes.AddItem(0);
	side.HouseTypes.AddItem(9);
	Tape tape;
	Check("side save: 0", side.Save(&tape, 0) == 0);
	std::size_t const at = 4 + 0xB4;
	Check("side save: the count and the indices after the image", tape.Bytes.size() == at + 16 && tape.Word(at) == 3
		&& tape.Word(at + 4) == 4 && tape.Word(at + 8) == 0 && tape.Word(at + 12) == 9);
	SideClass loaded;
	Check("side save: loads back", loaded.Load(&tape) == 0 && loaded.HouseTypes.Count == 3
		&& loaded.HouseTypes.Items[2] == 9);
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();

	SideClass none;
	Tape empty;
	Check("side save: no house types, a zero count", none.Save(&empty, 1) == 0 && empty.Bytes.size() == at + 4
		&& empty.Word(at) == 0);

	ClassID id{};
	unsigned char const sideTail[8] = {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5};
	Check("side class id: E_POINTER", side.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("side class id", side.GetClassID(&id) == 0 && SameId(id, 0xC53DD372u, 0x151E, 0x11D2, sideTail));
}

} // namespace

int main()
{
	RulesToTheEnd(); // the terrain types die announcing themselves to the rules (0x71E360)
	TestFoundations();
	TestSlots();
	TestDestructor();
	TestLoadFromINI();
	TestSaveLoad();
	TestSide();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
