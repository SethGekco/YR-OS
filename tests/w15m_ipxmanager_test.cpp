// The network manager's small members (IPXManagerClass), wave 15b, middle
// range: the timing setters, the connection lookups and the queue counts,
// on a manager of its own with three player connections, the two global
// connections and a multicast connection. Expected values by hand from the
// disassembly.
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct World
{
	IPXManagerClass Manager;
	IPXConnClass Players[3];
	CommBufferClass PlayerQueues[3];
	IPXGlobalConnClass Global;
	IPXGlobalConnClass Second;
	CommBufferClass GlobalQueue;
	CommBufferClass SecondQueue;
	ConnectionClass Multicast;

	World()
	{
		int const ids[3] = {4, 9, 2};
		for (int i = 0; i < 3; ++i) {
			Players[i].ID = ids[i];
			Players[i].Queue = &PlayerQueues[i];
			PlayerQueues[i].SendQueued = 10 + i * 5;     // 10, 15, 20
			PlayerQueues[i].ReceiveQueued = 30 - i * 10; // 30, 20, 10
			Manager.Connection[i] = &Players[i];
		}
		Players[1].Name[0] = u'B';
		Players[1].Address.NodeAddress[0] = 0x42;
		Manager.NumConnections = 3;
		Global.Queue = &GlobalQueue;
		Second.Queue = &SecondQueue;
		GlobalQueue.SendQueued = 7;
		GlobalQueue.ReceiveQueued = 8;
		SecondQueue.SendQueued = 11;
		SecondQueue.ReceiveQueued = 12;
		Manager.GlobalChannel = &Global;
		Manager.IPXGlobalConn2 = &Second;
		Manager.MulticastConnection = &Multicast;
		Manager.IPXStatus = 1;
		Manager.Listening = 1;
	}

	// The connections' destructor (0x48BEE0) deletes its queue: these
	// queues are the world's own. The manager's destructor (0x5409F0)
	// deletes its channels and connections: these are the world's own too.
	~World()
	{
		Manager.Listening = 0;
		Manager.GlobalChannel = nullptr;
		Manager.IPXGlobalConn2 = nullptr;
		Manager.MulticastConnection = nullptr;
		Manager.NumConnections = 0;
		for (IPXConnClass & player : Players) {
			player.Queue = nullptr;
		}
		Global.Queue = nullptr;
		Second.Queue = nullptr;
		Multicast.Queue = nullptr;
	}
};

bool Timed(ConnectionClass const & connection, unsigned delta, unsigned retries, unsigned timeout)
{
	return connection.RetryDelta == delta && connection.MaxRetries == retries && connection.Timeout == timeout;
}

void TestTiming()
{
	World world;
	IPXManagerClass & manager = world.Manager;
	manager.SetTiming(5, 6, 7, false);
	Check("SetTiming: the manager's own", manager.RetryDelta == 5 && manager.MaxRetries == 6 && manager.Timeout == 7);
	Check("SetTiming: every connection and the multicast", Timed(world.Players[0], 5, 6, 7)
		&& Timed(world.Players[2], 5, 6, 7) && Timed(world.Multicast, 5, 6, 7));
	Check("SetTiming: not the global channels", Timed(world.Global, 0, 0, 0) && Timed(world.Second, 0, 0, 0));
	manager.SetTiming(20, 3, 600, true);
	Check("SetTiming global: the global channel too, not the second", Timed(world.Global, 20, 3, 600)
		&& Timed(world.Second, 0, 0, 0) && Timed(world.Players[1], 20, 3, 600));
	// No multicast connection, a fourth connection not counted.
	IPXConnClass extra;
	manager.Connection[3] = &extra;
	manager.MulticastConnection = nullptr;
	manager.SetTiming(1, 2, 3, false);
	Check("SetTiming: only NumConnections of them", Timed(world.Players[2], 1, 2, 3) && Timed(extra, 0, 0, 0)
		&& Timed(world.Multicast, 20, 3, 600));

	manager.SetGlobalTiming(40, 4, 400);
	Check("SetGlobalTiming", Timed(world.Global, 40, 4, 400));
	manager.SaveGlobalTiming();
	Check("SaveGlobalTiming", manager.Global1RetryDelta == 40 && manager.Global1Timing == 4
		&& manager.Global1RetryTimeout == 400);
	manager.SetGlobalTiming(1, 1, 1);
	manager.RestoreGlobalTiming();
	Check("RestoreGlobalTiming", Timed(world.Global, 40, 4, 400));

	manager.MulticastConnection = &world.Multicast;
	manager.SetSecondaryTiming(9, 8, 7);
	Check("SetSecondaryTiming: the second and the multicast", Timed(world.Second, 9, 8, 7)
		&& Timed(world.Multicast, 9, 8, 7) && Timed(world.Global, 40, 4, 400));

	// Without the channels nothing is touched.
	IPXManagerClass bare;
	bare.Global1RetryDelta = 77;
	bare.SetGlobalTiming(1, 2, 3);
	bare.SaveGlobalTiming();
	bare.RestoreGlobalTiming();
	bare.SetSecondaryTiming(1, 2, 3);
	Check("no channels: nothing", bare.Global1RetryDelta == 77);
}

void TestLookups()
{
	World world;
	IPXManagerClass & manager = world.Manager;
	Check("Num_Connections", manager.Num_Connections() == 3);
	Check("Connection_ID", manager.Connection_ID(0) == 4 && manager.Connection_ID(2) == 2
		&& manager.Connection_ID(3) == -1 && manager.Connection_ID(-1) == -1);
	Check("Connection_Name", manager.Connection_Name(9) == world.Players[1].Name
		&& manager.Connection_Name(9)[0] == u'B' && manager.Connection_Name(5) == nullptr);
	Check("Connection_Address", manager.Connection_Address(9) == &world.Players[1].Address
		&& manager.Connection_Address(9)->NodeAddress[0] == 0x42 && manager.Connection_Address(1) == nullptr);
	Check("Connection_Index", manager.Connection_Index(2) == 2 && manager.Connection_Index(4) == 0
		&& manager.Connection_Index(3) == -1);
	// Two connections with one ID: the first is answered.
	world.Players[2].ID = 9;
	Check("the first of the same ID", manager.Connection_Index(9) == 1
		&& manager.Connection_Name(9) == world.Players[1].Name);
	Check("Channel_Index", manager.Channel_Index(&world.Players[2]) == 2
		&& manager.Channel_Index(&world.Multicast) == -4 && manager.Channel_Index(&world.Second) == -3
		&& manager.Channel_Index(&world.Global) == -2 && manager.Channel_Index(nullptr) == -1);
	// A connection past NumConnections is not one of the slots.
	manager.NumConnections = 2;
	Check("Channel_Index past the count", manager.Channel_Index(&world.Players[2]) == -1
		&& manager.Connection_ID(2) == -1);
	// A null multicast connection: null is the multicast (-4).
	manager.MulticastConnection = nullptr;
	Check("Channel_Index null as the multicast", manager.Channel_Index(nullptr) == -4);
}

void TestQueues()
{
	World world;
	IPXManagerClass & manager = world.Manager;
	Check("Global_Num_Send/Receive", manager.Global_Num_Send() == 7 && manager.Global_Num_Receive() == 8);
	Check("Second_Num_Send/Receive", manager.Second_Num_Send() == 11 && manager.Second_Num_Receive() == 12);
	Check("Num_Send by ID", manager.Num_Send(9) == 15 && manager.Num_Send(2) == 20 && manager.Num_Send(5) == 0);
	Check("Num_Receive by ID", manager.Num_Receive(4) == 30 && manager.Num_Receive(2) == 10
		&& manager.Num_Receive(5) == 0);
	Check("the largest for -1", manager.Num_Send(-1) == 20 && manager.Num_Receive(-1) == 30);
	// The largest starts at 0: negative counts give 0.
	for (CommBufferClass & queue : world.PlayerQueues) {
		queue.SendQueued = -3;
	}
	Check("the largest no less than 0", manager.Num_Send(-1) == 0);
	manager.NumConnections = 0;
	Check("no connections: 0", manager.Num_Send(-1) == 0 && manager.Num_Receive(4) == 0
		&& manager.Global_Num_Send() == 7);
	manager.NumConnections = 3;
	manager.IPXGlobalConn2 = nullptr;
	Check("no second connection: 0", manager.Second_Num_Send() == 0 && manager.Second_Num_Receive() == 0);
	manager.Listening = 0;
	Check("not listening: 0", manager.Global_Num_Send() == 0 && manager.Global_Num_Receive() == 0
		&& manager.Num_Receive(-1) == 0 && manager.Num_Receive(4) == 0);
	manager.Listening = 1;
	manager.IPXStatus = 0;
	Check("no status: 0", manager.Global_Num_Receive() == 0 && manager.Num_Send(9) == 0);
}

void TestSocket()
{
	IPXManagerClass manager;
	manager.Set_Socket(0x1234);
	Check("Set_Socket: the bytes swapped", manager.Socket == 0x3412);
	manager.Set_Socket(0x7FFF00A1); // only the low word
	Check("Set_Socket: the low word", manager.Socket == 0xA100);
}

} // namespace

int main()
{
	// VERIFIES 0x540C60
	// VERIFIES 0x540D10
	// VERIFIES 0x540D40
	// VERIFIES 0x540D60
	// VERIFIES 0x540D80
	TestTiming();
	// VERIFIES 0x540F90
	// VERIFIES 0x540FA0
	// VERIFIES 0x540FC0
	// VERIFIES 0x541000
	// VERIFIES 0x541040
	// VERIFIES 0x541070
	TestLookups();
	// VERIFIES 0x5422D0
	// VERIFIES 0x5422F0
	// VERIFIES 0x542310
	// VERIFIES 0x542330
	// VERIFIES 0x542350
	// VERIFIES 0x5423C0
	TestQueues();
	// VERIFIES 0x542430
	TestSocket();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
