// Wave 26 batch w26a03 (lower range): the INI writers and readers no
// caller reaches (leptons, degrees, cells, percentages, hex, the name
// tables, the country, building, sound, target and country-index lists),
// the CC INI's pipe writer and digest steps, the VWIN32 open, the building
// type's animation frame, the cell's bridge head and gate, and the
// building's map-middle cell, radar recount, laser fence frame, cloak
// generator switches, cash production timer and base spacing. Expected
// values by hand from the pseudocode and the disassembly (the strings from
// the executable's data: "," at 0x817F70, "%d" at 0x817F6C, "%d,%d" at
// 0x81C000, "<none>" at 0x817474, the name tables at 0x81B958 .. 0x81BAC8,
// 0x7E5210 and 0x7E523C).
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cddrive/cdtrayshim.h"
#include "cddrive/cdvolumelock.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "runtime/pipe.h"
#include "runtime/vectorclass.h"
#include "side/sideclass.h"
#include "target/targetclass.h"
#include "target/targetindex.h"
#include "unittype/unittypeclass.h"
#include "fakes.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[600];
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

// VERIFIES 0x474660
// VERIFIES 0x474690
// VERIFIES 0x4746E0
// VERIFIES 0x474740
// VERIFIES 0x4747C0
// VERIFIES 0x474870
// VERIFIES 0x474A50
// VERIFIES 0x474A70
void TestNumbers()
{
	CCINIClass ini;
	ini.WriteLeptons("S", "L", 384);
	Check("leptons: 384 is 1.5 cells", ini.ReadDouble("S", "L", 0.0) == 1.5);

	ini.WriteFacingDegrees("S", "F", 64);
	Check("degrees: 64 is 90", Value(ini, "S", "F") == "90");
	ini.WriteFacingDegrees("S", "F", -1);
	Check("degrees: -1 is -1 (toward zero)", Value(ini, "S", "F") == "-1");
	ini.WriteString("S", "D", "90");
	Check("degrees read: 90 is 64", ini.ReadFacingDegrees("S", "D", 7) == 64);
	ini.WriteString("S", "D", "-1");
	Check("degrees read: -1 is 0 (toward zero)", ini.ReadFacingDegrees("S", "D", 7) == 0);
	Check("degrees read: missing gives the default", ini.ReadFacingDegrees("S", "None", 7) == 7);

	ini.WriteString("S", "C", "12,-34");
	CellStruct const fallback{5, 6};
	CellStruct cell{0, 0};
	Check("cell read: answers result", ini.ReadCell(&cell, "S", "C", &fallback) == &cell);
	Check("cell read: both numbers", cell.X == 12 && cell.Y == -34);
	ini.ReadCell(&cell, "S", "None", &fallback);
	Check("cell read: the default", cell.X == 5 && cell.Y == 6);
	CellStruct const written{-3, 7};
	Check("cell write: answer", ini.WriteCell("S", "W", &written));
	Check("cell write: text", Value(ini, "S", "W") == "-3,7");

	ini.WritePercent256("S", "P", 128);
	Check("percent: 128 is 50", Value(ini, "S", "P") == "50");
	ini.WritePercent256("S", "P", -3);
	Check("percent: -3 is -1 (toward zero)", Value(ini, "S", "P") == "-1");

	Check("hex write: answer", ini.WriteHexValue("S", "H", 0x1F));
	int hex = 0;
	Check("hex read: answers result", ini.ReadHexInto(&hex, "S", "H", 5) == &hex);
	Check("hex read: the value written", hex == 0x1F);
	ini.ReadHexInto(&hex, "S", "None", 5);
	Check("hex read: the default", hex == 5);
}

// VERIFIES 0x474910
// VERIFIES 0x4749B0
// VERIFIES 0x474E10
// VERIFIES 0x474EB0
// VERIFIES 0x475440
// VERIFIES 0x475A40
void TestTables()
{
	CCINIClass ini;
	Check("pip: 0 writes nothing", !ini.WritePip("S", "Pip", 0) && Value(ini, "S", "Pip").empty());
	ini.WritePip("S", "Pip", 1);
	if constexpr (Fixes::Enabled) {
		Check("pip (fix): 1 is green", Value(ini, "S", "Pip") == "green");
	} else {
		Check("pip: 1 indexes the table (yellow)", Value(ini, "S", "Pip") == "yellow");
		ini.WritePip("S", "Pip", 11);
		Check("pip: 11 is the first pip scale name", Value(ini, "S", "Pip") == "Ammo");
	}
	Check("pip scale: 0 writes nothing", !ini.WritePipScale("S", "Scale", 0));
	ini.WritePipScale("S", "Scale", 1);
	if constexpr (Fixes::Enabled) {
		Check("pip scale (fix): 1 is Ammo", Value(ini, "S", "Scale") == "Ammo");
	} else {
		Check("pip scale: 1 indexes the table (Tiberium)", Value(ini, "S", "Scale") == "Tiberium");
		ini.WritePipScale("S", "Scale", 5);
		Check("pip scale: 5 is the first foundation name", Value(ini, "S", "Scale") == "1x1");
	}
	Check("foundation: -1 writes nothing", !ini.WriteFoundation("S", "Foundation", -1));
	ini.WriteFoundation("S", "Foundation", 3);
	Check("foundation: 3 is 2x2", Value(ini, "S", "Foundation") == "2x2");
	ini.WriteFoundation("S", "Foundation", 21);
	Check("foundation: 21 is 0x0", Value(ini, "S", "Foundation") == "0x0");
	Check("movement zone: -1 writes nothing", !ini.WriteMovementZone("S", "Zone", -1));
	ini.WriteMovementZone("S", "Zone", 12);
	Check("movement zone: 12 is CrusherAll", Value(ini, "S", "Zone") == "CrusherAll");
	ini.WriteMovementZone("S", "Zone", 0);
	Check("movement zone: 0 is Normal", Value(ini, "S", "Zone") == "Normal");

	ini.WriteArmorType("S", "Armor", 2);
	Check("armor: 2 is plate", Value(ini, "S", "Armor") == "plate");
	ini.WriteArmorType("S", "Armor", 10);
	Check("armor: 10 is special_2", Value(ini, "S", "Armor") == "special_2");
	if constexpr (!Fixes::Enabled) {
		ini.WriteArmorType("S", "Armor", 11);
		Check("armor: 11 is the first powerup name", Value(ini, "S", "Armor") == "Money");
	}
	ini.WritePowerup("S", "Crate", 0);
	Check("powerup: 0 is Money", Value(ini, "S", "Crate") == "Money");
	ini.WritePowerup("S", "Crate", 18);
	Check("powerup: 18 is Pod", Value(ini, "S", "Crate") == "Pod");
}

// VERIFIES 0x475150
// VERIFIES 0x476A20
// VERIFIES 0x4757A0
void TestCountriesAndSides()
{
	CCINIClass ini;
	static HouseTypeClass first("W26AA");
	static HouseTypeClass second("W26AB");
	first.ArrayIndex = 3;
	second.ArrayIndex = 0x25; // masked to 5
	HouseTypeClass * items[2] = {&first, &second};
	HouseTypeClass ** const oldItems = HouseTypeClass::ArrayItems;
	int const oldCount = HouseTypeClass::ArrayCount;
	HouseTypeClass::ArrayItems = items;
	HouseTypeClass::ArrayCount = 2;

	Check("countries: both", ini.WriteHouseTypesList("S", "Countries", (1u << 3) | (1u << 5))
		&& Value(ini, "S", "Countries") == "W26AA,W26AB");
	ini.WriteHouseTypesList("S", "Countries", 1u << 5);
	Check("countries: one", Value(ini, "S", "Countries") == "W26AB");
	Check("countries: no bit matches, nothing written (true)",
		ini.WriteHouseTypesList("S", "None", 1u << 7) && Value(ini, "S", "None").empty());
	Check("countries: none (true)", ini.WriteHouseTypesList("S", "None", 0) && Value(ini, "S", "None").empty());

	DynamicVectorClass<int> list;
	list.AddItem(1);
	list.AddItem(0);
	list.AddItem(1);
	ini.WriteHouseTypeList("S", "Indices", list);
	Check("country list: by index", Value(ini, "S", "Indices") == "W26AB,W26AA,W26AB");

	HouseTypeClass::ArrayItems = oldItems;
	HouseTypeClass::ArrayCount = oldCount;

	SideClass * const side = new SideClass("W26ASIDE");
	int const index = SideClass::Array.FindItemIndex(side);
	ini.WriteSide("S", "Side", index);
	Check("side: its ID", Value(ini, "S", "Side") == "W26ASIDE");
	ini.WriteSide("S", "Side", -1);
	Check("side: -1 is <none>", Value(ini, "S", "Side") == "<none>");
}

// VERIFIES 0x475A60
// VERIFIES 0x475B70
// VERIFIES 0x475C70
void TestBuildingsAndSounds()
{
	CCINIClass ini;
	static BuildingTypeClass types[2];
	std::strcpy(types[0].ID, "W26AB0");
	std::strcpy(types[1].ID, "W26AB1");
	BuildingTypeClass * items[2] = {&types[0], &types[1]};
	BuildingTypeClass ** const oldItems = BuildingTypeClass::ArrayItems;
	int const oldCount = BuildingTypeClass::ArrayCount;
	BuildingTypeClass::ArrayItems = items;
	BuildingTypeClass::ArrayCount = 2;

	ini.WriteString("S", "B", "power,W26AB1,Radar,nothing");
	Check("buildings read: special and type bits",
		ini.ReadBuildingsList("S", "B", 7) == (0x80000000u | 0x10000000u | 2u));
	ini.WriteString("S", "B", "FACTORY,barracks,W26AB0");
	Check("buildings read: the other specials", ini.ReadBuildingsList("S", "B", 7) == (0x40000000u | 0x20000000u | 1u));
	Check("buildings read: the default", ini.ReadBuildingsList("S", "None", 7) == 7u);
	Check("buildings write: answer", ini.WriteBuildingsList("S", "W", 3u));
	Check("buildings write: both IDs", Value(ini, "S", "W") == "W26AB0,W26AB1");
	ini.WriteBuildingsList("S", "W", 0x80000002u);
	Check("buildings write: bit 31 has no type of two", Value(ini, "S", "W") == "W26AB1");

	BuildingTypeClass::ArrayItems = oldItems;
	BuildingTypeClass::ArrayCount = oldCount;

	int const vocs = VocClass::Array.Count;
	new VocClass("W26ASND");
	DynamicVectorClass<int> sounds;
	sounds.AddItem(vocs);
	sounds.AddItem(-1);
	ini.WriteSoundList("S", "Sounds", sounds);
	// GetName: "Invalid Voc" without an audio system's event, "<none>"
	// outside the array.
	Check("sound list: names joined", Value(ini, "S", "Sounds") == "Invalid Voc,<none>");
}

int Pack(TargetClass const & target)
{
	return static_cast<int>((static_cast<unsigned>(target.m_RTTI) << 24) | (static_cast<unsigned>(target.m_ID) & 0xFFFFFFu));
}

// VERIFIES 0x476020
// VERIFIES 0x476240
void TestTargets()
{
	CCINIClass ini;
	InfantryTypeClass * const soldier = GameNew<InfantryTypeClass>("W26AINF");
	UnitTypeClass * const truck = GameNew<UnitTypeClass>("W26AVEH");
	ini.WriteString("S", "T", "W26AVEH,nothing,W26AINF");
	DynamicVectorClass<int> defaults;
	defaults.AddItem(99);
	DynamicVectorClass<int> list;
	Check("targets: answers result", ini.ReadTargetList(&list, "S", "T", defaults) == &list);
	Check("targets: the two types, the unknown passed over", list.Count == 2
		&& list.Items[0] == Pack(TargetClass(truck)) && list.Items[1] == Pack(TargetClass(soldier)));
	Check("targets: growth 10", list.CapacityIncrement == 10);
	DynamicVectorClass<int> fallback;
	ini.ReadTargetList(&fallback, "S", "None", defaults);
	Check("targets: the defaults copied", fallback.Count == 1 && fallback.Items[0] == 99);

	TargetIndex.Add_Index(26031, soldier);
	TargetIndex.Add_Index(26032, truck);
	TargetClass probe(static_cast<AbstractClass *>(nullptr));
	probe.m_ID = 26031;
	probe.m_RTTI = TargetClass(soldier).m_RTTI;
	DynamicVectorClass<int> named;
	named.AddItem(Pack(probe));
	probe.m_ID = 26032;
	named.AddItem(Pack(probe));
	Check("targets write: answer", ini.WriteTargetList("S", "Out", named));
	Check("targets write: the types' IDs", Value(ini, "S", "Out") == "W26AINF,W26AVEH");
}

class Sink : public Pipe
{
public:
	int Put(void const * source, int length) override
	{
		Data.append(static_cast<char const *>(source), static_cast<std::size_t>(length));
		return length;
	}
	std::string Data;
};

// VERIFIES 0x474540
// VERIFIES 0x476E20
// VERIFIES 0x476EA0
void TestDigest()
{
	CCINIClass ini;
	ini.WriteString("General", "Name", "W26A");
	Sink plain;
	ini.WriteCCData(plain, false);
	Check("data: the INI without a digest", plain.Data.find("[General]") != std::string::npos
		&& plain.Data.find("Name=W26A") != std::string::npos && plain.Data.find("[Digest]") == std::string::npos);
	Check("data: no digest made", !ini.Digested);
	Sink signed_;
	ini.WriteCCData(signed_, true);
	Check("data: the digest section written", signed_.Data.find("[Digest]") != std::string::npos);
	Check("data: the digest made", ini.Digested);
	Check("data: the digest section dropped after", ini.GetSection("Digest") == nullptr);

	CCINIClass other;
	other.WriteString("General", "Name", "W26A");
	other.GetCRC(); // makes the digest the same way
	CCINIClass same;
	same.WriteString("General", "Name", "W26A");
	same.CalculateDigest();
	Check("digest: set", same.Digested);
	Check("digest: GetCRC's", std::memcmp(same.Digest, other.Digest, 20) == 0);
	Check("digest: WriteCCData's", std::memcmp(same.Digest, ini.Digest, 20) == 0);
	same.ForgetDigest();
	Check("forget: cleared", !same.Digested);
}

char const * openedName = nullptr;
unsigned openedFlags = 0;

void * OpenDevice(char const * name, unsigned access, unsigned share, unsigned creation, unsigned flags)
{
	openedName = name;
	openedFlags = flags | access | share | creation;
	return reinterpret_cast<void *>(static_cast<std::intptr_t>(0x26A));
}

// VERIFIES 0x47A6B0
void TestVWin32()
{
	Platform::DeviceOpenHandler = &OpenDevice;
	void * const handle = CDVolumeLock::Open_VWin32(nullptr);
	Platform::DeviceOpenHandler = nullptr;
	Check("vwin32: the handler's handle", handle == reinterpret_cast<void *>(static_cast<std::intptr_t>(0x26A)));
	Check("vwin32: the device, delete on close only", openedName != nullptr
		&& std::strcmp(openedName, "\\\\.\\vwin32") == 0 && openedFlags == 0x4000000u);
}

// VERIFIES 0x45E8B0
// VERIFIES 0x483610
// VERIFIES 0x4814A0
void TestTypeAndCell()
{
	static BuildingTypeClass type;
	type.SetAnimFrame(2, 10, 20, 30);
	Check("anim frame: set", type.BuildingAnimFrame[2].Start == 10 && type.BuildingAnimFrame[2].Count == 20
		&& type.BuildingAnimFrame[2].Duration == 30);

	CellClass cell;
	cell.Flags = 0x100;
	Check("bridge head: set", cell.IsBridgeHead());
	cell.Flags = 0x2FF;
	Check("bridge head: clear", !cell.IsBridgeHead());

	static BuildingTypeClass gateType;
	gateType.Gate = true;
	FakeBuilding gate;
	gate.Type = &gateType;
	bool const wasActive = Game::IsActive;
	Game::IsActive = true;
	Check("gate: none here", cell.GetGate() == nullptr);
	cell.FirstObject = &gate;
	Check("gate: the gate", cell.GetGate() == &gate);
	gateType.Gate = false;
	Check("gate: a building that is no gate", cell.GetGate() == nullptr);
	gateType.Gate = true;
	Game::IsActive = false;
	Check("gate: not in a game", cell.GetGate() == nullptr);
	Game::IsActive = wasActive;
	cell.FirstObject = nullptr;
	Retire(gate);
}

// VERIFIES 0x44EF80
// VERIFIES 0x44F6E0
// VERIFIES 0x44F7A0
// VERIFIES 0x453370
// VERIFIES 0x454CF0
// VERIFIES 0x454D30
// VERIFIES 0x458750
// VERIFIES 0x4598D0
void TestBuilding()
{
	static BuildingTypeClass type;
	static HouseTypeClass country("W26ACTRY");
	HouseClass house;
	house.Type = &country;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;

	Check("flush: a null object gives -1", building.FlushPlacement(nullptr, nullptr) == -1);

	// The map-middle cell: steps 6 and 5, away from the far side.
	LTRBStruct const oldBounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds = LTRBStruct{10, 20, 100, 60};
	building.Location = CoordStruct{20 * 256 + 128, 30 * 256, 0};
	CellStruct cell{0, 0};
	Check("middle: answers result", building.CellTowardMapMiddle(&cell, 1) == &cell);
	Check("middle: both steps forward", cell.X == 26 && cell.Y == 35);
	building.Location = CoordStruct{70 * 256, 51 * 256, 0};
	building.CellTowardMapMiddle(&cell, 1);
	Check("middle: both steps back (past half of Right and Bottom)", cell.X == 64 && cell.Y == 46);
	building.CellTowardMapMiddle(&cell, 0);
	Check("middle: 0 keeps X", cell.X == 70 && cell.Y == 46);
	building.CellTowardMapMiddle(&cell, 2);
	Check("middle: 2 keeps Y", cell.X == 64 && cell.Y == 51);
	MapClass::Instance.MapCoordBounds = oldBounds;

	// The radar recount: on-map radar buildings only.
	static BuildingTypeClass radarType;
	radarType.Radar = true;
	FakeBuilding radar;
	radar.Type = &radarType;
	radar.InLimbo = false;
	radar.DisplayProductionTo = 0x14;
	FakeBuilding stored;
	stored.Type = &radarType;
	stored.InLimbo = true;
	stored.DisplayProductionTo = 0x100;
	building.InLimbo = false;
	building.DisplayProductionTo = 0x1000; // not a radar
	house.Buildings.AddItem(&radar);
	house.Buildings.AddItem(&stored);
	house.Buildings.AddItem(&building);
	house.RadarVisibleTo = 0xFFFF;
	building.RecountOwnerRadarVisibleTo();
	Check("radar: on-map radar buildings only", house.RadarVisibleTo == 0x14);
	house.Buildings.Clear();
	building.InLimbo = true;

	// The laser fence frame: a post outside start-up only.
	int const oldInit = Unsorted::ScenarioInit;
	building.LaserFenceFrame = 9;
	Unsorted::ScenarioInit = 0;
	building.ResetLaserFenceFrame();
	Check("fence: not a post", building.LaserFenceFrame == 9);
	type.LaserFencePost = true;
	Unsorted::ScenarioInit = 1;
	building.ResetLaserFenceFrame();
	Check("fence: start-up", building.LaserFenceFrame == 9);
	Unsorted::ScenarioInit = 0;
	building.ResetLaserFenceFrame();
	Check("fence: cleared", building.LaserFenceFrame == 0);
	Unsorted::ScenarioInit = oldInit;
	type.LaserFencePost = false;

	// The cloak generator switches.
	building.NeedsRedraw = false;
	building.ActivateCloakGenerator();
	Check("cloak on: not a generator", building.HasCloakingData == 0 && !building.NeedsRedraw);
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 5;
	building.CloakRadius = 5;
	building.ActivateCloakGenerator();
	Check("cloak on: full radius cleared", building.HasCloakingData == 1 && building.CloakRadius == 0 && building.NeedsRedraw);
	building.CloakRadius = 3;
	building.ActivateCloakGenerator();
	Check("cloak on: another radius kept", building.CloakRadius == 3);
	building.NeedsRedraw = false;
	building.DeactivateCloakGenerator();
	Check("cloak off: a radius kept", building.HasCloakingData == -1 && building.CloakRadius == 3 && building.NeedsRedraw);
	building.CloakRadius = 0;
	building.DeactivateCloakGenerator();
	Check("cloak off: 0 becomes the type's", building.CloakRadius == 5);
	type.CloakGenerator = false;

	// Cash production: the timer always; no money without power or for a
	// passive country.
	int const oldFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 260;
	type.ProduceCashDelay = 45;
	type.ProduceCashAmount = 100;
	house.Balance = 1000;
	building.HasPower = false;
	building.ProduceCashNow();
	Check("cash: the timer started", building.CashProductionTimer.StartTime == 260
		&& building.CashProductionTimer.TimeLeft == 45);
	Check("cash: none without power", house.Balance == 1000);
	country.MultiplayPassive = true;
	building.HasPower = true;
	building.ProduceCashNow();
	Check("cash: none for a passive country", house.Balance == 1000);
	country.MultiplayPassive = false;
	building.HasPower = false;
	Unsorted::CurrentFrame = oldFrame;

	// Base spacing.
	static UnitTypeClass * const harvester = GameNew<UnitTypeClass>("W26AHRV");
	type.UndeploysInto = harvester;
	type.ResourceGatherer = true;
	Check("spacing: an ore gatherer that undeploys", !building.KeepsBaseSpacing());
	type.ResourceGatherer = false;
	Check("spacing: otherwise not strange", building.KeepsBaseSpacing() == !building.IsStrange());
	type.UndeploysInto = nullptr;

	Retire(radar);
	Retire(stored);
	Retire(building);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestNumbers();
	TestTables();
	TestCountriesAndSides();
	TestBuildingsAndSounds();
	TestTargets();
	TestDigest();
	TestVWin32();
	TestTypeAndCell();
	TestBuilding();
	if (failures == 0) {
		std::printf("w26a03_batch: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
