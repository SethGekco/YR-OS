// The send and receive queues of a network connection (CommBufferClass),
// wave 16a network pass: the constructor and destructor, both queues, the
// response times and Configure. Expected values by hand from the
// disassembly.
// VERIFIES 0x48B0E0
// VERIFIES 0x48B1F0
// VERIFIES 0x48BB00
// VERIFIES 0x48B2A0
// VERIFIES 0x48B390
// VERIFIES 0x48B410
// VERIFIES 0x48B570
// VERIFIES 0x48B720
// VERIFIES 0x48B750
// VERIFIES 0x48B890
// VERIFIES 0x48B9E0
// VERIFIES 0x48BA10
// VERIFIES 0x48BAA0
// VERIFIES 0x48BAD0
#include "ipx/commbufferclass.h"
#include "messagelist/messagelistclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Set_Time(int ticks)
{
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = ticks;
}

void TestConstruction()
{
	CommBufferClass queue(3, 2, 16, 12);
	Check("ctor: sizes", queue.MaxSend == 3 && queue.MaxReceive == 2 && queue.MaxPacketSize == 16
		&& queue.MaxExtraSize == 12);
	Check("ctor: buffers", queue.SendQueue[2].Buffer != nullptr && queue.SendQueue[2].ExtraBuffer != nullptr
		&& queue.ReceiveQueue[1].Buffer != nullptr && queue.ReceiveQueue[1].ExtraBuffer != nullptr);
	Check("ctor: Init run", queue.SendQueued == 0 && queue.ReceiveQueued == 0 && queue.SendTotal == 0
		&& queue.ReceiveTotal == 0 && queue.AverageResponseTime == 0);
	CommBufferClass bare(1, 1, 8, 0);
	Check("ctor: no extra buffers without extra data", bare.SendQueue[0].ExtraBuffer == nullptr
		&& bare.ReceiveQueue[0].ExtraBuffer == nullptr);
	// The deleting destructor through the table.
	CommBufferClass * heap = new CommBufferClass(4, 4, 32, 12);
	delete heap;
	Check("destructor: ran", true);
}

void TestInitAndConfigure()
{
	CommBufferClass queue(2, 2, 8, 0);
	queue.Configure(11, 22, 33, 44, 55);
	Check("Configure: five words", queue.Unknown44[0] == 11 && queue.Unknown44[1] == 22
		&& queue.Unknown44[2] == 33 && queue.Unknown44[3] == 44 && queue.Unknown44[4] == 55);
	char const packet[4] = {1, 2, 3, 4};
	queue.Queue_Send(packet, 4, nullptr, 0, 0);
	Set_Time(10);
	queue.Queue_Receive(packet, 4, nullptr, 0);
	queue.DelaySum = 9;
	queue.DelayCount = 3;
	queue.MaxResponseTime = 7;
	queue.Init();
	Check("Init: queues empty", queue.SendQueued == 0 && queue.ReceiveQueued == 0
		&& (queue.SendQueue[0].Flags & CommBufferClass::FlagActive) == 0
		&& (queue.ReceiveQueue[0].Flags & CommBufferClass::FlagActive) == 0);
	Check("Init: totals and times", queue.SendTotal == 0 && queue.ReceiveTotal == 0 && queue.DelaySum == 0
		&& queue.DelayCount == 0 && queue.MaxResponseTime == 0 && queue.ReceiveQueue[0].ReceiveTime == 0);
	Check("Init: +0x50 kept", queue.Unknown44[0] == 0 && queue.Unknown44[1] == 0 && queue.Unknown44[2] == 0
		&& queue.Unknown44[3] == 44 && queue.Unknown44[4] == 0);
}

void TestSendQueue()
{
	CommBufferClass queue(3, 2, 16, 12);
	char const data[17] = "abcdefghijklmnop";
	char const extra[13] = "XYZXYZXYZXYZ";
	Check("Queue_Send: queued", queue.Queue_Send(data, 3, extra, 2, 7) == 1);
	CommBufferClass::SendEntry const & first = queue.SendQueue[0];
	Check("Queue_Send: the entry", first.Flags == CommBufferClass::FlagActive && first.BufLen == 3
		&& std::memcmp(first.Buffer, "abc", 3) == 0 && first.ExtraLen == 2
		&& std::memcmp(first.ExtraBuffer, "XY", 2) == 0 && first.Port == 7);
	Check("Queue_Send: counted", queue.SendQueued == 1 && queue.SendTotal == 1 && queue.SendIndex[0] == 0);
	Check("Queue_Send: too long", queue.Queue_Send(data, 17, nullptr, 0, 0) == 0 && queue.SendQueued == 1);
	Check("Queue_Send: too much extra data is dropped", queue.Queue_Send(data, 16, extra, 13, 0) == 1
		&& queue.SendQueue[1].ExtraLen == 0 && queue.SendQueue[1].BufLen == 16);
	Check("Queue_Send: third", queue.Queue_Send(data + 4, 2, nullptr, 0, 9) == 1);
	Check("Queue_Send: full", queue.Queue_Send(data, 1, nullptr, 0, 0) == 0 && queue.SendTotal == 3);

	Check("Get_Send: in order", queue.Get_Send(0) == &queue.SendQueue[0] && queue.Get_Send(2) == &queue.SendQueue[2]);
	Check("Get_Send: outside the table", queue.Get_Send(3) == nullptr && queue.Get_Send(-1) == nullptr);

	char out[16] = {};
	char extraOut[12] = {};
	int length = 0;
	int extraLength = 0;
	unsigned short port = 0;
	Check("UnQueue_Send: taken", queue.UnQueue_Send(out, &length, 0, extraOut, &extraLength, &port) == 1);
	Check("UnQueue_Send: copied", length == 3 && std::memcmp(out, "abc", 3) == 0 && extraLength == 2
		&& std::memcmp(extraOut, "XY", 2) == 0 && port == 7);
	Check("UnQueue_Send: closed up", queue.SendQueued == 2 && queue.SendIndex[0] == 1 && queue.SendIndex[1] == 2
		&& queue.SendIndex[2] == 0 && queue.SendQueue[0].Flags == 0 && queue.SendQueue[0].BufLen == 0);
	Check("Get_Send: a free entry is none", queue.Get_Send(2) == nullptr);
	Check("Queue_Send: the first free entry", queue.Queue_Send(data, 5, nullptr, 0, 0) == 1
		&& queue.SendIndex[2] == 0 && queue.SendQueue[0].BufLen == 5);
	Check("UnQueue_Send: without buffers", queue.UnQueue_Send(nullptr, nullptr, 1, nullptr, nullptr, nullptr) == 1
		&& queue.SendQueued == 2 && queue.SendIndex[0] == 1 && queue.SendIndex[1] == 0);
	Check("UnQueue_Send: outside the table", queue.UnQueue_Send(nullptr, nullptr, 5, nullptr, nullptr, nullptr) == 0);

	queue.Init_Send_Queue();
	Check("Init_Send_Queue: emptied", queue.SendQueued == 0 && queue.SendQueue[1].Flags == 0
		&& queue.SendIndex[0] == 0 && queue.SendTotal == 4);
	Check("UnQueue_Send: empty", queue.UnQueue_Send(nullptr, nullptr, 0, nullptr, nullptr, nullptr) == 0);
}

void TestReceiveQueue()
{
	CommBufferClass queue(1, 3, 8, 12);
	char const data[10] = "123456789";
	Set_Time(250);
	Check("Queue_Receive: queued", queue.Queue_Receive(data, 4, "ADDRESS-1234", 12) == 1);
	CommBufferClass::ReceiveEntry const & first = queue.ReceiveQueue[0];
	Check("Queue_Receive: the entry", first.Flags == CommBufferClass::FlagActive && first.ReceiveTime == 250
		&& first.BufLen == 4 && std::memcmp(first.Buffer, "1234", 4) == 0 && first.ExtraLen == 12);
	Check("Queue_Receive: counted", queue.ReceiveQueued == 1 && queue.ReceiveTotal == 1);
	Check("Queue_Receive: too long", queue.Queue_Receive(data, 9, nullptr, 0) == 0);
	Set_Time(260);
	queue.Queue_Receive(data + 1, 2, nullptr, 0);
	queue.Queue_Receive(data + 2, 2, nullptr, 0);
	Check("Queue_Receive: full", queue.Queue_Receive(data, 1, nullptr, 0) == 0 && queue.ReceiveTotal == 3);
	Check("Get_Receive", queue.Get_Receive(1) == &queue.ReceiveQueue[1] && queue.Get_Receive(3) == nullptr);

	char out[8] = {};
	char extra[12] = {};
	int length = 0;
	int extraLength = 0;
	Check("UnQueue_Receive: taken", queue.UnQueue_Receive(out, &length, 0, extra, &extraLength) == 1);
	Check("UnQueue_Receive: copied", length == 4 && std::memcmp(out, "1234", 4) == 0 && extraLength == 12
		&& std::memcmp(extra, "ADDRESS-1234", 12) == 0);
	Check("UnQueue_Receive: closed up, the time kept", queue.ReceiveQueued == 2 && queue.ReceiveIndex[0] == 1
		&& queue.ReceiveIndex[1] == 2 && queue.ReceiveIndex[2] == 0 && queue.ReceiveQueue[0].ReceiveTime == 250
		&& queue.ReceiveQueue[0].Flags == 0);
	Check("Get_Receive: a free entry is none", queue.Get_Receive(2) == nullptr);
}

void TestResponse()
{
	CommBufferClass queue;
	queue.Add_Delay(10);
	queue.Add_Delay(20);
	Check("Add_Delay: the mean", queue.DelayCount == 2 && queue.DelaySum == 30 && queue.AverageResponseTime == 15
		&& queue.MaxResponseTime == 20);
	queue.DelayCount = 0x100;
	queue.DelaySum = 25600;
	queue.AverageResponseTime = 100;
	queue.Add_Delay(228);
	// 25600 + 228 - 100 = 25728: 100 and 128/256, rounded up.
	Check("Add_Delay: the running mean of 256", queue.DelayCount == 0x100 && queue.DelaySum == 25728
		&& queue.AverageResponseTime == 101 && queue.MaxResponseTime == 228);
	queue.Add_Delay(100);
	// 25728 + 100 - 101 = 25727: 100 and 127/256, not rounded up.
	Check("Add_Delay: below the half", queue.DelaySum == 25727 && queue.AverageResponseTime == 100
		&& queue.MaxResponseTime == 228);
	queue.Reset_Response_Time(false);
	Check("Reset_Response_Time: from the mean", queue.DelayCount == 1 && queue.DelaySum == 100
		&& queue.MaxResponseTime == 100 && queue.AverageResponseTime == 100);
	queue.Reset_Response_Time(true);
	Check("Reset_Response_Time: from 0", queue.DelayCount == 0 && queue.DelaySum == 0
		&& queue.MaxResponseTime == 0 && queue.AverageResponseTime == 0);
}

} // namespace

int main()
{
	TestConstruction();
	TestInitAndConfigure();
	TestSendQueue();
	TestReceiveQueue();
	TestResponse();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
