// The slave manager's save and load (wave 12b, upper range).
// VERIFIES 0x6B1170
// VERIFIES 0x6B1300
//
// Expected values by hand from the disassembly. A saved manager is read
// back into a fresh one; the pointers come back as swizzle requests (the
// swizzle manager nulls them until its Reset, which is not run here).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "game/globals.h"
#include "platform/com.h"
#include "spawn/slavemanagerclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>

using namespace W10a;

namespace {

struct Stream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (FailRead == 0) {
			return static_cast<long>(0x80004005u);
		}
		--FailRead;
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
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
	{
		if (FailWrite == 0) {
			return static_cast<long>(0x80004005u);
		}
		--FailWrite;
		++Writes;
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		return 0;
	}
	unsigned Word(std::size_t at) const
	{
		return static_cast<unsigned>(Bytes[at]) | static_cast<unsigned>(Bytes[at + 1]) << 8
			| static_cast<unsigned>(Bytes[at + 2]) << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int FailRead = 1000;  // reads left before one fails
	int FailWrite = 1000;
	int Writes = 0;
};

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

SlaveControl * Node(std::uintptr_t slave, int state, int start, int clock, int left)
{
	SlaveControl * const node = new SlaveControl;
	node->Slave = Fake<InfantryClass>(slave);
	node->State = state;
	node->RespawnTimer.StartTime = start;
	node->RespawnTimer.Clock = clock;
	node->RespawnTimer.TimeLeft = left;
	return node;
}

void Saved(SlaveManagerClass & manager)
{
	manager.UniqueID = 0x55;
	manager.Owner = Fake<TechnoClass>(0x2000);
	manager.SlaveType = Fake<InfantryTypeClass>(0x3000);
	manager.SlaveCount = 2;
	manager.RegenRate = 7;
	manager.ReloadRate = 8;
	manager.RespawnTimer.StartTime = 5;
	manager.RespawnTimer.Clock = 6;
	manager.RespawnTimer.TimeLeft = 70;
	manager.State = SlaveManagerClass::Working;
	manager.LastScanFrame = 99;
	manager.SlaveNodes.AddItem(Node(0x1000, SlaveControl::Harvesting, 11, 12, 13));
	manager.SlaveNodes.AddItem(Node(0x1100, SlaveControl::Respawning, 21, 22, 23));
}

void TestSave(Stream & stream)
{
	SlaveManagerClass manager;
	Saved(manager);
	manager.Dirty = true;
	CheckIs("save: 0", manager.Save(&stream, 1), 0);
	CheckIs("save: the address, the image, the count, two nodes", static_cast<long long>(stream.Bytes.size()),
		4 + 0x64 + 4 + 2 * 0x14);
	CheckIs("save: five writes (one per node)", stream.Writes, 5);
	Check("save: dirty cleared", !manager.Dirty);
	std::size_t const image = 4;
	Check("save: the image's owner, type, rates, timer, state, scan", stream.Word(image + 0x24) == 0x2000
		&& stream.Word(image + 0x28) == 0x3000 && stream.Word(image + 0x2C) == 2 && stream.Word(image + 0x30) == 7
		&& stream.Word(image + 0x34) == 8 && stream.Word(image + 0x50) == 5 && stream.Word(image + 0x54) == 6
		&& stream.Word(image + 0x58) == 70 && stream.Word(image + 0x5C) == 4 && stream.Word(image + 0x60) == 99);
	Check("save: the image's node count", stream.Word(image + 0x48) == 2);
	std::size_t const after = 4 + 0x64;
	CheckIs("save: the count", stream.Word(after), 2);
	Check("save: the first node", stream.Word(after + 4) == 0x1000 && stream.Word(after + 8) == 3
		&& stream.Word(after + 12) == 11 && stream.Word(after + 16) == 12 && stream.Word(after + 20) == 13);
	Check("save: the second node", stream.Word(after + 24) == 0x1100 && stream.Word(after + 28) == 5
		&& stream.Word(after + 32) == 21 && stream.Word(after + 36) == 22 && stream.Word(after + 40) == 23);

	// A failed node write stops the walk and is answered.
	Stream failing;
	failing.FailWrite = 3; // the address, the image, the count
	SlaveManagerClass other;
	Saved(other);
	Check("save: a failed node write answered", static_cast<int>(other.Save(&failing, 0)) < 0 && failing.Writes == 3);
	// A failed count write: nothing more.
	Stream noCount;
	noCount.FailWrite = 2;
	Check("save: a failed count write answered", static_cast<int>(other.Save(&noCount, 0)) < 0 && noCount.Writes == 2);
	// No nodes: the count write's result.
	Stream empty;
	SlaveManagerClass none;
	CheckIs("save: no nodes, 0", none.Save(&empty, 0), 0);
	CheckIs("save: no nodes, the count 0 written", static_cast<long long>(empty.Word(4 + 0x64)), 0);
}

void TestLoad(Stream const & saved)
{
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance;
	swizzle.Swizzles_New.Clear();
	swizzle.Swizzles_Old.Clear();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 300;

	Stream stream;
	stream.Bytes = saved.Bytes;
	SlaveManagerClass manager;
	CheckIs("load: 0", manager.Load(&stream), 0);
	CheckIs("load: everything read", static_cast<long long>(stream.Position), static_cast<long long>(saved.Bytes.size()));
	Check("load: the image's fields", manager.UniqueID == 0x55 && manager.SlaveCount == 2 && manager.RegenRate == 7
		&& manager.ReloadRate == 8 && manager.State == SlaveManagerClass::Working && manager.LastScanFrame == 99);
	// The loading constructor restarts the respawn timer at 0 frames; its
	// middle word is the saved one.
	Check("load: the respawn timer restarted now", manager.RespawnTimer.StartTime == 300
		&& manager.RespawnTimer.Clock == 6 && manager.RespawnTimer.TimeLeft == 0);
	Check("load: two nodes, increment 10", manager.SlaveNodes.Count == 2 && manager.SlaveNodes.CapacityIncrement == 10);
	SlaveControl * const first = manager.SlaveNodes.Items[0];
	SlaveControl * const second = manager.SlaveNodes.Items[1];
	Check("load: the nodes' saved state and timers", first->State == 3 && first->RespawnTimer.StartTime == 11
		&& first->RespawnTimer.Clock == 12 && first->RespawnTimer.TimeLeft == 13 && second->State == 5
		&& second->RespawnTimer.StartTime == 21 && second->RespawnTimer.TimeLeft == 23);
	// The swizzle manager has nulled each pointer and keeps the request.
	Check("load: the pointers handed over", first->Slave == nullptr && second->Slave == nullptr
		&& manager.Owner == nullptr && manager.SlaveType == nullptr);
	CheckIs("load: four requests", swizzle.Swizzles_Old.Count, 4);
	if (swizzle.Swizzles_Old.Count == 4) {
		SwizzlePointerClass const * const items = swizzle.Swizzles_Old.Items;
		Check("load: the slaves first, then the owner and the type",
			items[0].ID == 0x1000 && items[0].Pointer == &first->Slave
			&& items[1].ID == 0x1100 && items[1].Pointer == &second->Slave
			&& items[2].ID == 0x2000 && items[2].Pointer == &manager.Owner
			&& items[3].ID == 0x3000 && items[3].Pointer == &manager.SlaveType);
	}
	Check("load: here I am", swizzle.Swizzles_New.Count == 1 && swizzle.Swizzles_New.Items[0].ID == saved.Word(0)
		&& swizzle.Swizzles_New.Items[0].Pointer == &manager);
	swizzle.Swizzles_New.Clear();
	swizzle.Swizzles_Old.Clear();

	// A failed node read: answered, no swizzles; the nodes read before it
	// are kept.
	Stream failing;
	failing.Bytes = saved.Bytes;
	failing.FailRead = 4; // the address, the image, the count, the first node
	SlaveManagerClass partial;
	Check("load: a failed node read answered", static_cast<int>(partial.Load(&failing)) < 0);
	Check("load: one node kept, nothing swizzled", partial.SlaveNodes.Count == 1 && swizzle.Swizzles_Old.Count == 0
		&& partial.Owner == Fake<TechnoClass>(0x2000));
	partial.Owner = nullptr;
	partial.SlaveType = nullptr;
	partial.SlaveNodes.Items[0]->Slave = nullptr;
	swizzle.Swizzles_New.Clear();

	// A failed count read: the vector made empty, the timer restarted.
	Stream noCount;
	noCount.Bytes = saved.Bytes;
	noCount.FailRead = 2;
	SlaveManagerClass empty;
	Check("load: a failed count read answered", static_cast<int>(empty.Load(&noCount)) < 0
		&& empty.SlaveNodes.Count == 0 && empty.RespawnTimer.StartTime == 300 && empty.UniqueID == 0x55);
	empty.Owner = nullptr;
	empty.SlaveType = nullptr;
	swizzle.Swizzles_New.Clear();

	// Internal_Load's error: nothing else happens.
	Stream broken;
	broken.FailRead = 0;
	SlaveManagerClass untouched;
	untouched.RespawnTimer.StartTime = 9;
	Check("load: a failed first read answered", static_cast<int>(untouched.Load(&broken)) < 0
		&& untouched.RespawnTimer.StartTime == 9);

	// A count of 0: the count read's result, only the owner and the type.
	Stream zero;
	zero.Bytes.assign(saved.Bytes.begin(), saved.Bytes.begin() + 4 + 0x64);
	for (int i = 0; i < 4; ++i) {
		zero.Bytes.push_back(0);
	}
	SlaveManagerClass noNodes;
	CheckIs("load: no nodes, 0", noNodes.Load(&zero), 0);
	Check("load: no nodes, the owner and type swizzled", noNodes.SlaveNodes.Count == 0 && swizzle.Swizzles_Old.Count == 2);
	swizzle.Swizzles_New.Clear();
	swizzle.Swizzles_Old.Clear();
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	Stream saved;
	TestSave(saved);
	TestLoad(saved);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
