// VERIFIES 0x5106E0 (VectorClass<AngerStruct>::VectorClass(int, AngerStruct *))
// VERIFIES 0x510780 (VectorClass<ScoutStruct>::VectorClass(int, ScoutStruct *))
// VERIFIES 0x5D89F0 (VectorClass<MPGameModeClass *>::VectorClass(int, MPGameModeClass * *))
// VERIFIES 0x5D8950 (VectorClass<UnitTypeClass *>::VectorClass(int, UnitTypeClass * *))
// VERIFIES 0x5C59E0 (VectorClass<MPlayerScoreType *>::VectorClass(int, MPlayerScoreType * *))
// VERIFIES 0x5C5A30 (VectorClass<NodeNameType *>::VectorClass(int, NodeNameType * *))
// VERIFIES 0x5105F0 (VectorClass<IConnectionPoint *>::VectorClass(int, IConnectionPoint * *))
// VERIFIES 0x538B30 (VectorClass<CCINIClass *>::VectorClass(int, CCINIClass * *))
// VERIFIES 0x54A850 (VectorClass<unsigned short *>::VectorClass(int, unsigned short * *))
// VERIFIES 0x54EBF0 (VectorClass<Kamikaze::KamikazeControl *>::VectorClass(int, Kamikaze::KamikazeControl * *))
// VERIFIES 0x55BB40 (VectorClass<TeamClass *>::VectorClass(int, TeamClass * *))
// VERIFIES 0x5C5A80 (VectorClass<CoopCampaignClass *>::VectorClass(int, CoopCampaignClass * *))
// VERIFIES 0x5D89A0 (VectorClass<InfantryTypeClass *>::VectorClass(int, InfantryTypeClass * *))
// VERIFIES 0x5EF0B0 (VectorClass<MultiMission const *>::VectorClass(int, MultiMission const * *))
// VERIFIES 0x513560 (DynamicVectorClass<AircraftTypeClass const *>::DynamicVectorClass(int, AircraftTypeClass const * *))
// VERIFIES 0x5D86D0 (DynamicVectorClass<MPGameModeClass *>::DynamicVectorClass(int, MPGameModeClass * *))
// VERIFIES 0x58AFF0 (VectorClass<HashObject<unsigned int, unsigned int>>::VectorClass(int, HashObject<unsigned int, unsigned int> *))
// VERIFIES 0x5BEA30 (DynamicVectorClass<HashObject<unsigned int, unsigned int>>::DynamicVectorClass(int, HashObject<unsigned int, unsigned int> *))
// VERIFIES 0x58ADB0 (VectorClass<ZoneConnectionClass>::VectorClass(int, ZoneConnectionClass *))
// VERIFIES 0x58B070 (VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::VectorClass(int, HashObject<unsigned int, SubzoneConnectionStruct> *))
// VERIFIES 0x5BBEE0 (ModemRegistryEntry::~ModemRegistryEntry)
//
// Wave 17b (middle range). Expected values by hand from the pseudocode:
// the two house vectors build their elements as zeroes in a caller's
// buffer too, the zone connections with their constructor, the subzone
// buckets only their values (the keys stay); the pointer and plain vectors
// leave a caller's buffer as it is, and the DynamicVectorClass ones count
// no items and grow by 10. The
// modem's destructor frees its strings in field order; the test's own
// operator delete records what is freed.
#include "house/houseclass.h"
#include "ipx/nullmodemclass.h"
#include "kamikaze/kamikaze.h"
#include "map/mapclass.h"
#include "runtime/hashtable.h"
#include "runtime/vectorclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

class AircraftTypeClass;
class CCINIClass;
class CoopCampaignClass;
class InfantryTypeClass;
class MPGameModeClass;
class MultiMission;
class TeamClass;
class UnitTypeClass;
struct IConnectionPoint;
struct MPlayerScoreType;
struct NodeNameType;

namespace {

bool Recording = false;
void * Freed[16] = {};
int FreedCount = 0;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * pointer) noexcept
{
	if (Recording && pointer != nullptr && FreedCount < 16) {
		Freed[FreedCount++] = pointer;
	}
	std::free(pointer);
}

void operator delete(void * pointer, std::size_t) noexcept
{
	::operator delete(pointer);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestHouseVectors()
{
	// A caller's buffer, every byte 0xAB first: both fields zeroed.
	AngerStruct anger[3];
	std::memset(static_cast<void *>(anger), 0xAB, sizeof(anger));
	{
		VectorClass<AngerStruct> lent(3, anger);
		Check("anger: lent", lent.Items == anger && lent.Capacity == 3 && lent.IsInitialized && !lent.IsAllocated);
		bool zero = true;
		for (AngerStruct const & entry : anger) {
			zero = zero && entry.House == nullptr && entry.AngerLevel == 0;
		}
		Check("anger: built as zeroes", zero);
	}
	{
		VectorClass<AngerStruct> own(4, nullptr);
		Check("anger: its own", own.Items != nullptr && own.Capacity == 4 && own.IsAllocated
			&& own.Items[3].House == nullptr && own.Items[3].AngerLevel == 0);
	}
	{
		// Nothing for no capacity: the buffer as it was.
		std::memset(static_cast<void *>(anger), 0xAB, sizeof(anger));
		VectorClass<AngerStruct> none(0, anger);
		unsigned char first = 0;
		std::memcpy(&first, &anger[0], 1);
		Check("anger: none", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated && first == 0xAB);
	}
	ScoutStruct scouts[2];
	std::memset(static_cast<void *>(scouts), 0xAB, sizeof(scouts));
	{
		DynamicVectorClass<ScoutStruct> lent(2, scouts);
		Check("scout: lent", lent.Items == scouts && lent.Capacity == 2 && !lent.IsAllocated && lent.Count == 0
			&& scouts[0].House == nullptr && !scouts[0].IsPreferred && scouts[1].House == nullptr
			&& !scouts[1].IsPreferred);
	}
	{
		VectorClass<ScoutStruct> own(2, nullptr);
		Check("scout: its own", own.Items != nullptr && own.IsAllocated && own.Items[1].House == nullptr
			&& !own.Items[1].IsPreferred);
	}
}

template<class T>
void TestPointerVector(char const * name)
{
	T block[2] = {reinterpret_cast<T>(0x1234), reinterpret_cast<T>(0x5678)};
	VectorClass<T> lent(2, block);
	VectorClass<T> own(3, nullptr);
	VectorClass<T> none(0, nullptr);
	char what[96];
	std::snprintf(what, sizeof(what), "%s: lent, untouched", name);
	Check(what, lent.Items == block && lent.Capacity == 2 && lent.IsInitialized && !lent.IsAllocated
		&& block[0] == reinterpret_cast<T>(0x1234) && block[1] == reinterpret_cast<T>(0x5678));
	std::snprintf(what, sizeof(what), "%s: its own", name);
	Check(what, own.Items != nullptr && own.Capacity == 3 && own.IsAllocated);
	std::snprintf(what, sizeof(what), "%s: none", name);
	Check(what, none.Items == nullptr && none.Capacity == 0 && none.IsInitialized && !none.IsAllocated);
}

template<class T>
void TestDynamicPointerVector(char const * name)
{
	T block[2] = {reinterpret_cast<T>(0x1234), reinterpret_cast<T>(0x5678)};
	DynamicVectorClass<T> lent(2, block);
	DynamicVectorClass<T> own(3, nullptr);
	char what[96];
	std::snprintf(what, sizeof(what), "%s: dynamic, lent", name);
	Check(what, lent.Items == block && lent.Capacity == 2 && !lent.IsAllocated && lent.Count == 0
		&& lent.CapacityIncrement == 10 && block[1] == reinterpret_cast<T>(0x5678));
	std::snprintf(what, sizeof(what), "%s: dynamic, its own", name);
	Check(what, own.Items != nullptr && own.Capacity == 3 && own.IsAllocated && own.Count == 0
		&& own.CapacityIncrement == 10);
}

void TestZoneVectors()
{
	// The zone connections: every element built (cells 0,0, flag clear,
	// -1 at +0x0C), the caller's buffer as well.
	alignas(ZoneConnectionClass) unsigned char raw[3 * sizeof(ZoneConnectionClass)];
	std::memset(raw, 0xAB, sizeof(raw));
	ZoneConnectionClass * const zones = reinterpret_cast<ZoneConnectionClass *>(raw);
	{
		VectorClass<ZoneConnectionClass> lent(3, zones);
		bool built = lent.Items == zones && !lent.IsAllocated;
		for (int i = 0; i < 3; ++i) {
			built = built && zones[i].FromMapCoords.X == 0 && zones[i].FromMapCoords.Y == 0
				&& zones[i].ToMapCoords.X == 0 && zones[i].ToMapCoords.Y == 0 && !zones[i].unknown_bool_08
				&& reinterpret_cast<std::intptr_t>(zones[i].Cell) == -1;
		}
		Check("zones: lent, built", built);
	}
	{
		VectorClass<ZoneConnectionClass> own(2, nullptr);
		Check("zones: its own", own.Items != nullptr && own.IsAllocated && own.Capacity == 2
			&& reinterpret_cast<std::intptr_t>(own.Items[1].Cell) == -1 && own.Items[1].ToMapCoords.Y == 0);
	}

	// The subzone buckets: values {0, 0}, keys as they were.
	using Subzone = HashObject<unsigned, SubzoneConnectionStruct>;
	Subzone buckets[2];
	std::memset(static_cast<void *>(buckets), 0xAB, sizeof(buckets));
	{
		VectorClass<Subzone> lent(2, buckets);
		Check("subzones: lent, values built, keys kept", lent.Items == buckets && !lent.IsAllocated
			&& buckets[0].Key == 0xABABABABu && buckets[1].Key == 0xABABABABu && buckets[0].Value.unknown_dword_0 == 0
			&& buckets[0].Value.unknown_byte_4 == 0 && buckets[1].Value.unknown_dword_0 == 0
			&& buckets[1].Value.unknown_byte_4 == 0);
	}
	{
		VectorClass<Subzone> own(4, nullptr);
		Check("subzones: its own", own.Items != nullptr && own.IsAllocated && own.Items[3].Value.unknown_dword_0 == 0
			&& own.Items[3].Value.unknown_byte_4 == 0);
	}

	// The zone table's buckets (two dwords): nothing built.
	using Pair = HashObject<unsigned, unsigned>;
	Pair pairs[2] = {{1, 2}, {3, 4}};
	{
		VectorClass<Pair> lent(2, pairs);
		DynamicVectorClass<Pair> dynamic(2, pairs);
		VectorClass<Pair> own(5, nullptr);
		Check("pairs: lent, untouched", lent.Items == pairs && !lent.IsAllocated && pairs[1].Key == 3
			&& pairs[1].Value == 4);
		Check("pairs: dynamic", dynamic.Items == pairs && dynamic.Count == 0 && dynamic.CapacityIncrement == 10
			&& !dynamic.IsAllocated);
		Check("pairs: its own", own.Items != nullptr && own.IsAllocated && own.Capacity == 5);
	}
}

char * Text(char const * text)
{
	char * const block = static_cast<char *>(::operator new(std::strlen(text) + 1));
	std::strcpy(block, text);
	return block;
}

void TestModemEntry()
{
	// All seven strings: freed in field order, then the block.
	ModemRegistryEntry * entry = new ModemRegistryEntry;
	char * const strings[7] = {Text("Hayes"), Text("COM3"), Text("AT\\N3"), Text("AT\\N0"), Text("AT%C1"),
		Text("AT%C0"), Text("AT&K3")};
	entry->Name = strings[0];
	entry->Port = strings[1];
	entry->ErrorControlOn = strings[2];
	entry->ErrorControlOff = strings[3];
	entry->CompressionOn = strings[4];
	entry->CompressionOff = strings[5];
	entry->FlowControlHard = strings[6];
	FreedCount = 0;
	Recording = true;
	delete entry;
	Recording = false;
	bool inOrder = FreedCount == 8 && Freed[7] == entry;
	for (int i = 0; i < 7 && inOrder; ++i) {
		inOrder = Freed[i] == strings[i];
	}
	Check("modem: the seven strings in order, then the block", inOrder);

	// Only the strings that are there.
	entry = new ModemRegistryEntry;
	char * const port = Text("COM2");
	char * const flow = Text("AT&K3");
	entry->Port = port;
	entry->FlowControlHard = flow;
	FreedCount = 0;
	Recording = true;
	delete entry;
	Recording = false;
	Check("modem: the two there", FreedCount == 3 && Freed[0] == port && Freed[1] == flow && Freed[2] == entry);

	// A fresh one holds nothing.
	ModemRegistryEntry fresh;
	Check("modem: fresh", fresh.Name == nullptr && fresh.Port == nullptr && fresh.ErrorControlOn == nullptr
		&& fresh.FlowControlHard == nullptr);
}

} // namespace

int main()
{
	TestHouseVectors();
	TestPointerVector<MPGameModeClass *>("MPGameModeClass *");
	TestPointerVector<UnitTypeClass *>("UnitTypeClass *");
	TestPointerVector<MPlayerScoreType *>("MPlayerScoreType *");
	TestPointerVector<NodeNameType *>("NodeNameType *");
	TestPointerVector<IConnectionPoint *>("IConnectionPoint *");
	TestPointerVector<CCINIClass *>("CCINIClass *");
	TestPointerVector<unsigned short *>("unsigned short *");
	TestPointerVector<Kamikaze::KamikazeControl *>("KamikazeControl *");
	TestPointerVector<TeamClass *>("TeamClass *");
	TestPointerVector<CoopCampaignClass *>("CoopCampaignClass *");
	TestPointerVector<InfantryTypeClass *>("InfantryTypeClass *");
	TestPointerVector<MultiMission const *>("MultiMission const *");
	TestDynamicPointerVector<AircraftTypeClass const *>("AircraftTypeClass const *");
	TestDynamicPointerVector<MPGameModeClass *>("MPGameModeClass *");
	TestZoneVectors();
	TestModemEntry();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17m_vectorctors: all passed\n");
	return 0;
}
