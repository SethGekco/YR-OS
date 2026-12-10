// The player's sync dump (wave 19b, upper range):
// EventClass::Print_CRCs_Current_Player 0x64DEA0 writes SYNC<player>.TXT
// (here SYNC1.TXT in w19u_crcdump_test.d): the version and build lines,
// the network figures, the 256 frame check values, a line per house, each
// house's infantry, units, buildings and aircraft (with a running value
// per house and kind on debug page 4), the five display layers and the
// logic list (one running value each), a number drawn from the scenario's
// generator, the frame, the offending event, and the 43 CRC tables. The
// world: two houses whose countries sit at each other's TypeIndex (the
// line names the country at the house's country's TypeIndex), two colour
// schemes, one soldier, vehicle, building and aircraft; a left-out
// animation (id -2) and a wave-kind object in the layers and the logic
// list. Debug page 4 is a real page put in place by tests/w19u_crcworld.h
// (the pages converted in wave 20a), read back. Expected values by hand from the disassembly
// (the running values: rotated left by one, then X / 10 + (Y / 10 << 16)
// plus the facings or the kind added; the facings ((raw >> 7) + 1) >> 1 to
// a byte); the version and build lines and the CRC tables' rows are
// worked out with the same converted callees (Product_Version_Text,
// BuildInfo, each object's ComputeCRC on one engine a table, its first
// word), the random number from a twin generator.
// VERIFIES 0x64DEA0
#include "fakes.h"
#include "w19u_crcworld.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "empulse/empulseclass.h"
#include "event/eventclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "layer/layerclass.h"
#include "layer/logicclass.h"
#include "lighting/lightsourceclass.h"
#include "locomotion/locomotionclass.h"
#include "map/waypointpathclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "runtime/crc.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "smudge/smudgetypeclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		++failures;
		std::printf("FAIL: %s\n", what);
	}
}

std::string Format(char const * format, ...) __attribute__((format(printf, 1, 2)));
std::string Format(char const * format, ...)
{
	char text[1024];
	va_list args;
	va_start(args, format);
	std::vsnprintf(text, sizeof text, format, args);
	va_end(args);
	return text;
}

// A list lent `items` for the length of a scope.
template<class T>
struct Lent
{
	Lent(DynamicVectorClass<T> & vector, T * items, int count)
		: Vector(vector), Items(vector.Items), Count(vector.Count), Capacity(vector.Capacity), Allocated(vector.IsAllocated)
	{
		vector.Items = items;
		vector.Count = count;
		vector.Capacity = count;
		vector.IsAllocated = false;
	}
	~Lent()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
	int Capacity;
	bool Allocated;
};

// The track figures of the vehicle's locomotor (ILocomotion slots 47 to 49).
struct Tracks : FakeLocomotion
{
	int OPENYR_SYSTEM_CALL Get_Track_Number() override { return 5; }
	int OPENYR_SYSTEM_CALL Get_Track_Index() override { return 9; }
	int OPENYR_SYSTEM_CALL Get_Speed_Accum() override { return 11; }
};

// A table as the dump writes it: the heading, the two heading lines, and
// a row per object, the engine running on through the table.
std::string Table(char const * heading, AbstractClass * const * items, int count, bool leaveOut = false)
{
	std::string text = std::string(heading) + "Index     CRC\n~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n";
	CRCEngine engine;
	for (int i = 0; i < count; ++i) {
		if (leaveOut && items[i]->Fetch_ID() == -2) {
			continue;
		}
		items[i]->ComputeCRC(engine);
		unsigned crc;
		std::memcpy(&crc, &engine, sizeof crc);
		text += Format("%05d      %08x\n", i, crc);
	}
	return text;
}

template<typename T>
std::string Table(char const * heading, DynamicVectorClass<T *> const & array, bool leaveOut = false)
{
	std::string text = std::string(heading) + "Index     CRC\n~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n";
	CRCEngine engine;
	for (int i = 0; i < array.Count; ++i) {
		AbstractClass * const item = array.Items[i];
		if (leaveOut && item->Fetch_ID() == -2) {
			continue;
		}
		item->ComputeCRC(engine);
		unsigned crc;
		std::memcpy(&crc, &engine, sizeof crc);
		text += Format("%05d      %08x\n", i, crc);
	}
	return text;
}

// Each line feed as the text-mode file writes it.
std::string Crlf(std::string const & text)
{
	std::string out;
	for (char const c : text) {
		if (c == '\n') {
			out += '\r';
		}
		out += c;
	}
	return out;
}

} // namespace

int main()
{
	std::string const back = W19uCrcWorld::Enter("w19u_crcdump_test");

	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(4321u);
	Randomizer twin(4321u);

	// The countries at each other's TypeIndex.
	auto * const america = new HouseTypeClass; // left alive (their destructors announce them)
	std::strcpy(america->ID, "Americans");
	std::strcpy(america->Name, "America");
	america->TypeIndex = 1;
	auto * const russia = new HouseTypeClass;
	std::strcpy(russia->ID, "Russians");
	std::strcpy(russia->Name, "Russia");
	russia->TypeIndex = 0;
	HouseTypeClass * countries[] = {america, russia};
	Lent<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 2);

	// Two colour schemes (they join ColorScheme::Array themselves).
	for (char const * name : {"Gold", "Red"}) {
		auto * const scheme = new ColorScheme;
		scheme->ID = static_cast<char *>(std::malloc(8));
		std::strcpy(scheme->ID, name);
	}

	auto * const alpha = new HouseClass;
	alpha->ArrayIndex = 0;
	alpha->Type = america;
	std::memcpy(alpha->UIName, u"Alpha", sizeof(u"Alpha"));
	alpha->IsHumanPlayer = true;
	alpha->ColorSchemeIndex = 1;
	alpha->Edge = 2;
	alpha->Team = 3;
	alpha->StartPoint = 4;
	alpha->Visionary = 1;
	alpha->MapIsClear = true;
	auto * const bravo = new HouseClass;
	bravo->ArrayIndex = 1;
	bravo->Type = russia;
	std::memcpy(bravo->UIName, u"Bravo", sizeof(u"Bravo"));
	HouseClass * houses[] = {alpha, bravo};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	HouseClass::CurrentPlayer = bravo;

	// The technos (left alive: their destructors reach the world).
	auto * const soldierType = new InfantryTypeClass;
	std::strcpy(soldierType->ID, "E1");
	soldierType->ArrayIndex = 3;
	auto * const tankType = new UnitTypeClass;
	std::strcpy(tankType->ID, "MTNK");
	tankType->ArrayIndex = 7;
	auto * const plantType = new BuildingTypeClass;
	std::strcpy(plantType->ID, "GAPOWR");
	plantType->ArrayIndex = 12;
	auto * const orcaType = new AircraftTypeClass;
	std::strcpy(orcaType->ID, "ORCA");
	orcaType->ArrayIndex = 2;

	auto * const soldier = new FakeInfantry;
	auto * const tank = new FakeUnit;
	auto * const plant = new FakeBuilding;
	auto * const orca = new FakeAircraft;
	soldier->Owner = alpha;
	soldier->Location = CoordStruct{1234, -5678, 0};
	soldier->PrimaryFacing.SetCurrent(DirStruct{0x4080, 0}); // 65
	soldier->Target = tank;
	soldier->Type = soldierType;
	soldier->SpeedPercentage = 0.75; // 192
	soldier->CurrentMission = static_cast<Mission>(5);
	tank->Owner = bravo;
	tank->Location = CoordStruct{2560, 2570, 100};
	tank->PrimaryFacing.SetCurrent(DirStruct{0xC000, 0});   // 192
	tank->SecondaryFacing.SetCurrent(DirStruct{0xFFC0, 0}); // (511 + 1) >> 1 = 256: 0
	tank->Destination = soldier;
	tank->Locomotor = new Tracks;
	tank->Type = tankType;
	tank->CurrentMission = static_cast<Mission>(11);
	plant->Owner = bravo;
	plant->Location = CoordStruct{-15, 25, 0};
	plant->Target = soldier;
	plant->Type = plantType;
	plant->CurrentMission = static_cast<Mission>(1);
	orca->Owner = alpha;
	orca->Location = CoordStruct{99, 101, 2000};
	orca->PrimaryFacing.SetCurrent(DirStruct{0x2000, 0}); // 32
	orca->Type = orcaType;
	orca->CurrentMission = static_cast<Mission>(3);
	InfantryClass * infantry[] = {soldier};
	UnitClass * units[] = {tank};
	BuildingClass * buildings[] = {plant};
	AircraftClass * aircraft[] = {orca};
	InfantryTypeClass * infantryTypes[] = {soldierType};
	UnitTypeClass * unitTypes[] = {tankType};
	BuildingTypeClass * buildingTypes[] = {plantType};
	AircraftTypeClass * aircraftTypes[] = {orcaType};
	Lent<InfantryClass *> lentInfantry(InfantryClass::Array, infantry, 1);
	Lent<UnitClass *> lentUnits(UnitClass::Array, units, 1);
	Lent<BuildingClass *> lentBuildings(BuildingClass::Array, buildings, 1);
	Lent<AircraftClass *> lentAircraft(AircraftClass::Array, aircraft, 1);
	Lent<InfantryTypeClass *> lentInfantryTypes(InfantryTypeClass::Array, infantryTypes, 1);
	Lent<UnitTypeClass *> lentUnitTypes(UnitTypeClass::Array, unitTypes, 1);
	Lent<BuildingTypeClass *> lentBuildingTypes(BuildingTypeClass::Array, buildingTypes, 1);
	Lent<AircraftTypeClass *> lentAircraftTypes(AircraftTypeClass::Array, aircraftTypes, 1);

	// The layers: a wave (no type) in 0; a left-out animation, then the
	// soldier in 2; the vehicle in 4. The logic list: the vehicle, the wave.
	FakeObject wave(AbstractType::Wave);
	wave.Location = CoordStruct{100, 200, 0};
	FakeObject gone(AbstractType::Anim);
	gone.UniqueID = -2;
	gone.Location = CoordStruct{5000, 5000, 0};
	ObjectClass * layer0[] = {&wave};
	ObjectClass * layer2[] = {&gone, soldier};
	ObjectClass * layer4[] = {tank};
	ObjectClass * logic[] = {tank, &wave};
	Lent<ObjectClass *> lentLayer0(LayerArray[0], layer0, 1);
	Lent<ObjectClass *> lentLayer2(LayerArray[2], layer2, 2);
	Lent<ObjectClass *> lentLayer4(LayerArray[4], layer4, 1);
	Lent<ObjectClass *> lentLogic(LogicClass::Instance, logic, 2);

	// The network figures: one named connection; two frame values.
	SessionClass & session = SessionClass::Instance;
	SessionClass::MPStatsType & stats = session.MPStats[2];
	std::strcpy(stats.Name, "carol");
	unsigned char const network[4] = {1, 2, 3, 4};
	unsigned char const node[6] = {10, 20, 30, 40, 50, 60};
	stats.Address.Set(network, node, 0);
	stats.MaxRoundTrip = 20;
	stats.Resends = 3;
	stats.Lost = 6;
	stats.PercentLost = 7;
	stats.MaxAvgRoundTrip = 10;
	stats.FrameSyncStalls = 4;
	stats.CommandCoundStalls = 5;
	EventClass::LatestFramesCRC[0] = 0x11;
	EventClass::LatestFramesCRC[255] = 0xFF00FF00u;
	Unsorted::CurrentFrame = 345;

	EventClass event(1, EventType::FrameInfo);
	std::memset(event.DataBuffer, 0, sizeof(event.DataBuffer));
	event.HouseIndex = -1; // "%x" of the sign-extended byte
	event.Frame = 77;
	event.FrameInfo.CRC = 0xABCD;
	event.FrameInfo.CommandCount = 3;
	event.FrameInfo.Delay = 2;

	// The technos' constructors drew from the generator: started again.
	scenario.Random = Randomizer(4321u);
	EventClass::CurrentFrameCRC = 0x5555;
	std::string sync;
	std::vector<std::string> lines;
	int cursorX = -1, cursorY = -1;
	bool changed = true;
	{
		W19uCrcWorld::Scope world(false); // the lists are this test's
		// Leftovers, which the clear must take away.
		std::memset(W19uCrcWorld::Page.Text, 'x', sizeof W19uCrcWorld::Page.Text);
		W19uCrcWorld::Page.Set_Cursor(7, 9);
		std::remove("SYNC1.TXT");
		EventClass::Print_CRCs_Current_Player(&event);
		sync = W19uCrcWorld::Take("SYNC1.TXT");
		lines = W19uCrcWorld::PageLines();
		cursorX = W19uCrcWorld::Page.CursorX;
		cursorY = W19uCrcWorld::Page.CursorY;
		changed = W19uCrcWorld::Page.Changed;
	}
	int const random = twin.Random();

	// The head: the lines whose values come from other converted code.
	Check("the file", sync.rfind("RA2 Sync\r\n\r\nVersion zzz\r\nInternal Version ", 0) == 0);
	Check("the build line", W19uCrcWorld::Has(sync, "\r\r\nCPU "));
	Check("the figures", W19uCrcWorld::Has(sync, "\r\nFrames: 345\r\nAverage FPS: "));
	Check("no local address", !W19uCrcWorld::Has(sync, "Local address"));
	Check("the connection", W19uCrcWorld::Has(sync,
		"\r\n\r\nName: carol\r\nAddress: 10.20.30.40\r\nMax avg round trip: 10\r\nMax round trip: 20\r\nResends: 3\r\n"
		"Frame sync stalls: 4\r\nCommand cound stalls: 5\r\nLost: 6\r\nPercent lost: 7\r\nCRC[0]=11\r\nCRC[1]=0\r\n"));

	// From the last frame value on, the whole file.
	char const * const unit = AbstractClass::GetRTTIName(AbstractType::Unit);
	char const * const soldierKind = AbstractClass::GetRTTIName(AbstractType::Infantry);
	char const * const waveKind = AbstractClass::GetRTTIName(AbstractType::Wave);
	CoordStruct plantAt;
	plant->GetCoords(&plantAt);
	std::string expected = "CRC[255]=ff00ff00\n\n---Player Details---\n"
		"Alpha: IsHuman:1  Color:Red  ID:0  HouseType:Russia  Edge:2  Startallies:3  Startspot:4 Visionary:1 MapIsClear:1\n"
		"Bravo: IsHuman:0  Color:Gold  ID:1  HouseType:America  Edge:0  Startallies:0  Startspot:0 Visionary:0 MapIsClear:0\n"
		"-------------------- Americans (0) Infantry -------------------\n";
	expected += Format("COORD:1234,-5678  Facing:65  Mission:5  Type:3(E1)  TarCom:%s(2560,2570)  Speed:192  NavCom:None(0,0)\n", unit);
	expected += "-------------------- Russians (1) Infantry -------------------\n"
		"-------------------- Americans (0) Units -------------------\n"
		"-------------------- Russians (1) Units -------------------\n";
	expected += Format("COORD:2560,2570  Facing:192  Facing2:0  Mission:11  Type:7(MTNK)  TarCom:None(0,0)  "
					   "NavCom:%s(1234,-5678)  TrkNum:5  TrkInd:9  SpdAcc:11\n", soldierKind);
	expected += "-------------------- Americans (0) Buildings -------------------\n"
		"-------------------- Russians (1) Buildings -------------------\n";
	expected += Format("COORD:%d,%d  Facing:0  Mission:1  Type:12(GAPOWR)  TarCom:%s(1234,-5678)\n", plantAt.X, plantAt.Y, soldierKind);
	expected += "-------------------- Americans (0) Aircraft -------------------\n"
		"COORD:99,101  Facing:32  Mission:3  Type:2(ORCA)  TarCom:None(0,0)\n"
		"-------------------- Russians (1) Aircraft -------------------\n"
		">>>> MAP LAYER 0 <<<<\n";
	expected += Format("Object 0: 14000a %s\t(Type:0) Owner: NONE\n", waveKind);
	expected += ">>>> MAP LAYER 1 <<<<\n>>>> MAP LAYER 2 <<<<\n";
	expected += Format("Object 1: fdc9007b %s\t(Type:3(E1)) Owner: Americans(0)\n", soldierKind);
	expected += ">>>> MAP LAYER 3 <<<<\n>>>> MAP LAYER 4 <<<<\n";
	expected += Format("Object 0: 1010100 %s\t(Type:7(MTNK)) Owner: Russians(1)\n", unit);
	expected += ">>>> LOGIC LAYER <<<<\n"
		"Object 0: 1010100 Unit      (Type:7(MTNK)) Owner: Russians\n"
		"Object 1: 14000a Owner: NONE\n";
	expected += Format("\nRandom Number:%d\nMy Frame:345\n", random);
	expected += "Offending event:\nType:         28\nFrame:        77\nID:           ffffffff\n"
		"CRC:          abcd\nCommandCount: 3\nDelay:        2\n";
	AbstractClass * houseItems[] = {alpha, bravo};
	expected += Table("\n\n*************** House Type CRCs**************\n\n", HouseTypeClass::Array);
	expected += Table("\n\n*************** House CRCs*******************\n\n", houseItems, 2);
	expected += Table("\n\n*************** Unit Type CRCs**************\n\n", UnitTypeClass::Array);
	expected += Table("\n\n*************** Unit CRCs**************\n\n", UnitClass::Array);
	expected += Table("\n\n*************** Infantry Type CRCs**************\n\n", InfantryTypeClass::Array);
	expected += Table("\n\n*************** Infantry CRCs**************\n\n", InfantryClass::Array);
	expected += Table("\n\n*************** BuildingType CRCs**************\n\n", BuildingTypeClass::Array);
	expected += Table("\n\n*************** Building CRCs**************\n\n", BuildingClass::Array);
	expected += Table("\n\n*************** Aircraft Type CRCs**************\n\n", AircraftTypeClass::Array);
	expected += Table("\n\n*************** Aircraft CRCs**************\n\n", AircraftClass::Array);
	expected += Table("\n\n*************** Anim CRCs**************\n\n", AnimClass::Array, true);
	expected += Table("\n\n*************** Anim Type CRCs**************\n\n", AnimTypeClass::Array);
	expected += Table("\n\n*************** Task Force CRCs**************\n\n", TaskForceClass::Array);
	expected += Table("\n\n*************** Team Type CRCs**************\n\n", TeamTypeClass::Array);
	expected += Table("\n\n*************** Team CRCs**************\n\n", TeamClass::Array);
	expected += Table("\n\n*************** Script Type CRCs**************\n\n", ScriptTypeClass::Array);
	expected += Table("\n\n*************** Script CRCs**************\n\n", ScriptClass::Array);
	expected += Table("\n\n*************** Tag Type CRCs**************\n\n", TagTypeClass::Array);
	expected += Table("\n\n*************** Tag CRCs**************\n\n", TagClass::Array);
	expected += Table("\n\n*************** Trigger Type CRCs**************\n\n", TriggerTypeClass::Array);
	expected += Table("\n\n*************** Trigger CRCs**************\n\n", TriggerClass::Array);
	expected += Table("\n\n*************** Action CRCs**************\n\n", TActionClass::Array);
	expected += Table("\n\n*************** Event CRCs**************\n\n", TEventClass::Array);
	expected += Table("\n\n*************** Factory CRCs**************\n\n", FactoryClass::Array);
	expected += Table("\n\n*************** Voxel Anim Type CRCs**************\n\n", VoxelAnimTypeClass::Array);
	expected += Table("\n\n*************** Voxel Anim CRCs**************\n\n", VoxelAnimClass::Array);
	expected += Table("\n\n*************** Warhead CRCs**************\n\n", WarheadTypeClass::Array);
	expected += Table("\n\n*************** Weapon CRCs**************\n\n", WeaponTypeClass::Array);
	expected += Table("\n\n*************** Particle Type CRCs**************\n\n", ParticleTypeClass::Array);
	expected += Table("\n\n*************** Particle CRCs**************\n\n", ParticleClass::Array);
	expected += Table("\n\n*************** Particle System CRCs**************\n\n", ParticleSystemClass::Array);
	expected += Table("\n\n*************** Particle System Type CRCs**************\n\n", ParticleSystemTypeClass::Array);
	expected += Table("\n\n*************** Bullet Type's**************\n\n", BulletTypeClass::Array);
	expected += Table("\n\n*************** Bullet CRCs**************\n\n", BulletClass::Array);
	expected += Table("\n\n*************** Waypoint Path CRCs**************\n\n", WaypointPathClass::Array);
	expected += Table("\n\n*************** Smudge Type CRCs**************\n\n", SmudgeTypeClass::Array);
	expected += Table("\n\n*************** Overlay Type CRCs**************\n\n", OverlayTypeClass::Array);
	expected += Table("\n\n*************** Light Source CRCs**************\n\n", LightSourceClass::Array);
	expected += Table("\n\n*************** Building Light CRCs**************\n\n", BuildingLightClass::Array);
	expected += Table("\n\n*************** Tube CRCs**************\n\n", TubeClass::Array);
	expected += Table("\n\n*************** Sides CRCs**************\n\n", SideClass::Array);
	expected += Table("\n\n*************** Tiberium CRCs**************\n\n", TiberiumClass::Array);
	expected += Table("\n\n*************** Em Pulse CRCs**************\n\n", EMPulseClass::Array);
	expected = Crlf(expected);
	std::size_t const tail = sync.find("CRC[255]=");
	std::string const got = tail == std::string::npos ? std::string() : sync.substr(tail);
	Check("the file from the last frame value", got == expected);
	if (got != expected) {
		std::size_t at = 0;
		while (at < got.size() && at < expected.size() && got[at] == expected[at]) {
			++at;
		}
		std::printf("differs at %zu:\n got '%s'\n want '%s'\n", at, got.substr(at, 120).c_str(), expected.substr(at, 120).c_str());
	}
	Check("the rows are there", W19uCrcWorld::Has(got, "Unit CRCs**************\r\n\r\nIndex     CRC\r\n~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\r\n00000      "));

	// The debug page, cleared, the cursor at the top: each house's running
	// values, the layers' and the logic list's, the random number and the
	// frame, a line each (the line feed ends each print: a space cell, the
	// cursor on the next line); the last print left Changed clear.
	std::vector<std::string> const page = {
		"House Americans:0", "House Russians:0",
		"Americans Infantry:fdc900bc", "Russians Infantry:0",
		"Americans Units:0", "Russians Units:10101c0",
		"Americans Buildings:0", "Russians Buildings:1ffff",
		"Americans Aircraft:a0029", "Russians Aircraft:0",
		"Map Layers:fce302ea", "Logic:2160237",
		Format("Random Number:%x", random), "My Frame:345"};
	Check("the debug page", lines == page);
	if (lines != page) {
		for (std::string const & line : lines) {
			std::printf("  page: '%s'\n", line.c_str());
		}
	}
	Check("the page's cursor at the start of line 14, Changed cleared by the prints", cursorX == 0 && cursorY == 14
		&& !changed);
	Check("the running value left: the logic list's", EventClass::CurrentFrameCRC == 0x02160237u);

	// No event: no event lines; a file that cannot be opened: nothing
	// written after the page is cleared.
	{
		W19uCrcWorld::Scope world(false);
		EventClass::Print_CRCs_Current_Player(nullptr);
		std::string const text = W19uCrcWorld::Take("SYNC1.TXT");
		Check("no event", W19uCrcWorld::Has(text, "My Frame:345\r\n\r\n\r\n*************** House Type CRCs")
			&& !W19uCrcWorld::Has(text, "Offending"));
		mkdir("SYNC1.TXT", 0755); // a directory: fopen fails
		std::memset(W19uCrcWorld::Page.Text, 'x', sizeof W19uCrcWorld::Page.Text);
		W19uCrcWorld::Page.Set_Cursor(3, 4);
		W19uCrcWorld::Page.Changed = false;
		EventClass::CurrentFrameCRC = 7;
		EventClass::Print_CRCs_Current_Player(&event);
		rmdir("SYNC1.TXT");
		Check("no file: the page cleared (Changed set), the cursor at 0, 0, nothing printed",
			W19uCrcWorld::PageLines().empty() && W19uCrcWorld::Page.CursorX == 0 && W19uCrcWorld::Page.CursorY == 0
				&& W19uCrcWorld::Page.Changed && EventClass::CurrentFrameCRC == 7);
	}

	stats = SessionClass::MPStatsType();
	EventClass::LatestFramesCRC[0] = 0;
	EventClass::LatestFramesCRC[255] = 0;
	EventClass::CurrentFrameCRC = 0;
	Unsorted::CurrentFrame = 0;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	ScenarioClass::Instance = savedScenario;
	W19uCrcWorld::Leave(back);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
