#pragma once

#include "ipx/ipxconnclass.h"

// The connection global (out-of-band) packets go over (the RTTI name; the
// type of IPXManagerClass::GlobalChannel and IPXGlobalConn2; vtable
// 0x7EC10C, 18 slots; 0xDC bytes). Its packets carry a 0x10-byte header
// (CommHeaderType and the product id) and the address they came from or
// go to as the queue entries' extra data (12 bytes); it remembers the
// addresses and ids of the last packets it acknowledged, in a ring of as
// many as its receive queue holds, to acknowledge a packet sent again
// without queuing it twice. Names are chosen by behavior.
class IPXGlobalConnClass : public IPXConnClass
{
public:
	// Not in the executable: an empty connection, for tests.
	IPXGlobalConnClass() = default;

	// IPXConnClass's (packets `maxlen` + 2 bytes, no address, id 0, the
	// empty name, 12 bytes of extra data), the product id, and the ring
	// of `numreceive` addresses (each the broadcast address) and ids (each
	// -1).
	IPXGlobalConnClass(int numsend, int numreceive, int maxlen, unsigned short productid, unsigned short magicnum);

	// Slot 0 (0x540670 with the flag): the ring freed, then
	// ConnectionClass's.
	~IPXGlobalConnClass() override;

	// Slots 2, 3 and 4: ConnectionClass's bodies (the derived class
	// declares them again beside its own overloads).
	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char forward) override;
	int Receive_Packet(void const * buf, int buflen) override;
	int Get_Packet(void * buf, int * buflen) override;

	// (?) Slot 6: the send entries given up on (bad and not acknowledged)
	// are dropped; answers how many.
	int Discard_Bad_Sends() override;

	// (?) Slot 8: every read entry of the receive queue is dropped.
	// Answers 1.
	int Service_Receive_Queue() override;

	// (?) Slot 9: the extra data is the address to send to. The broadcast
	// address: the packet is broadcast (IPXConnClass::Broadcast). Else
	// Send_To that address; in a LAN game with the translation set
	// (unknown_C4) and the address's first four bytes those at +0xBA, the
	// network number at +0xBE is used and no port.
	int Send(void const * buf, int buflen, void const * extrabuf, int extralen, bool alternate,
		unsigned short port) override;

	// (?) Slot 10: IPXConnClass::Send_To's work for the global channel:
	// over the route server (with unknown_C8 set) a packet without a
	// Forward byte gets the channel of the player the address (with
	// `port`) belongs to, 1 when that has none; the interface's WriteTo
	// is told whether unknown_C8 is clear. Answers 1.
	int Send_To(void * buf, int buflen, IPXAddressClass const * address, void const * network, bool alternate,
		unsigned short port) override;

	// (?) Slot 11: `buflen` bytes of `buf` queued for `address` (the
	// broadcast address when null) behind the 0x10-byte header:
	// PACKET_DATA_ACK when `ack_req` and an address are given, else
	// PACKET_DATA_NOACK; the id `id` when not 0, else the queue's send
	// total; the product id. Queue_Send's answer.
	virtual int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req,
		unsigned short port, int id);

	// (?) Slot 12: a packet that came in from `address` (its port set to
	// `port` when not 0) taken in. Answers 0 for another magic number,
	// else 1: an acknowledgement is acknowledged, a PACKET_DATA_NOACK
	// queued, a PACKET_DATA_ACK queued (unless the ring says it came
	// before), remembered in the ring and acknowledged.
	virtual int Receive_Packet(void const * buf, int buflen, IPXAddressClass const * address, unsigned short port);

	// (?) Slot 14: as slot 13 (declared below it: the executable's compiler
	// puts a name's virtual overloads together, the last declared first)
	// for the entry the index table names at `index` (an index up to the
	// count, that one included), not marked read; `*id` its packet id when
	// given.
	virtual int Get_Packet(int index, void * buf, int * buflen, IPXAddressClass * address,
		unsigned short * productid, int * id);

	// (?) Slot 13: the first packet of the receive queue when it is not
	// read: copied without its header into `buf` (`*buflen`), with the
	// sender's address and its product id; marked read. 0 when there is
	// none.
	virtual int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid);

	// (?) Slot 15: marks the receive entry at `index` read (an index below
	// the count).
	virtual void Mark_Read(int index);

	// (?) Slot 16: the send entries not acknowledged whose address is on
	// the same computer as `address` and whose port is `port` are dropped;
	// answers how many.
	virtual int Discard_Sends_To(IPXAddressClass const * address, unsigned short port);

	// (?) Slot 17: the receive entries older than `age` (their time plus
	// `age` below the tick stopwatch, signed) are dropped, their ids
	// forgotten in the ring.
	virtual void Discard_Old_Receives(unsigned age);

	// (?) While IPXConnClass::Configured is set, the network number
	// translation (unknown_C4) is turned off; `value` is not looked at.
	// Named by behavior.
	void Clear_Translation(int value);

	unsigned short ProductID = 0;          // +0xB8
	unsigned char unknown_BA[4] = {};      // +0xBA  (?) a network number Send translates
	unsigned char unknown_BE[4] = {};      // +0xBE  (?) the one it becomes
	int unknown_C4 = 0;                    // +0xC4  (?) the translation is on
	bool unknown_C8 = false;               // +0xC8  (?) routed through the route server (the constructor: 1)
	IPXAddressClass * LastAddresses = nullptr; // +0xCC  the ring's addresses
	int * LastPacketIDs = nullptr;         // +0xD0  the ring's ids
	int LastCount = 0;                     // +0xD4  the ring's size (the receive queue's)
	int LastIndex = 0;                     // +0xD8  where the next goes
};
