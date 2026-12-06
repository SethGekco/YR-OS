// The game's results for the online service (wave 19b, upper range):
// Game::SendStatisticsPacket 0x6C6F50 builds a packet of fields, sends its
// wire form to the results server (WOL::NetUtil's RequestGameresSend) and
// keeps it in KeptResultsQueue; the queue's helpers (copy 0x6C6B00, drop
// 0x6C6D00, send again 0x6C6DE0, shrink 0x6C8870) and PlayerProfile's
// counters (0x77A870, 0x77A890, 0x77A8B0). The packet is read back with
// the converted PacketClass(char const *) and each field's tag, type,
// size and value checked, in order. The world: five houses (two human
// players, a defeated one, one who gave up, a computer house and an
// observer), the first player's vehicles, soldiers (one a civilian),
// aircraft and buildings, its counters of what it built and destroyed.
// Converted since wave 20a: the processor's speed (CPU::Speed 0x5CAFC0),
// measured on a performance counter and a time stamp counter of this
// test's (each read moves them on by a fixed step), and the profile's
// load and save (0x778A20, 0x77A080) through wolinfoMD.ini, a file of
// this test's read back after the game; the platform shims
// for the game's file name and the computer's memory get handlers, and
// the game's file is a file of this test with a set time (1,000,000,000
// seconds after 1970: FILETIME 0x01C138D1'44FF8000 by
// (seconds + 11,644,473,600) * 10,000,000). Expected values by hand from
// the disassembly (the field order, the sort with the host moved first,
// the outcome codes, the counters cut after the last one not 0 and left
// in network order, the video memory rounded up to a megabyte); the
// version text from VersionClass's Version_Name, as the function prints
// it.
// VERIFIES 0x6C6F50
// VERIFIES 0x6C6B00
// VERIFIES 0x6C6D00
// VERIFIES 0x6C6DE0
// VERIFIES 0x6C8870
// VERIFIES 0x77A870
// VERIFIES 0x77A890
// VERIFIES 0x77A8B0
#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/versionclass.h"
#include "file/rawfileclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "packet/packetclass.h"
#include "platform/byteorder.h"
#include "platform/cpu.h"
#include "platform/ddraw.h"
#include "platform/perfcounter.h"
#include "platform/systeminfo.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <new>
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

// The results server's calls.
struct Sent
{
	std::string Host;
	int Port = 0;
	std::vector<unsigned char> Data;
};

struct NetUtil : WOL::INetUtil
{
	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL RequestGameresSend(char const * host, int port, unsigned char * data, int length) override
	{
		Sent sent;
		sent.Host = host;
		sent.Port = port;
		sent.Data.assign(data, data + length);
		Calls.push_back(sent);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestLadderSearch(char const *, int, char const *, unsigned long, int, int, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestLadderList(char const *, int, char const *, unsigned long, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestPing(char const *, int, int *) override { return 0; }
	long OPENYR_SYSTEM_CALL PumpMessages() override { return 0; }
	std::vector<Sent> Calls;
};

// DirectDraw answering GetCaps with a video memory total (or failing).
struct Draw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc *, Platform::IDirectDrawSurface **, void *) override { return 1; }
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		++Calls;
		SizeGiven = driverCaps->Size;
		HelGiven = helCaps != nullptr;
		if (Fail) {
			return 1;
		}
		driverCaps->VidMemTotal = 0x07F00001;
		return Platform::DD_OK;
	}
	bool Fail = false;
	int Calls = 0;
	unsigned SizeGiven = 0;
	bool HelGiven = true;
};

struct Mode : MPGameModeClass
{
	int vt_entry_B8() override { return 42; }
};

unsigned ModuleName(char * buffer, unsigned size)
{
	std::snprintf(buffer, size, "game.exe");
	return 8;
}

unsigned Memory()
{
	return 0x1F000000;
}

// The processor's speed (CPU::Speed): a counter of 10 MHz moving 1,000
// counts a read and a time stamp moving 240,000 ticks a read. Each round
// reads the counter once for the 50 counts and once for the 1,000: 1,000
// counts are 100 microseconds (1,000 * 100,000 / (10,000,000 / 10)),
// against the 240,000 ticks between the two stamps: 2,400 a microsecond,
// three rounds alike, 2,400 (by hand).
int frequencies = 0;
long long counter = 0;
unsigned long long stamp = 0;

bool Frequency(long long * frequency)
{
	++frequencies;
	*frequency = 10000000;
	return true;
}

bool Counter(long long * count)
{
	counter += 1000;
	*count = counter;
	return true;
}

unsigned long long Stamp()
{
	stamp += 240000;
	return stamp;
}

// A file of this test's with `text`.
void Write_File(char const * name, char const * text)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

// The fields of a wire form, in the order they were added.
struct Fields
{
	explicit Fields(std::vector<unsigned char> const & data)
	{
		Bytes = data;
		Packet = new PacketClass(reinterpret_cast<char const *>(Bytes.data()));
		for (FieldClass * field = Packet->Head; field != nullptr; field = field->Next) {
			List.push_back(field);
		}
	}
	~Fields() { delete Packet; }
	Fields(Fields const &) = delete;
	Fields & operator=(Fields const &) = delete;

	std::string Tags() const
	{
		std::string tags;
		for (FieldClass const * field : List) {
			tags.append(field->ID, 4);
			tags += ' ';
		}
		return tags;
	}
	FieldClass const * Find(char const * tag) const
	{
		for (FieldClass const * field : List) {
			if (std::memcmp(field->ID, tag, 4) == 0) {
				return field;
			}
		}
		return nullptr;
	}
	// A 4-byte field of type `type` holding `value`.
	bool Is(char const * tag, unsigned short type, unsigned value) const
	{
		FieldClass const * const field = Find(tag);
		if (field == nullptr || field->DataType != type || field->Size != 4) {
			return false;
		}
		unsigned got;
		std::memcpy(&got, field->Data, 4);
		return got == value;
	}
	bool Byte(char const * tag, unsigned char value) const
	{
		FieldClass const * const field = Find(tag);
		return field != nullptr && field->DataType == FieldClass::TYPE_UNSIGNED_CHAR && field->Size == 1
			&& *static_cast<unsigned char const *>(field->Data) == value;
	}
	bool Text(char const * tag, char const * value) const
	{
		FieldClass const * const field = Find(tag);
		return field != nullptr && field->DataType == FieldClass::TYPE_STRING
			&& field->Size == std::strlen(value) + 1 && std::strcmp(static_cast<char const *>(field->Data), value) == 0;
	}
	// A raw field of big-endian counters.
	bool Counters(char const * tag, std::vector<unsigned> const & values) const
	{
		FieldClass const * const field = Find(tag);
		if (field == nullptr || field->DataType != FieldClass::TYPE_CUSTOM || field->Size != values.size() * 4) {
			return false;
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(field->Data);
		for (std::size_t i = 0; i < values.size(); ++i) {
			unsigned const value = (unsigned(bytes[i * 4]) << 24) | (unsigned(bytes[i * 4 + 1]) << 16)
				| (unsigned(bytes[i * 4 + 2]) << 8) | unsigned(bytes[i * 4 + 3]);
			if (value != values[i]) {
				return false;
			}
		}
		return true;
	}

	std::vector<unsigned char> Bytes;
	PacketClass * Packet = nullptr;
	std::vector<FieldClass *> List;
};

unsigned short const DWORD = FieldClass::TYPE_UNSIGNED_LONG;
unsigned short const LONG = FieldClass::TYPE_LONG;

// The per-player tags with the digit.
std::string Player_Tags(char digit, bool sender, bool video)
{
	char const * const names[] = {"NAM", "IPA", "CID", "SID", "TID", "CMP", "LCN", "COL", "CTY", "CRD", "INB", "UNB",
		"PLB", "BLB", "INL", "UNL", "PLL", "BLL", "INK", "UNK", "PLK", "BLK", "BLC", "CRA", "HRV", "CPT", "CPS", "MEM"};
	std::string tags;
	for (char const * name : names) {
		tags += name;
		tags += digit;
		tags += ' ';
	}
	if (!sender || video) {
		tags += "VID";
		tags += digit;
		tags += ' ';
	}
	return tags;
}

// The queue emptied (its block freed).
void Empty_Queue()
{
	::operator delete(Game::KeptResultsQueue.Items);
	Game::KeptResultsQueue = Game::KeptResultsList{};
}

// A queue of `capacity` entries holding `entries`.
void Make_Queue(int capacity, std::vector<Game::KeptResults const *> const & entries)
{
	Empty_Queue();
	void * const block = ::operator new(static_cast<std::size_t>(capacity) * sizeof(Game::KeptResults));
	std::memset(block, 0, static_cast<std::size_t>(capacity) * sizeof(Game::KeptResults));
	Game::KeptResultsQueue.Items = static_cast<Game::KeptResults *>(block);
	Game::KeptResultsQueue.Capacity = capacity;
	for (Game::KeptResults const * entry : entries) {
		std::memcpy(&Game::KeptResultsQueue.Items[Game::KeptResultsQueue.Count++], entry, sizeof(Game::KeptResults));
	}
}

Game::KeptResults * Entry(int tries, int size, char fill)
{
	auto * const entry = new Game::KeptResults();
	entry->Tries = tries;
	entry->Size = size;
	std::memset(entry->Data, fill, size > 0 && size <= 0x8000 ? static_cast<std::size_t>(size) : 0u);
	return entry;
}

void TestProfileCounters()
{
	PlayerProfile profile;
	profile.Wins = 3;
	profile.Losses = -1;
	profile.Disconnects = 0;
	profile.Add_Losses(1);
	Check("profile: a count of -1 (none kept) is left alone, nothing changed", profile.Losses == -1 && !profile.Changed);
	profile.Add_Wins(2);
	Check("profile: wins added, the profile changed", profile.Wins == 5 && profile.Changed);
	profile.Changed = false;
	profile.Add_Disconnects(1);
	Check("profile: a disconnect added", profile.Disconnects == 1 && profile.Changed);
	profile.Wins = -1;
	profile.Changed = false;
	profile.Add_Wins(1);
	Check("profile: wins of -1 stay", profile.Wins == -1 && !profile.Changed);
}

void TestQueue()
{
	// Copy: a size above 0x8000 becomes 0 and nothing is copied.
	{
		Game::KeptResults * const big = Entry(4, 0x8001, 0);
		Game::KeptResults * const into = Entry(0, 3, 'x');
		into->Copy(*big);
		Check("copy: a size above 0x8000 gives 0, the bytes stay", into->Tries == 4 && into->Size == 0 && into->Data[0] == 'x');
		Game::KeptResults * const small = Entry(7, 2, 'q');
		into->Data[2] = 'z';
		Game::KeptResults & answer = into->Copy(*small);
		Check("copy: two bytes copied, the third stays, the copy answered",
			&answer == into && into->Tries == 7 && into->Size == 2 && into->Data[1] == 'q' && into->Data[2] == 'z');
		delete big;
		delete into;
		delete small;
	}

	// Shrink: nothing while the block holds less than three times Count.
	Make_Queue(30, {});
	Game::KeptResultsQueue.Count = 11;
	Check("shrink: 33 > 30, nothing", !Game::KeptResultsQueue.Shrink() && Game::KeptResultsQueue.Capacity == 30);
	Game::KeptResultsQueue.Count = 0;
	Make_Queue(12, {});
	Check("shrink: 12 / 2 = 6 raised to 10, smaller: moved", Game::KeptResultsQueue.Shrink() && Game::KeptResultsQueue.Capacity == 10);
	Check("shrink: 10 / 2 raised to 10 is not smaller: nothing", !Game::KeptResultsQueue.Shrink() && Game::KeptResultsQueue.Capacity == 10);

	// Send again: an empty entry and one sent 11 times dropped, the third
	// sent and written back with one more try.
	NetUtil net;
	WOL::NetUtil = &net;
	std::strcpy(WOL::GameresHost, "results.test");
	WOL::GameresPort = 4005;
	Game::KeptResults * const empty = Entry(0, 0, 0);
	Game::KeptResults * const tired = Entry(11, 5, 't');
	Game::KeptResults * const good = Entry(2, 4, 'g');
	Game::KeptResults * const later = Entry(0, 3, 'l');
	Make_Queue(30, {empty, tired, good, later});
	Game::Send_First_Results();
	Check("send again: one send of the third entry's four bytes to the results server",
		net.Calls.size() == 1 && net.Calls[0].Host == "results.test" && net.Calls[0].Port == 4005
			&& net.Calls[0].Data == std::vector<unsigned char>(4, 'g'));
	Check("send again: two dropped, the block shrunk on each (30 to 15 at 3 left, 15 to 10 at 2)",
		Game::KeptResultsQueue.Count == 2 && Game::KeptResultsQueue.Capacity == 10);
	Check("send again: the entry written back first with Tries 3, the next behind it",
		Game::KeptResultsQueue.Items[0].Tries == 3 && Game::KeptResultsQueue.Items[0].Size == 4
			&& Game::KeptResultsQueue.Items[0].Data[3] == 'g' && Game::KeptResultsQueue.Items[1].Size == 3
			&& Game::KeptResultsQueue.Items[1].Data[0] == 'l');

	// Drop: the first removed, the rest moved up; at 1 left in 10 the
	// block does not get smaller (10 is the least).
	Game::Drop_First_Results();
	Check("drop: the later entry first now", Game::KeptResultsQueue.Count == 1 && Game::KeptResultsQueue.Items[0].Size == 3
		&& Game::KeptResultsQueue.Items[0].Data[2] == 'l' && Game::KeptResultsQueue.Capacity == 10);

	// Without the online object nothing is sent and nothing written back.
	WOL::NetUtil = nullptr;
	Game::Send_First_Results();
	Check("send again without NetUtil: nothing", net.Calls.size() == 1 && Game::KeptResultsQueue.Items[0].Tries == 0
		&& Game::KeptResultsQueue.Count == 1);
	WOL::NetUtil = &net;

	// An entry too big (a size above 0x8000) is dropped like an empty one;
	// the queue runs out: nothing sent.
	Game::KeptResults * const huge = Entry(0, 0x9000, 0);
	Make_Queue(10, {huge});
	Game::Send_First_Results();
	Check("send again: a size above 0x8000 counts as empty, dropped, nothing left to send",
		net.Calls.size() == 1 && Game::KeptResultsQueue.Count == 0);
	Game::Drop_First_Results();
	Check("drop on an empty queue: nothing", Game::KeptResultsQueue.Count == 0);
	Game::Send_First_Results();
	Check("send again on an empty queue: nothing", net.Calls.size() == 1);
	WOL::NetUtil = nullptr;
	Empty_Queue();
	delete empty;
	delete tired;
	delete good;
	delete later;
	delete huge;
}

} // namespace

int main()
{
	// Into this test's own directory (the game's file is made there).
	mkdir("w19u_statistics_test.d", 0755);
	if (chdir("w19u_statistics_test.d") != 0) {
		std::printf("cannot enter the test directory\n");
		return 1;
	}
	{
		int const handle = open("game.exe", O_WRONLY | O_CREAT | O_TRUNC, 0644);
		Check("the game's file made", handle >= 0 && write(handle, "MZ", 2) == 2);
		struct timespec times[2];
		times[0].tv_sec = 1000000000;
		times[0].tv_nsec = 0;
		times[1] = times[0];
		Check("the game's file's time set", futimens(handle, times) == 0);
		close(handle);
	}

	TestProfileCounters();
	TestQueue();

	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(99u);

	// The countries.
	auto * const america = new HouseTypeClass;
	america->ArrayIndex = 5;
	auto * const russia = new HouseTypeClass;
	russia->ArrayIndex = 9;

	// The houses: zed (the host), a computer house, Bob (defeated; this
	// player), the observer, amy (gave up).
	auto Make_House = [](char const * name, HouseTypeClass * country, bool human) {
		auto * const house = new HouseClass;
		std::strcpy(house->PlainName, name);
		house->Type = country;
		house->IsHumanPlayer = human;
		return house;
	};
	HouseClass * const zed = Make_House("zed", america, true);
	HouseClass * const computer = Make_House("comp", russia, false);
	HouseClass * const bob = Make_House("Bob", russia, true);
	HouseClass * const watcher = Make_House("watcher", america, true);
	HouseClass * const amy = Make_House("amy", america, true);
	zed->SideIndex = 1;
	zed->ColorSchemeIndex = 3;
	zed->Balance = 700;
	bob->SideIndex = 0;
	bob->ColorSchemeIndex = 6;
	bob->Balance = 25;
	bob->Defeated = true;
	amy->SideIndex = 2;
	amy->ColorSchemeIndex = 1;
	amy->IsGiverUpper = true;
	HouseClass * houses[] = {zed, computer, bob, watcher, amy};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 5;
	HouseClass::Observer = watcher;
	HouseClass::CurrentPlayer = bob;

	// zed's counters: built 3 of infantry 2, 1 of vehicle 4, 2 of aircraft
	// 0, none of buildings; destroyed 2 of vehicle 5; captured 1 of
	// building 3; collected 1 crate of kind 0.
	zed->BuiltInfantryTypes.PopulateUnitCount(8);
	zed->BuiltUnitTypes.PopulateUnitCount(8);
	zed->BuiltAircraftTypes.PopulateUnitCount(8);
	zed->BuiltBuildingTypes.PopulateUnitCount(12);
	for (int i = 0; i < 3; ++i) {
		zed->BuiltInfantryTypes.IncrementUnitCount(2);
	}
	zed->BuiltUnitTypes.IncrementUnitCount(4);
	zed->BuiltAircraftTypes.IncrementUnitCount(0);
	zed->BuiltAircraftTypes.IncrementUnitCount(0);
	zed->KilledUnitTypes.PopulateUnitCount(8);
	zed->KilledUnitTypes.IncrementUnitCount(5);
	zed->KilledUnitTypes.IncrementUnitCount(5);
	zed->KilledInfantryTypes.PopulateUnitCount(8);
	zed->KilledAircraftTypes.PopulateUnitCount(8);
	zed->KilledBuildingTypes.PopulateUnitCount(8);
	zed->CapturedBuildings.PopulateUnitCount(4);
	zed->CapturedBuildings.IncrementUnitCount(3);
	zed->CollectedCrates.PopulateUnitCount(4);
	zed->CollectedCrates.IncrementUnitCount(0);
	// The others' counters hold nothing (fields of no bytes).
	for (HouseClass * const house : {bob, amy}) {
		for (UnitTrackerClass * tracker : {&house->BuiltInfantryTypes, &house->BuiltUnitTypes, &house->BuiltAircraftTypes,
			     &house->BuiltBuildingTypes, &house->KilledInfantryTypes, &house->KilledUnitTypes,
			     &house->KilledAircraftTypes, &house->KilledBuildingTypes, &house->CapturedBuildings,
			     &house->CollectedCrates}) {
			tracker->PopulateUnitCount(4);
		}
	}

	// What zed has left: two vehicles of type 4 and one of type 6 (bob's
	// vehicle of type 1 is not zed's), a soldier of type 2 and a civilian
	// of type 7, an aircraft of type 3, two buildings of type 10.
	auto * const tankType = new UnitTypeClass;
	tankType->ArrayIndex = 4;
	auto * const jeepType = new UnitTypeClass;
	jeepType->ArrayIndex = 6;
	auto * const bobsType = new UnitTypeClass;
	bobsType->ArrayIndex = 1;
	auto * const soldierType = new InfantryTypeClass;
	soldierType->ArrayIndex = 2;
	auto * const civilianType = new InfantryTypeClass;
	civilianType->ArrayIndex = 7;
	civilianType->Civilian = true;
	auto * const planeType = new AircraftTypeClass;
	planeType->ArrayIndex = 3;
	auto * const plantType = new BuildingTypeClass;
	plantType->ArrayIndex = 10;
	auto Unit = [](HouseClass * owner, UnitTypeClass * type) {
		auto * const unit = new FakeUnit;
		unit->Owner = owner;
		unit->Type = type;
		return static_cast<UnitClass *>(unit);
	};
	UnitClass * units[] = {Unit(zed, tankType), Unit(bob, bobsType), Unit(zed, jeepType), Unit(zed, tankType)};
	auto * const soldier = new FakeInfantry;
	soldier->Owner = zed;
	soldier->Type = soldierType;
	auto * const civilian = new FakeInfantry;
	civilian->Owner = zed;
	civilian->Type = civilianType;
	InfantryClass * infantry[] = {soldier, civilian};
	auto * const plane = new FakeAircraft;
	plane->Owner = zed;
	plane->Type = planeType;
	AircraftClass * aircraft[] = {plane};
	auto * const plantA = new FakeBuilding;
	plantA->Type = plantType;
	auto * const plantB = new FakeBuilding;
	plantB->Type = plantType;
	BuildingClass * zedsBuildings[] = {plantA, plantB};
	Lent<UnitClass *> lentUnits(UnitClass::Array, units, 4);
	Lent<InfantryClass *> lentInfantry(InfantryClass::Array, infantry, 2);
	Lent<AircraftClass *> lentAircraft(AircraftClass::Array, aircraft, 1);
	Lent<BuildingClass *> lentBuildings(zed->Buildings, zedsBuildings, 2);

	// The session and the service.
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.unknown_0C = 3; // a world domination game
	session.unknown_08 = 77;
	session.SawCompletion = true;
	session.OutOfSync = false;
	Mode mode;
	session.MPGameMode = &mode;
	std::strcpy(session.ScenarioFilename, "TOUR01.MAP");
	session.Config.Money = 10000;
	session.Config.ShortGame = true;
	session.Config.SWAllowed = false;
	session.Config.MPModeIndex = 3;
	session.Config.BuildOffAlly = true;
	session.Config.MCVRedeploy = false;
	session.Config.Bases = true;
	session.Config.Crates = true;
	session.Config.AIPlayers = 2;
	session.Config.UnitCount = 5;
	WOL::WOLGameID = 0x01020304;
	WOL::ResultsSKU = 0x2100;
	WOL::GameStockKeepingUnit = 0x2300;
	WOL::Tournament = 1;
	WOL::PingsAsked = 5;
	WOL::PingsAnswered = 3;
	WOL::PlanetWestwoodStartTime = 1234567;
	std::strcpy(WOL::HostName, "ZED");
	std::strcpy(WOL::PlayerName, "bob");
	std::strcpy(WOL::GameresHost, "results.test");
	WOL::GameresPort = 4005;
	std::strcpy(WOL::AltGameresHost, "ladder.test");
	WOL::AltGameresPort = 4006;
	Game::GameDuration = 7200; // 120 seconds
	Unsorted::CurrentFrame = 1800;
	GameOptionsClass::Instance.GameSpeed = 4;
	CPU::Family = 0xF5; // signed: -11
	NetUtil net;
	WOL::NetUtil = &net;
	Draw draw;
	Platform::DirectDraw = &draw;
	Platform::ModuleFileNameHandler = ModuleName;
	Platform::TotalPhysicalMemoryHandler = Memory;
	Game::StatisticsSent = false;
	Empty_Queue();

	Platform::QueryPerformanceFrequencyHandler = Frequency;
	Platform::QueryPerformanceCounterHandler = Counter;
	Platform::ProcessorShim const savedProcessor = Platform::Processor;
	Platform::Processor.TimeStamp = Stamp;
	// The profile: kept under "Bob", section [bob] (lowercased).
	InitialValues::g_b73e40 = "Bob";
	Write_File("wolinfoMD.ini", "[bob]\nServer=west\nLocale=3\nLocaleVerified=yes\nCountry=2\nColor=5\nRank=10\n"
		"Points=900\nWins=4\nLosses=6\nDisconnects=1\nMatchByRes=no\nUpdateTime=10:00\nUpdateDate=2003-01-02\n");

	// --- A world domination game, seen to its end, sent from Bob. ---
	Game::SendStatisticsPacket(false);
	char version[64];
	std::snprintf(version, sizeof version, "V%s", VersionClass::Instance.Version_Name());

	Check("one send to the results server", net.Calls.size() == 1 && net.Calls[0].Host == "results.test"
		&& net.Calls[0].Port == 4005 && static_cast<int>(net.Calls[0].Data.size()) == Game::StatisticsPacketSize);
	Check("statistics sent", Game::StatisticsSent);
	{
		INIClass back;
		RawFileClass file("wolinfoMD.ini");
		back.Load(file, false);
		char server[16] = {};
		back.ReadString("bob", "Server", "", server, sizeof server);
		Check("the profile: Bob (defeated) lost one more, saved under the profile's name, the rest kept",
			back.ReadInteger("bob", "Losses", 0) == 7 && back.ReadInteger("bob", "Wins", 0) == 4
				&& back.ReadInteger("bob", "Disconnects", 0) == 1 && back.ReadInteger("bob", "Rank", 0) == 10
				&& back.ReadInteger("bob", "Points", 0) == 900 && std::strcmp(server, "west") == 0
				&& back.ReadBool("bob", "LocaleVerified", false) && !back.ReadBool("bob", "MatchByRes", true));
	}
	Check("the processor's speed asked once (the sender only): one QueryPerformanceFrequency", frequencies == 1);
	Check("GetCaps asked once with the size 0x13C and no emulation caps", draw.Calls == 1 && draw.SizeGiven == 0x13C && !draw.HelGiven);
	Check("the wire form kept: Tries 0, its length and bytes, in a block of 10",
		Game::KeptResultsQueue.Count == 1 && Game::KeptResultsQueue.Capacity == 10
			&& Game::KeptResultsQueue.Items[0].Tries == 0 && Game::KeptResultsQueue.Items[0].Size == Game::StatisticsPacketSize
			&& std::memcmp(Game::KeptResultsQueue.Items[0].Data, net.Calls[0].Data.data(), net.Calls[0].Data.size()) == 0);

	{
		Fields const fields(net.Calls[0].Data);
		// The players: amy, Bob, zed by name; zed (the host) swapped first:
		// zed, Bob, amy. Bob is this player: 1.
		std::string const expected = std::string("IDNO WDTT GSKU TRNY OOSY FINI DURA CRED SHRT SUPR MODE BAMR BASE CRAT AIPL UNIT ")
			+ "SCEN PNGS PNGR PLRS SPID TIME AFPS SPED VERS DATE ACCO " + Player_Tags('0', false, false)
			+ Player_Tags('1', true, true) + Player_Tags('2', false, false);
		Check("the tags in order (no BROK for kind 3)", fields.Tags() == expected);
		if (fields.Tags() != expected) {
			std::printf("got %s\n", fields.Tags().c_str());
		}
		Check("IDNO the game's number", fields.Is("IDNO", DWORD, 0x01020304));
		Check("WDTT (LONG) the session's unknown_08", fields.Is("WDTT", LONG, 77));
		Check("GSKU the game's product number (world domination, flag clear)", fields.Is("GSKU", DWORD, 0x2300));
		Check("TRNY the tournament kind", fields.Is("TRNY", DWORD, 1));
		Check("OOSY 0, FINI 1 (bytes)", fields.Byte("OOSY", 0) && fields.Byte("FINI", 1));
		Check("DURA 120 seconds", fields.Is("DURA", DWORD, 120));
		Check("CRED, SHRT, SUPR, MODE", fields.Is("CRED", DWORD, 10000) && fields.Is("SHRT", DWORD, 1)
			&& fields.Is("SUPR", DWORD, 0) && fields.Is("MODE", DWORD, 3));
		Check("BAMR build-off-ally * 2", fields.Is("BAMR", DWORD, 2));
		Check("BASE (byte), CRAT, AIPL, UNIT", fields.Byte("BASE", 1) && fields.Is("CRAT", DWORD, 1)
			&& fields.Is("AIPL", DWORD, 2) && fields.Is("UNIT", DWORD, 5));
		Check("SCEN the scenario's file", fields.Text("SCEN", "TOUR01.MAP"));
		Check("PNGS, PNGR", fields.Is("PNGS", DWORD, 5) && fields.Is("PNGR", DWORD, 3));
		Check("PLRS 3, SPID 1", fields.Is("PLRS", DWORD, 3) && fields.Is("SPID", DWORD, 1));
		Check("TIME (LONG)", fields.Is("TIME", LONG, 1234567));
		Check("AFPS 1800 / 120", fields.Is("AFPS", DWORD, 15));
		Check("SPED the game speed", fields.Is("SPED", DWORD, 4));
		Check("VERS", fields.Text("VERS", version));
		FieldClass const * const date = fields.Find("DATE");
		unsigned char const stamp[8] = {0x44, 0xFF, 0x80, 0x00, 0x01, 0xC1, 0x38, 0xD1};
		Check("DATE the file's FILETIME, each word in network order", date != nullptr
			&& date->DataType == FieldClass::TYPE_CUSTOM && date->Size == 8 && std::memcmp(date->Data, stamp, 8) == 0);
		Check("ACCO the game mode's slot 46", fields.Is("ACCO", DWORD, 42));

		// zed (0): the host, still in.
		Check("NAM0 zed", fields.Text("NAM0", "zed"));
		Check("IPA0, CID0 0 (not declared: NEEDS)", fields.Is("IPA0", DWORD, 0) && fields.Is("CID0", DWORD, 0));
		Check("SID0, TID0 the index (tournament kind 1)", fields.Is("SID0", DWORD, 1) && fields.Is("TID0", DWORD, 0));
		Check("CMP0 0x100 still in", fields.Is("CMP0", DWORD, 0x100));
		Check("LCN0 0 (byte)", fields.Byte("LCN0", 0));
		Check("COL0, CTY0 (+0xB8), CRD0 (LONG)", fields.Is("COL0", DWORD, 3) && fields.Is("CTY0", DWORD, 5)
			&& fields.Is("CRD0", LONG, 700));
		Check("INB0 3 of type 2", fields.Counters("INB0", {0, 0, 3}));
		Check("UNB0 1 of type 4", fields.Counters("UNB0", {0, 0, 0, 0, 1}));
		Check("PLB0 2 of type 0", fields.Counters("PLB0", {2}));
		Check("BLB0 none: no bytes", fields.Counters("BLB0", {}));
		Check("INL0 the soldier, not the civilian", fields.Counters("INL0", {0, 0, 1}));
		Check("UNL0 two of type 4 and one of 6 (not Bob's)", fields.Counters("UNL0", {0, 0, 0, 0, 2, 0, 1}));
		Check("PLL0 the aircraft of type 3", fields.Counters("PLL0", {0, 0, 0, 1}));
		Check("BLL0 the two buildings of type 10", fields.Counters("BLL0", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2}));
		Check("INK0, PLK0, BLK0 none; UNK0 2 of type 5", fields.Counters("INK0", {}) && fields.Counters("PLK0", {})
			&& fields.Counters("BLK0", {}) && fields.Counters("UNK0", {0, 0, 0, 0, 0, 2}));
		Check("BLC0 1 of type 3, CRA0 1 of kind 0", fields.Counters("BLC0", {0, 0, 0, 1}) && fields.Counters("CRA0", {1}));
		Check("HRV0 0 (not declared: NEEDS)", fields.Is("HRV0", DWORD, 0));
		Check("CPT0, CPS0, MEM0, VID0 -1 (LONG): not the sender", fields.Is("CPT0", LONG, 0xFFFFFFFFu)
			&& fields.Is("CPS0", LONG, 0xFFFFFFFFu) && fields.Is("MEM0", LONG, 0xFFFFFFFFu) && fields.Is("VID0", LONG, 0xFFFFFFFFu));

		// Bob (1): defeated, the sender.
		Check("NAM1 Bob, SID1, TID1, COL1, CTY1, CRD1", fields.Text("NAM1", "Bob") && fields.Is("SID1", DWORD, 0)
			&& fields.Is("TID1", DWORD, 1) && fields.Is("COL1", DWORD, 6) && fields.Is("CTY1", DWORD, 9) && fields.Is("CRD1", LONG, 25));
		Check("CMP1 0x200 defeated", fields.Is("CMP1", DWORD, 0x200));
		Check("CPT1 the family -11 sign-extended (DWORD)", fields.Is("CPT1", DWORD, 0xFFFFFFF5u));
		Check("CPS1 the speed, MEM1 the memory (LONG)", fields.Is("CPS1", LONG, 2400) && fields.Is("MEM1", LONG, 0x1F000000));
		Check("VID1 0x07F00001 rounded up to a megabyte (LONG)", fields.Is("VID1", LONG, 0x08000000));
		Check("Bob's counters: none but his vehicle of type 1 left", fields.Counters("INB1", {})
			&& fields.Counters("UNL1", {0, 1}) && fields.Counters("CRA1", {}));

		// amy (2): gave up.
		Check("NAM2 amy, CMP2 0x210 gave up, TID2 2", fields.Text("NAM2", "amy") && fields.Is("CMP2", DWORD, 0x210)
			&& fields.Is("TID2", DWORD, 2));
	}
	Check("zed's built counters now hold what it has left, in network order (quirk kept)",
		zed->BuiltUnitTypes.InNetworkFormat && zed->BuiltUnitTypes.GetArray()[4] == static_cast<int>(Platform_SwapBytes32(2))
			&& zed->BuiltInfantryTypes.GetArray()[2] == static_cast<int>(Platform_SwapBytes32(1)));
	Check("zed's destroyed counters left in network order", zed->KilledUnitTypes.InNetworkFormat
		&& zed->KilledUnitTypes.GetArray()[5] == static_cast<int>(Platform_SwapBytes32(2)));

	// --- The flag set: the alternate server, the plain product number;
	// the tournament ended (0) before the profile would be looked at. ---
	net.Calls.clear();
	unlink("wolinfoMD.ini"); // a load would make it again
	Game::SendStatisticsPacket(true);
	Check("flag: sent to the alternate server", net.Calls.size() == 1 && net.Calls[0].Host == "ladder.test"
		&& net.Calls[0].Port == 4006);
	Check("flag: the tournament ended, the profile not loaded (no file made)", WOL::Tournament == 0
		&& access("wolinfoMD.ini", F_OK) != 0);
	{
		Fields const fields(net.Calls[0].Data);
		Check("flag: GSKU the results' product number, TRNY still 1", fields.Is("GSKU", DWORD, 0x2100) && fields.Is("TRNY", DWORD, 1));
	}
	Check("flag: kept second", Game::KeptResultsQueue.Count == 2);

	// --- Not seen to the end, out of sync, kind 1 (BROK 2), a tournament
	// of kind 2 (TID the team), no game mode, under a second, GetCaps
	// failing (no VID for the sender), no online object (not sent, kept). ---
	session.unknown_0C = 1;
	session.SawCompletion = false;
	session.OutOfSync = true;
	session.MPGameMode = nullptr;
	WOL::Tournament = 2;
	Game::GameDuration = 59;
	draw.Fail = true;
	WOL::NetUtil = nullptr;
	Game::StatisticsSent = false;
	Game::SendStatisticsPacket(false);
	Check("no NetUtil: kept third, statistics sent", Game::KeptResultsQueue.Count == 3 && Game::StatisticsSent);
	{
		std::vector<unsigned char> const data(Game::KeptResultsQueue.Items[2].Data,
			Game::KeptResultsQueue.Items[2].Data + Game::KeptResultsQueue.Items[2].Size);
		Fields const fields(data);
		std::string const expected = std::string("IDNO GSKU TRNY OOSY FINI DURA CRED SHRT SUPR MODE BAMR BASE CRAT AIPL UNIT ")
			+ "SCEN PNGS PNGR PLRS SPID TIME AFPS SPED VERS DATE BROK " + Player_Tags('0', false, false)
			+ Player_Tags('1', true, false) + Player_Tags('2', false, false);
		Check("kind 1: no WDTT, BROK, no ACCO, no VID1", fields.Tags() == expected);
		if (fields.Tags() != expected) {
			std::printf("got %s\n", fields.Tags().c_str());
		}
		Check("kind 1: GSKU the results' number, OOSY 1, FINI 0", fields.Is("GSKU", DWORD, 0x2100)
			&& fields.Byte("OOSY", 1) && fields.Byte("FINI", 0));
		Check("BROK 2 for kind 1", fields.Is("BROK", DWORD, 2));
		Check("AFPS (LONG) 0 for a game under a second; DURA 0", fields.Is("AFPS", LONG, 0) && fields.Is("DURA", DWORD, 0));
		Check("CMP 8 for everyone: not seen to the end", fields.Is("CMP0", DWORD, 8) && fields.Is("CMP1", DWORD, 8)
			&& fields.Is("CMP2", DWORD, 8));
		Check("TID the tournament team (0: not declared)", fields.Is("TID1", DWORD, 0) && fields.Is("TID2", DWORD, 0));
		Check("zed has what it has left as built now", fields.Counters("INB0", {0, 0, 1}) && fields.Counters("UNB0", {0, 0, 0, 0, 2, 0, 1}));
	}

	// The vector grows by doubling: ten entries in a block of ten make 20.
	{
		std::vector<Game::KeptResults const *> entries;
		std::vector<Game::KeptResults *> owned;
		for (int i = 0; i < 10; ++i) {
			owned.push_back(Entry(i, 1, static_cast<char>('a' + i)));
			entries.push_back(owned.back());
		}
		Make_Queue(10, entries);
		session.unknown_0C = 2;
		Game::SendStatisticsPacket(false);
		Check("growth: the block doubled to 20, the ten kept, the new one 11th",
			Game::KeptResultsQueue.Count == 11 && Game::KeptResultsQueue.Capacity == 20
				&& Game::KeptResultsQueue.Items[0].Data[0] == 'a' && Game::KeptResultsQueue.Items[9].Tries == 9
				&& Game::KeptResultsQueue.Items[9].Data[0] == 'j' && Game::KeptResultsQueue.Items[10].Size == Game::StatisticsPacketSize);
		std::vector<unsigned char> const data(Game::KeptResultsQueue.Items[10].Data,
			Game::KeptResultsQueue.Items[10].Data + Game::KeptResultsQueue.Items[10].Size);
		Fields const fields(data);
		Check("BROK 4 for kind 2", fields.Is("BROK", DWORD, 4));
		for (Game::KeptResults * entry : owned) {
			delete entry;
		}
	}
	session.unknown_0C = 4;
	Game::SendStatisticsPacket(false);
	{
		std::vector<unsigned char> const data(Game::KeptResultsQueue.Items[11].Data,
			Game::KeptResultsQueue.Items[11].Data + Game::KeptResultsQueue.Items[11].Size);
		Fields const fields(data);
		Check("BROK 1 for kind 4", fields.Is("BROK", DWORD, 1));
	}

	// --- An observer watching from this computer: nothing at all. ---
	HouseClass::CurrentPlayer = watcher;
	Game::StatisticsSent = false;
	int const kept = Game::KeptResultsQueue.Count;
	Game::SendStatisticsPacket(false);
	Check("observer: nothing kept, nothing marked", Game::KeptResultsQueue.Count == kept && !Game::StatisticsSent);

	Empty_Queue();
	WOL::NetUtil = nullptr;
	Platform::DirectDraw = nullptr;
	Platform::ModuleFileNameHandler = nullptr;
	Platform::TotalPhysicalMemoryHandler = nullptr;
	Platform::QueryPerformanceFrequencyHandler = nullptr;
	Platform::QueryPerformanceCounterHandler = nullptr;
	Platform::Processor = savedProcessor;
	InitialValues::g_b73e40.ReleaseBuffer();
	unlink("wolinfoMD.ini");
	session.MPGameMode = nullptr;
	HouseClass::Observer = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	unlink("game.exe");

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
