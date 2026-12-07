#include "ipx/connectionclass.h"

#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"

#include <cstring>

namespace {

CommHeaderType Read_Header(void const * packet)
{
	CommHeaderType header;
	std::memcpy(&header, packet, sizeof(header));
	return header;
}

// The tick stopwatch the queues are timed on (0x887338: the words read
// inline, SystemTimer::GetTime 0x6C8C40 while it runs).
unsigned Now()
{
	return static_cast<unsigned>(TickStopwatch::Instance.Value());
}

// Whether `connection` is the manager's second global connection (0xA8EA0C):
// its packets go out through the alternate socket.
bool Is_Second_Global(ConnectionClass const * connection)
{
	return connection == IPXManagerClass::Instance.IPXGlobalConn2;
}

} // namespace

// gamemd 0x48BE60 ConnectionClass::ConnectionClass(int, int, int, unsigned short, unsigned, unsigned, unsigned, int) (?)
ConnectionClass::ConnectionClass(int numsend, int numreceive, int maxlen, unsigned short magicnum,
	unsigned retrydelta, unsigned maxretries, unsigned timeout, int extralen)
	: MagicNum(magicnum), RetryDelta(retrydelta), MaxRetries(maxretries), Timeout(timeout)
{
	MaxPacketLen = maxlen + 0x0E; // +0x1C
	// The executable's buffer starts with whatever operator new leaves;
	// zeroed here.
	PacketBuf = new char[MaxPacketLen > 0 ? MaxPacketLen : 0](); // +0x20
	// operator new of 0x58 bytes; a failed one leaves Queue null.
	Queue = new CommBufferClass(numsend, numreceive, MaxPacketLen, extralen); // 0x48B0E0
}

// gamemd 0x48BEE0 ConnectionClass::~ConnectionClass()
// gamemd 0x48C650 ConnectionClass::~ConnectionClass() (the deleting one, slot 0)
ConnectionClass::~ConnectionClass()
{
	delete[] PacketBuf; // 0x7C8B3D
	if (Queue != nullptr) {
		delete Queue; // its slot 0 with 1
	}
}

// gamemd 0x48BF10 ConnectionClass::Init()
// gamemd 0x53F4E0 IPXConnClass::Init() (the thunk into 0x48BF10, IPXConnClass slot 1)
// gamemd 0x5EF280 NullModemConnClass::Init() (the thunk into 0x48BF10, NullModemConnClass slot 1)
void ConnectionClass::Init()
{
	NumRecNoAck = 0;  // +0x34
	NumRecAck = 0;    // +0x38
	NumSendNoAck = 0; // +0x3C
	NumSendAck = 0;   // +0x40
	Resends = 0;      // +0x08
	Lost = 0;         // +0x0C
	PercentLost = 0;  // +0x10
	unknown_14 = 0;
	unknown_18 = 0;
	LastSeqID = 0xFFFFFFFFu;  // +0x44
	LastReadID = 0xFFFFFFFFu; // +0x48
	Queue->Init(); // 0x48B2A0
}

// gamemd 0x48BF40 ConnectionClass::Send_Packet(void *, int, int, char)
int ConnectionClass::Send_Packet(void const * buf, int buflen, int ack_req, unsigned char forward)
{
	CommHeaderType header = Read_Header(PacketBuf); // the bytes not written stay as they were
	header.MagicNumber = MagicNum;
	if (ack_req == 0) {
		header.Code = CommHeaderType::PACKET_DATA_NOACK;
		header.PacketID = static_cast<unsigned>(NumSendNoAck);
	} else {
		header.Code = CommHeaderType::PACKET_DATA_ACK;
		header.PacketID = static_cast<unsigned>(NumSendAck);
		// "NumSendAck = %d" to the compiled-out debug print.
	}
	if (SessionClass::Instance.GameMode == 4 && Game::Network::UseRouteServer) { // 0xA8B238, 0xA8DBA0
		header.Forward = forward;
	}
	std::memcpy(PacketBuf, &header, sizeof(header));
	if (MaxPacketLen < buflen) {
		// "MaxPacketLen = %d", "buflen = %d" (compiled out).
		return 0;
	}
	// The data is copied before Queue_Send refuses a packet longer than
	// MaxPacketLen with its header: up to 0x0E bytes past the buffer.
	if constexpr (Fixes::Enabled) {
		// FIX ConnectionSendOverrun: the executable copies the data before
		// Queue_Send refuses a packet longer than MaxPacketLen with its
		// header, writing up to 0x0E bytes past the packet buffer; this
		// refuses such a packet before the copy.
		if (buflen + 0x0E > MaxPacketLen) {
			return 0;
		}
	}
	if (buflen > 0) {
		std::memcpy(PacketBuf + 0x0E, buf, static_cast<std::size_t>(buflen));
	}
	if (Queue->Queue_Send(PacketBuf, buflen + 0x0E, nullptr, 0, 0) == 0) { // 0x48B410
		return 0;
	}
	if (ack_req != 0) {
		++NumSendAck;
	} else {
		++NumSendNoAck;
	}
	return 1;
}

// gamemd 0x48C040 ConnectionClass::Receive_Packet(void *, int)
int ConnectionClass::Receive_Packet(void const * buf, int buflen)
{
	CommHeaderType const header = Read_Header(buf);
	if (header.MagicNumber != MagicNum) {
		++unknown_18;
		return 0;
	}
	if (header.Code == CommHeaderType::PACKET_ACK) {
		// "Received ACK for packet %d" (compiled out). The first send
		// entry needing an acknowledgement with this id is acknowledged.
		for (int i = 0; i < Queue->SendQueued; ++i) {
			CommBufferClass::SendEntry * entry = Queue->Get_Send(i); // 0x48B720
			if (entry == nullptr) {
				continue;
			}
			CommHeaderType const sent = Read_Header(entry->Buffer);
			if (sent.PacketID == header.PacketID && sent.Code == CommHeaderType::PACKET_DATA_ACK) {
				entry->Flags |= CommBufferClass::FlagDone;
				break;
			}
		}
		return 1;
	}
	if (header.Code == CommHeaderType::PACKET_DATA_NOACK) {
		if (Queue->MaxReceive - Queue->ReceiveQueued < 2) {
			++unknown_14;
			// "Error - ConnectClass::Receive_Packet: ..." (compiled out).
			return 0;
		}
		if (Queue->Queue_Receive(buf, buflen, nullptr, 0) != 0) { // 0x48B750
			++NumRecNoAck;
			Lost = static_cast<int>(header.PacketID) - NumRecNoAck + 1;
			if (header.PacketID != 0) {
				PercentLost = static_cast<int>(100u - static_cast<unsigned>(NumRecNoAck * 100) / (header.PacketID + 1u));
			}
			return 1;
		}
		// "Error - unable to queue incoming packet" with the source file
		// "D:\ra2mdpost\Connect.CPP" and line 0x14C (compiled out).
		++unknown_14;
		return 0;
	}
	if (header.Code != CommHeaderType::PACKET_DATA_ACK) {
		return 0; // "Error - ConnectClass::Receive_Packet: invalid packet type" (compiled out)
	}
	// A packet to acknowledge: queued unless it came before (one seen
	// already, an id up to LastSeqID, is only acknowledged again).
	if (LastSeqID < header.PacketID || LastSeqID == 0xFFFFFFFFu) {
		bool queued = false;
		for (int i = 0; i < Queue->ReceiveQueued; ++i) {
			CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(i); // 0x48B9E0
			if (entry == nullptr) {
				continue;
			}
			CommHeaderType const old = Read_Header(entry->Buffer);
			if (old.Code == CommHeaderType::PACKET_DATA_ACK && old.PacketID == header.PacketID) {
				queued = true;
				break;
			}
		}
		if (!queued) {
			if (Queue->MaxReceive - Queue->ReceiveQueued < 2 && header.PacketID != LastSeqID + 1) {
				return 0; // the last two entries are kept for the next one in sequence
			}
			if (Queue->Queue_Receive(buf, buflen, nullptr, 0) == 0) {
				return 0;
			}
			++NumRecAck;
			// LastSeqID runs on over every packet now in sequence.
			unsigned id = header.PacketID;
			if (id == LastSeqID + 1) {
				for (;;) {
					LastSeqID = id;
					bool found = false;
					for (int i = 0; i < Queue->ReceiveQueued; ++i) {
						CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(i);
						if (entry == nullptr) {
							continue;
						}
						CommHeaderType const next = Read_Header(entry->Buffer);
						if (next.Code == CommHeaderType::PACKET_DATA_ACK && next.PacketID == LastSeqID + 1) {
							id = next.PacketID;
							found = true;
							break;
						}
					}
					if (!found) {
						break;
					}
				}
			}
		}
	}
	// The acknowledgement: 0x0E bytes from the stack of which the
	// executable sets the first eight (the rest is what lies there; zero
	// here). The Forward byte is the packet's over the route server, else 0.
	CommHeaderType ack;
	ack.MagicNumber = MagicNum;
	ack.Code = CommHeaderType::PACKET_ACK;
	ack.Forward = Game::Network::UseRouteServer ? header.Forward : 0;
	ack.PacketID = header.PacketID;
	// "Sending ACK for packet %d to be forwarded to %d" (compiled out).
	Send(&ack, 0x0E, nullptr, 0, Is_Second_Global(this), 0); // slot 9
	return 1;
}

// gamemd 0x48C320 ConnectionClass::Get_Packet(void *, int *)
int ConnectionClass::Get_Packet(void * buf, int * buflen)
{
	for (int i = 0; i < Queue->ReceiveQueued; ++i) {
		CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(i);
		if (entry == nullptr || (entry->Flags & CommBufferClass::FlagDone) != 0) {
			continue;
		}
		CommHeaderType const header = Read_Header(entry->Buffer);
		bool deliver = false;
		if (header.Code == CommHeaderType::PACKET_DATA_ACK && header.PacketID == LastReadID + 1) {
			LastReadID = header.PacketID;
			deliver = true;
		} else if (header.Code == CommHeaderType::PACKET_DATA_NOACK) {
			deliver = true;
		}
		if (deliver) {
			int const length = entry->BufLen - 0x0E;
			entry->Flags |= CommBufferClass::FlagDone;
			if (length > 0) {
				std::memcpy(buf, entry->Buffer + 0x0E, static_cast<std::size_t>(length));
			}
			*buflen = length;
			return 1;
		}
	}
	return 0;
}

// gamemd 0x48C3B0 ConnectionClass::Service()
int ConnectionClass::Service()
{
	if (Service_Send_Queue() != 0 && Service_Receive_Queue() != 0) { // slots 7 and 8
		return 1;
	}
	return 0;
}

// gamemd 0x48C590 ConnectionClass::Discard_Bad_Sends() (?)
int ConnectionClass::Discard_Bad_Sends()
{
	return 0;
}

// gamemd 0x48C3E0 ConnectionClass::Service_Send_Queue()
int ConnectionClass::Service_Send_Queue()
{
	// The entries acknowledged go (their response counted when they
	// needed an acknowledgement). Get_Send of an entry in the queue is never
	// null; the executable reads through it unchecked.
	for (int i = 0; i < Queue->SendQueued; ++i) {
		CommBufferClass::SendEntry * entry = Queue->Get_Send(i);
		if (entry == nullptr || (entry->Flags & CommBufferClass::FlagDone) == 0) {
			continue;
		}
		if (Read_Header(entry->Buffer).Code == CommHeaderType::PACKET_DATA_ACK) {
			Queue->Add_Delay(Now() - entry->FirstTime); // 0x48BA10
		}
		Queue->UnQueue_Send(nullptr, nullptr, i, nullptr, nullptr, nullptr); // 0x48B570
		--i;
	}
	bool bad = false;
	int const count = Queue->SendQueued;
	for (int i = 0; i < count; ++i) {
		CommBufferClass::SendEntry * entry = Queue->Get_Send(i);
		if (entry == nullptr || (entry->Flags & CommBufferClass::FlagDone) != 0) {
			continue;
		}
		unsigned const now = Now();
		if (RetryDelta < now - entry->LastTime) {
			Send(entry->Buffer, entry->BufLen, entry->ExtraBuffer, entry->ExtraLen, Is_Second_Global(this), entry->Port); // slot 9
			entry->LastTime = now;
			if (entry->SendCount == 0) {
				entry->FirstTime = now;
				if (Read_Header(entry->Buffer).Code == CommHeaderType::PACKET_DATA_NOACK) {
					entry->Flags |= CommBufferClass::FlagDone; // sent once is enough
				}
			} else {
				++Resends;
			}
			++entry->SendCount;
			if (MaxRetries != 0xFFFFFFFFu && MaxRetries < entry->SendCount) {
				bad = true;
				entry->Flags |= CommBufferClass::FlagBad;
			}
			if (Timeout != 0xFFFFFFFFu && Timeout < entry->LastTime - entry->FirstTime) {
				bad = true;
				entry->Flags |= CommBufferClass::FlagBad;
			}
		}
	}
	if (bad) {
		// "ConnectionClass::Service_Send_Queue ..." (compiled out).
		return 0;
	}
	return 1;
}

// gamemd 0x48C5A0 ConnectionClass::Service_Receive_Queue()
int ConnectionClass::Service_Receive_Queue()
{
	for (int i = 0; i < Queue->ReceiveQueued; ++i) {
		CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(i); // unchecked in the executable
		if (entry == nullptr || (entry->Flags & CommBufferClass::FlagDone) == 0) {
			continue;
		}
		CommHeaderType const header = Read_Header(entry->Buffer);
		if (header.Code == CommHeaderType::PACKET_DATA_NOACK || header.PacketID < LastSeqID) {
			Queue->UnQueue_Receive(nullptr, nullptr, i, nullptr, nullptr); // 0x48B890
			--i;
		}
	}
	return 1;
}

// Slot 9: the shared stub 0x4C9150 (xor eax, eax; ret), no marker: a
// body answering 0 keeps the class concrete (as waves 5b and 9a did). Every
// connection the executable makes is an IPXConnClass, whose slot 9 sends.
int ConnectionClass::Send(void const *, int, void const *, int, bool, unsigned short)
{
	return 0;
}

// gamemd 0x48C630 ConnectionClass::Command_Name(int) (?)
char const * ConnectionClass::Command_Name(int command)
{
	static char const * const names[3] = {"ADATA", "NDATA", "ACK"}; // 0x81D27C
	if (command >= 0 && command < 3) {
		return names[command];
	}
	return nullptr;
}
