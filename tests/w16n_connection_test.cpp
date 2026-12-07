// One network connection (ConnectionClass), wave 16a network pass: the
// constructor and destructor, Init, the packets sent, received and read,
// and the two queue services, on a connection whose slot 9 (Send) records
// what it is given. Expected values by hand from the disassembly.
// VERIFIES 0x48BE60
// VERIFIES 0x48BEE0
// VERIFIES 0x48C650
// VERIFIES 0x48BF10
// VERIFIES 0x53F4E0
// VERIFIES 0x48BF40
// VERIFIES 0x48C040
// VERIFIES 0x48C320
// VERIFIES 0x48C3B0
// VERIFIES 0x48C590
// VERIFIES 0x48C3E0
// VERIFIES 0x48C5A0
#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxconnclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <string>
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

void Set_Time(int ticks)
{
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = ticks;
}

struct Sent
{
	std::string Data;
	bool Alternate;
	unsigned short Port;
};

// A connection whose slot 9 keeps what it is asked to send.
class Probe : public ConnectionClass
{
public:
	Probe(int numsend, int numreceive, int maxlen, unsigned short magic, unsigned retrydelta, unsigned maxretries,
		unsigned timeout)
		: ConnectionClass(numsend, numreceive, maxlen, magic, retrydelta, maxretries, timeout, 0)
	{
	}

	int Send(void const * buf, int buflen, void const *, int, bool alternate, unsigned short port) override
	{
		Log.push_back({std::string(static_cast<char const *>(buf), static_cast<std::size_t>(buflen)), alternate, port});
		return 1;
	}

	std::vector<Sent> Log;
};

std::string Packet(unsigned short magic, unsigned char code, unsigned id, char const * data, unsigned char forward = 0)
{
	CommHeaderType header;
	header.MagicNumber = magic;
	header.Code = code;
	header.Forward = forward;
	header.PacketID = id;
	std::string packet(reinterpret_cast<char const *>(&header), sizeof(header));
	return packet + data;
}

CommHeaderType Header_Of(char const * packet)
{
	CommHeaderType header;
	std::memcpy(&header, packet, sizeof(header));
	return header;
}

int Receive(ConnectionClass & connection, std::string const & packet)
{
	return connection.Receive_Packet(packet.data(), static_cast<int>(packet.size()));
}

void TestConstruction()
{
	Probe connection(4, 3, 20, 0x1234, 2, 3, 100);
	Check("ctor: the packet length and buffer", connection.MaxPacketLen == 34 && connection.PacketBuf != nullptr
		&& connection.PacketBuf[33] == 0);
	Check("ctor: the queue", connection.Queue != nullptr && connection.Queue->MaxSend == 4
		&& connection.Queue->MaxReceive == 3 && connection.Queue->MaxPacketSize == 34
		&& connection.Queue->MaxExtraSize == 0);
	Check("ctor: the timing, Init not run", connection.MagicNum == 0x1234 && connection.RetryDelta == 2
		&& connection.MaxRetries == 3 && connection.Timeout == 100 && connection.LastSeqID == 0);
	connection.Resends = 5;
	connection.Lost = 6;
	connection.NumSendAck = 7;
	connection.Queue->SendTotal = 8;
	connection.Init();
	Check("Init", connection.Resends == 0 && connection.Lost == 0 && connection.NumSendAck == 0
		&& connection.LastSeqID == 0xFFFFFFFFu && connection.LastReadID == 0xFFFFFFFFu
		&& connection.Queue->SendTotal == 0);
	// The deleting destructor through the table frees the queue too.
	ConnectionClass * heap = new Probe(2, 2, 8, 1, 1, 1, 1);
	delete heap;
	// IPXConnClass's slot 1 is the thunk into ConnectionClass::Init.
	IPXConnClass ipx(2, 2, 8, 0x55, nullptr, 3, u"ann", 0);
	ipx.NumRecAck = 4;
	ipx.Init();
	Check("Init: IPXConnClass's thunk", ipx.NumRecAck == 0 && ipx.LastReadID == 0xFFFFFFFFu);
}

void TestSendPacket()
{
	SessionClass::Instance.GameMode = 3;
	Game::Network::UseRouteServer = false;
	Probe connection(3, 3, 20, 0x1234, 2, 3, 100);
	connection.Init();
	Check("Send_Packet: needing an ack", connection.Send_Packet("hello", 5, 1, 9) == 1);
	CommBufferClass::SendEntry const & first = connection.Queue->SendQueue[0];
	CommHeaderType header = Header_Of(first.Buffer);
	Check("Send_Packet: its header", first.BufLen == 19 && header.MagicNumber == 0x1234
		&& header.Code == CommHeaderType::PACKET_DATA_ACK && header.PacketID == 0 && header.Forward == 0
		&& std::memcmp(first.Buffer + 14, "hello", 5) == 0 && connection.NumSendAck == 1);
	SessionClass::Instance.GameMode = 4;
	Game::Network::UseRouteServer = true;
	Check("Send_Packet: no ack", connection.Send_Packet("hi", 2, 0, 9) == 1);
	header = Header_Of(connection.Queue->SendQueue[1].Buffer);
	Check("Send_Packet: over the route server, the Forward byte", header.Code == CommHeaderType::PACKET_DATA_NOACK
		&& header.PacketID == 0 && header.Forward == 9 && connection.NumSendNoAck == 1);
	Game::Network::UseRouteServer = false;
	connection.Send_Packet("x", 1, 1, 4);
	header = Header_Of(connection.Queue->SendQueue[2].Buffer);
	Check("Send_Packet: the Forward byte stays as it was", header.Forward == 9 && header.PacketID == 1
		&& connection.NumSendAck == 2);
	connection.Queue->UnQueue_Send(nullptr, nullptr, 0, nullptr, nullptr, nullptr);
	char big[32] = {};
	if constexpr (Fixes::Enabled) {
		// The executable copies it first, one byte past the packet buffer.
		Check("Send_Packet: too long with its header (fixed)", connection.Send_Packet(big, 21, 1, 0) == 0
			&& connection.NumSendAck == 2 && connection.Queue->SendQueued == 2);
	}
	Check("Send_Packet: longer than MaxPacketLen", connection.Send_Packet(big, 35, 0, 0) == 0);
	Check("Send_Packet: the longest", connection.Send_Packet(big, 20, 0, 0) == 1 && connection.NumSendNoAck == 2);
	Check("Send_Packet: the queue full", connection.Send_Packet("y", 1, 0, 0) == 0 && connection.NumSendNoAck == 2);
	SessionClass::Instance.GameMode = 0;
}

void TestReceiveAndRead()
{
	Probe connection(3, 4, 20, 0x1234, 2, 3, 100);
	connection.Init();
	connection.Send_Packet("A", 1, 1, 0); // ACK id 0
	connection.Send_Packet("B", 1, 0, 0); // NOACK id 0

	Check("Receive_Packet: another magic number", Receive(connection, Packet(0x9999, 0, 0, "zz")) == 0
		&& connection.unknown_18 == 1);
	Check("Receive_Packet: an ack", Receive(connection, Packet(0x1234, 2, 0, "")) == 1
		&& (connection.Queue->SendQueue[0].Flags & CommBufferClass::FlagDone) != 0
		&& (connection.Queue->SendQueue[1].Flags & CommBufferClass::FlagDone) == 0);
	Check("Receive_Packet: an unknown code", Receive(connection, Packet(0x1234, 7, 0, "")) == 0);

	Check("Receive_Packet: no ack needed", Receive(connection, Packet(0x1234, 1, 4, "xyz")) == 1);
	// Lost = 4 - 1 + 1; PercentLost = 100 - 100 / 5.
	Check("Receive_Packet: the losses", connection.NumRecNoAck == 1 && connection.Lost == 4
		&& connection.PercentLost == 80 && connection.Queue->ReceiveQueued == 1 && connection.Log.empty());

	Check("Receive_Packet: id 0", Receive(connection, Packet(0x1234, 0, 0, "a0", 6)) == 1);
	Check("Receive_Packet: in sequence", connection.LastSeqID == 0 && connection.NumRecAck == 1
		&& connection.Queue->ReceiveQueued == 2);
	Check("Receive_Packet: acknowledged", connection.Log.size() == 1 && connection.Log[0].Data.size() == 14
		&& Header_Of(connection.Log[0].Data.data()).Code == CommHeaderType::PACKET_ACK
		&& Header_Of(connection.Log[0].Data.data()).PacketID == 0
		&& Header_Of(connection.Log[0].Data.data()).MagicNumber == 0x1234
		&& Header_Of(connection.Log[0].Data.data()).Forward == 0 && !connection.Log[0].Alternate);
	Check("Receive_Packet: id 2 out of order", Receive(connection, Packet(0x1234, 0, 2, "a2")) == 1
		&& connection.LastSeqID == 0 && connection.Queue->ReceiveQueued == 3 && connection.Log.size() == 2);
	// One free entry: only the next in sequence may have it.
	Check("Receive_Packet: id 5 kept out", Receive(connection, Packet(0x1234, 0, 5, "a5")) == 0
		&& connection.Queue->ReceiveQueued == 3 && connection.Log.size() == 2);
	Check("Receive_Packet: no room for one needing no ack", Receive(connection, Packet(0x1234, 1, 9, "n")) == 0
		&& connection.unknown_14 == 1);
	Game::Network::UseRouteServer = true;
	Check("Receive_Packet: id 1 closes the gap", Receive(connection, Packet(0x1234, 0, 1, "a1", 6)) == 1
		&& connection.LastSeqID == 2 && connection.NumRecAck == 3 && connection.Queue->ReceiveQueued == 4);
	Check("Receive_Packet: the ack's Forward over the route server", connection.Log.size() == 3
		&& Header_Of(connection.Log[2].Data.data()).Forward == 6);
	Game::Network::UseRouteServer = false;
	Check("Receive_Packet: a repeat only acknowledged", Receive(connection, Packet(0x1234, 0, 1, "a1")) == 1
		&& connection.NumRecAck == 3 && connection.Queue->ReceiveQueued == 4 && connection.Log.size() == 4);

	char data[32] = {};
	int length = 0;
	Check("Get_Packet: the one needing no ack", connection.Get_Packet(data, &length) == 1 && length == 3
		&& std::memcmp(data, "xyz", 3) == 0);
	Check("Get_Packet: id 0", connection.Get_Packet(data, &length) == 1 && length == 2
		&& std::memcmp(data, "a0", 2) == 0 && connection.LastReadID == 0);
	Check("Get_Packet: id 1 before id 2", connection.Get_Packet(data, &length) == 1
		&& std::memcmp(data, "a1", 2) == 0 && connection.LastReadID == 1);
	Check("Get_Packet: id 2", connection.Get_Packet(data, &length) == 1 && std::memcmp(data, "a2", 2) == 0);
	Check("Get_Packet: none left", connection.Get_Packet(data, &length) == 0);

	// Read entries go when they need no ack or are older than LastSeqID (2).
	Check("Service_Receive_Queue", connection.Service_Receive_Queue() == 1 && connection.Queue->ReceiveQueued == 1
		&& std::memcmp(connection.Queue->Get_Receive(0)->Buffer + 14, "a2", 2) == 0);
}

void TestServiceSend()
{
	Probe connection(3, 3, 20, 0x1234, 2, 3, 100);
	connection.Init();
	connection.Send_Packet("A", 1, 1, 0);
	connection.Send_Packet("B", 1, 0, 0);
	Set_Time(1000);
	Check("Service_Send_Queue: both sent", connection.Service_Send_Queue() == 1 && connection.Log.size() == 2
		&& connection.Log[0].Data.size() == 15 && connection.Log[0].Data[14] == 'A');
	CommBufferClass::SendEntry const & ack = connection.Queue->SendQueue[0];
	Check("Service_Send_Queue: the times", ack.FirstTime == 1000 && ack.LastTime == 1000 && ack.SendCount == 1
		&& (ack.Flags & CommBufferClass::FlagDone) == 0
		&& (connection.Queue->SendQueue[1].Flags & CommBufferClass::FlagDone) != 0);
	Set_Time(1001);
	Check("Service_Send_Queue: the one needing no ack dropped, not yet again",
		connection.Service_Send_Queue() == 1 && connection.Queue->SendQueued == 1 && connection.Log.size() == 2
		&& connection.Queue->DelayCount == 0);
	Set_Time(1003);
	connection.Service_Send_Queue();
	Set_Time(1006);
	connection.Service_Send_Queue();
	Check("Service_Send_Queue: sent again", connection.Log.size() == 4 && connection.Resends == 2
		&& ack.SendCount == 3 && ack.LastTime == 1006 && ack.FirstTime == 1000);
	Set_Time(1009);
	Check("Service_Send_Queue: past MaxRetries", connection.Service_Send_Queue() == 0
		&& (ack.Flags & CommBufferClass::FlagBad) != 0 && connection.Resends == 3);
	Check("Discard_Bad_Sends: 0 here", connection.Discard_Bad_Sends() == 0 && connection.Queue->SendQueued == 1);
	Receive(connection, Packet(0x1234, 2, 0, ""));
	Set_Time(1010);
	Check("Service_Send_Queue: acknowledged, its response counted", connection.Service_Send_Queue() == 1
		&& connection.Queue->SendQueued == 0 && connection.Queue->AverageResponseTime == 10);

	Probe timed(2, 2, 20, 0x77, 2, 0xFFFFFFFFu, 5);
	timed.Init();
	timed.Send_Packet("T", 1, 1, 0);
	Set_Time(2000);
	timed.Service_Send_Queue();
	Set_Time(2003);
	Check("Service_Send_Queue: within the timeout", timed.Service_Send_Queue() == 1);
	Set_Time(2006);
	Check("Service_Send_Queue: past the timeout", timed.Service_Send_Queue() == 0
		&& (timed.Queue->SendQueue[0].Flags & CommBufferClass::FlagBad) != 0);

	// Service: the receive queue is served only when the send queue was.
	timed.Queue->Queue_Receive(Packet(0x77, 1, 0, "r").data(), 15, nullptr, 0);
	timed.Queue->ReceiveQueue[0].Flags |= CommBufferClass::FlagDone;
	Set_Time(2009);
	Check("Service: a bad send", timed.Service() == 0 && timed.Queue->ReceiveQueued == 1);
	timed.Queue->Init_Send_Queue();
	Check("Service: both", timed.Service() == 1 && timed.Queue->ReceiveQueued == 0);
}

} // namespace

int main()
{
	TestConstruction();
	TestSendPacket();
	TestReceiveAndRead();
	TestServiceSend();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
