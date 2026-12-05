#pragma once

class CommBufferClass;

// The header a connection's packets start with (0x0E bytes; the global
// channel's carries the product id after it, 0x10 bytes). Read and written
// through memcpy at the packet's start; the names are chosen by behavior
// and by the executable's debug texts (PACKET_DATA_ACK and the rest).
#pragma pack(push, 1)
struct CommHeaderType
{
	enum : unsigned char
	{
		PACKET_DATA_ACK = 0,   // data to be acknowledged
		PACKET_DATA_NOACK = 1, // data needing no acknowledgement
		PACKET_ACK = 2,        // the acknowledgement of a PACKET_DATA_ACK
	};

	unsigned short MagicNumber = 0; // +0x00  the connection's
	unsigned char Code = 0;         // +0x02
	unsigned char Forward = 0;      // +0x03  (?) the route server's channel byte (Internet games over the route server)
	unsigned PacketID = 0;          // +0x04
	unsigned Unknown08 = 0;         // +0x08  (?) zeroed as the packet goes out
	unsigned short RoutePort = 0;   // +0x0C  (?) the port the route server forwards to (0 when not routed)
};
#pragma pack(pop)
static_assert(sizeof(CommHeaderType) == 0x0E);

// One connection of the network code (the RTTI name; vtable 0x7E51B4, 10
// slots; 0x4C bytes): a CommBufferClass queue and the packet bookkeeping
// over it. Packets go out through slot 9 (Send), which this class answers
// with 0 (the derived classes send). Names are the executable's debug
// texts' (Service_Send_Queue, Receive_Packet, NumSendAck, MaxPacketLen) or
// chosen by behavior.
class ConnectionClass
{
public:
	// Not in the executable: an empty connection without queue or packet
	// buffer, for tests that set the fields they need.
	ConnectionClass() = default;

	// The packet buffer (`maxlen` + 0x0E bytes, MaxPacketLen) and the
	// queue (`numsend` and `numreceive` entries of MaxPacketLen bytes and
	// `extralen` bytes of extra data); the timing as given. Init is not
	// run here.
	ConnectionClass(int numsend, int numreceive, int maxlen, unsigned short magicnum, unsigned retrydelta,
		unsigned maxretries, unsigned timeout, int extralen);

	// Slot 0: the packet buffer and the queue (through its slot 0) freed.
	virtual ~ConnectionClass();

	ConnectionClass(ConnectionClass const &) = delete;
	ConnectionClass & operator=(ConnectionClass const &) = delete;

	// Slot 1: the counters cleared, LastSeqID and LastReadID -1, the queue
	// emptied (CommBufferClass::Init).
	virtual void Init();

	// Slot 2: `buflen` bytes of `buf` behind a header (PACKET_DATA_ACK
	// with the next NumSendAck when `ack_req`, else PACKET_DATA_NOACK with
	// NumSendNoAck; in an Internet game over the route server the header's
	// Forward byte is `forward`) queued for sending; 1 (that counter one
	// more) when queued, 0 when the packet is too long or the queue full.
	virtual int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char forward);

	// Slot 3: a packet that came in (`buflen` bytes with the header) taken
	// in: see the definition. 1 when handled.
	virtual int Receive_Packet(void const * buf, int buflen);

	// Slot 4: the oldest packet not read yet that may be read now (no
	// acknowledgement needed, or the next in sequence after LastReadID) is
	// copied into `buf` without its header, `*buflen` its length; it is
	// marked read. 0 when there is none.
	virtual int Get_Packet(void * buf, int * buflen);

	// Slot 5: Service_Send_Queue, then (when that answered nonzero)
	// Service_Receive_Queue; 1 when both answered nonzero.
	virtual int Service();

	// (?) Slot 6: answers 0 here (IPXGlobalConnClass: the sends given up
	// on, dropped and counted). Named by behavior.
	virtual int Discard_Bad_Sends();

	// Slot 7: the send queue served: acknowledged entries are dropped
	// (their response time counted when they needed one), entries whose
	// RetryDelta has passed are sent again (Send) and those past MaxRetries
	// or Timeout marked bad. 0 when any was marked bad this time.
	virtual int Service_Send_Queue();

	// Slot 8: the receive queue served: read entries that need no
	// acknowledgement or are older than LastSeqID are dropped. Answers 1.
	virtual int Service_Receive_Queue();

	// Slot 9: sends `buflen` bytes of `buf` (with `extralen` bytes of
	// `extrabuf`; through the alternate socket when `alternate`, to `port`).
	// This class sends nothing: the slot is the executable's shared stub
	// 0x4C9150 (xor eax, eax), answering 0.
	virtual int Send(void const * buf, int buflen, void const * extrabuf, int extralen, bool alternate, unsigned short port);

	CommBufferClass * Queue = nullptr;  // +0x04  the connection's queues
	int Resends = 0;                    // +0x08  packets sent again
	int Lost = 0;                       // +0x0C  (?) packets missed among those needing no acknowledgement
	int PercentLost = 0;                // +0x10
	int unknown_14 = 0;                 // +0x14  (?) packets refused for want of room (the debug text's first "Missed")
	int unknown_18 = 0;                 // +0x18  (?) packets with another magic number (its second)
	int MaxPacketLen = 0;               // +0x1C  the largest packet with its header
	char * PacketBuf = nullptr;         // +0x20  MaxPacketLen bytes the packets are built in
	unsigned short MagicNum = 0;        // +0x24
	// The connection's timing, in 1/60 s steps; -1 for no limit.
	unsigned RetryDelta = 0;            // +0x28
	unsigned MaxRetries = 0;            // +0x2C
	unsigned Timeout = 0;               // +0x30
	int NumRecNoAck = 0;                // +0x34  (?) PACKET_DATA_NOACK packets queued as received
	int NumRecAck = 0;                  // +0x38  (?) PACKET_DATA_ACK packets queued as received
	int NumSendNoAck = 0;               // +0x3C
	int NumSendAck = 0;                 // +0x40
	unsigned LastSeqID = 0;             // +0x44  (?) the last PACKET_DATA_ACK in sequence; -1 for none
	unsigned LastReadID = 0;            // +0x48  (?) the last PACKET_DATA_ACK read; -1 for none

public:
	// (?) The name of packet command `command`: "ADATA", "NDATA" or "ACK"
	// (the table at 0x81D27C) for 0 to 2, null for any other. A __fastcall
	// (the command in ECX). No caller in the executable. Named by behavior.
	static char const * Command_Name(int command);
};
