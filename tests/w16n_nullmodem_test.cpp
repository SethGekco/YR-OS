// The serial connection manager (NullModemClass), wave 16a network pass:
// the constructor (and the game's one), the message slots over its one
// connection (a ConnectionClass with real queues), the queue counts,
// timing, response times and configuration, the first packet still to be
// acknowledged, and the shut-down. Expected values by hand from the
// disassembly.
// VERIFIES 0x5F15C0
// VERIFIES 0x5F1950
// VERIFIES 0x5F1960
// VERIFIES 0x5F19C0
// VERIFIES 0x5F1BC0
// VERIFIES 0x5F3540
// VERIFIES 0x5F1BF0
// VERIFIES 0x5F3560
// VERIFIES 0x5F1C30
// VERIFIES 0x5F35A0
// VERIFIES 0x5F3520
// VERIFIES 0x5F3530
// VERIFIES 0x5F1EA0
// VERIFIES 0x5F35D0
// VERIFIES 0x5F35F0
// VERIFIES 0x5F3610
// VERIFIES 0x5F3630
// VERIFIES 0x5F1F00
// VERIFIES 0x5F1EE0
// VERIFIES 0x5F1F20
// VERIFIES 0x5F1F70
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <new>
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

unsigned short const Magic = 0x1234;

std::string Packet(unsigned char code, unsigned id, char const * data)
{
	CommHeaderType header;
	header.MagicNumber = Magic;
	header.Code = code;
	header.PacketID = id;
	return std::string(reinterpret_cast<char const *>(&header), sizeof(header)) + data;
}

void TestConstruction()
{
	NullModemClass modem(0x10, 0x11, 0xEC, 0x1234);
	Check("ctor: the connection's sizes", modem.NumSend == 0x10 && modem.NumReceive == 0x11
		&& modem.MaxPacketLen == 0xEC && modem.MagicNum == 0x1234);
	Check("ctor: the timing", modem.RetryDelta == 60 && modem.MaxRetries == -1 && modem.Timeout == 1200);
	Check("ctor: the rest", modem.PortHandle == -1 && modem.Connection == nullptr && modem.SerialBuffer == nullptr
		&& modem.unknown_10 == 500 && modem.unknown_18 == -1 && modem.unknown_24 == 3000 && modem.unknown_28 == 1200
		&& modem.unknown_2C == 60 && modem.unknown_30 == '+' && modem.Connected == 0 && modem.SendOverflows == 0
		&& modem.unknown_34 == nullptr);
	Check("the game's one", NullModemClass::Instance.NumSend == 0x10 && NullModemClass::Instance.NumReceive == 0x10
		&& NullModemClass::Instance.MaxPacketLen == 0xEC && NullModemClass::Instance.MagicNum == 0x1234
		&& NullModemClass::Instance.PortHandle == -1);
}

void TestWithoutConnection()
{
	NullModemClass modem(2, 2, 20, Magic);
	char data[8] = {};
	int length = 0;
	Check("no connection: the counts", modem.Num_Send() == 0 && modem.Global_Num_Send() == 0
		&& modem.Global_Num_Receive() == 0 && modem.Num_Send(3) == 0 && modem.Num_Receive(3) == 0
		&& modem.Response_Time() == 0);
	Check("no connection: not connected", modem.Num_Connections() == 0 && modem.Send_Message("x", 1, 1) == 0
		&& modem.Send_Private_Message("x", 1, 1, 0) == 0 && modem.Get_Message(data, &length) == 0
		&& modem.Get_Private_Message(data, &length, nullptr) == 0 && modem.SendOverflows == 0);
	modem.Reset_Response_Time(true);
	modem.Configure_Queue(0, 1, 2, 3, 4, 5);
	Check("no connection: the rest", modem.Init_Send_Queue() == 1 && modem.Connection_ID(4) == 0
		&& modem.Connection_Index(4) == 0);
	Check("Shutdown: nothing to free", modem.Shutdown() == 1 && modem.Connected == 0);
}

void TestMessages()
{
	SessionClass::Instance.GameMode = 0;
	NullModemClass modem(2, 3, 20, Magic);
	modem.Connection = new ConnectionClass(2, 3, 20, Magic, 2, 3, 60, 0);
	modem.Connection->Init();
	CommBufferClass & queue = *modem.Connection->Queue;
	Check("Send_Message: not connected", modem.Send_Message("a", 1, 1) == 0 && queue.SendQueued == 0
		&& modem.SendOverflows == 0);
	modem.Connected = 1;
	Check("Num_Connections", modem.Num_Connections() == 1);
	Check("Send_Message", modem.Send_Message("a", 1, 0) == 1 && queue.SendQueued == 1
		&& queue.SendQueue[0].Buffer[2] == CommHeaderType::PACKET_DATA_NOACK);
	Check("Send_Private_Message", modem.Send_Private_Message("b", 1, 1, 9) == 1 && queue.SendQueued == 2
		&& queue.SendQueue[1].Buffer[2] == CommHeaderType::PACKET_DATA_ACK);
	Check("Send_Message: the queue full", modem.Send_Message("c", 1, 0) == 0 && modem.SendOverflows == 1);
	Check("Send_Private_Message: the queue full", modem.Send_Private_Message("c", 1, 0, 0) == 0
		&& modem.SendOverflows == 2);
	Check("the send counts", modem.Num_Send() == 2 && modem.Global_Num_Send() == 2 && modem.Num_Send(5) == 2);

	// The first entry still to be acknowledged: not the NOACK one.
	Check("First_Unacknowledged", modem.First_Unacknowledged() == queue.SendQueue[1].Buffer);
	queue.SendQueue[1].Flags |= CommBufferClass::FlagDone;
	Check("First_Unacknowledged: none", modem.First_Unacknowledged() == nullptr);

	Check("Init_Send_Queue", modem.Init_Send_Queue() == 1 && queue.SendQueued == 0 && modem.Num_Send() == 0);

	std::string const one = Packet(1, 0, "m1");
	std::string const two = Packet(1, 1, "m2");
	modem.Connection->Receive_Packet(one.data(), static_cast<int>(one.size()));
	modem.Connection->Receive_Packet(two.data(), static_cast<int>(two.size()));
	Check("the receive counts", modem.Global_Num_Receive() == 2 && modem.Num_Receive(1) == 2);
	char data[16] = {};
	int length = 0;
	int id = 55;
	Check("Get_Message", modem.Get_Message(data, &length) == 1 && length == 2 && std::memcmp(data, "m1", 2) == 0);
	Check("Get_Private_Message: the id left", modem.Get_Private_Message(data, &length, &id) == 1
		&& std::memcmp(data, "m2", 2) == 0 && id == 55);
	Check("Get_Message: none", modem.Get_Message(data, &length) == 0);
	modem.Connected = 0;
	Check("Get_Message: not connected", modem.Get_Message(data, &length) == 0);

	queue.AverageResponseTime = 42;
	queue.DelayCount = 3;
	Check("Response_Time", modem.Response_Time() == 42);
	modem.Reset_Response_Time(false);
	Check("Reset_Response_Time: from 0 always", queue.AverageResponseTime == 0 && queue.DelayCount == 0);

	modem.Configure_Queue(7, 1, 2, 3, 4, 5);
	Check("Configure_Queue", queue.Unknown44[0] == 1 && queue.Unknown44[3] == 4 && queue.Unknown44[4] == 5);

	modem.Set_Timing(5, 6, 7, false);
	Check("Set_Timing", modem.RetryDelta == 5 && modem.MaxRetries == 6 && modem.Timeout == 7
		&& modem.Connection->RetryDelta == 5 && modem.Connection->MaxRetries == 6 && modem.Connection->Timeout == 7);
	modem.Set_Global_Timing(8, -1, 9);
	Check("Set_Global_Timing", modem.RetryDelta == 8 && modem.MaxRetries == -1
		&& modem.Connection->MaxRetries == 0xFFFFFFFFu && modem.Connection->Timeout == 9);

	modem.Connected = 1;
	modem.SerialBuffer = static_cast<char *>(::operator new(16));
	modem.unknown_04 = static_cast<char *>(::operator new(8));
	modem.unknown_0C = static_cast<char *>(::operator new(8));
	Check("Shutdown", modem.Shutdown() == 1 && modem.Connection == nullptr && modem.SerialBuffer == nullptr
		&& modem.unknown_04 == nullptr && modem.unknown_0C == nullptr && modem.Connected == 0);
}

} // namespace

int main()
{
	TestConstruction();
	TestWithoutConnection();
	TestMessages();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
