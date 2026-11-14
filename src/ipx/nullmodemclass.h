#pragma once

#include <cstdint>

class ConnectionClass;

// The serial (null-modem and modem) connection manager (the RTTI name
// NullModemClass, derived from ConnManClass as IPXManagerClass is; vtable
// 0x7EEFDC, 16 slots, the first 16 of IPXManagerClass's table in meaning;
// 0x74 bytes; the game's one at 0xA8EA70). Not in YRpp: the names are
// chosen by behavior and from the matching IPXManagerClass slots. Its one
// connection (+0x38) is the 0x54-byte connection 0x5EF100 makes (a
// ConnectionClass, not converted). Like IPXManagerClass it is not
// polymorphic here (VTablePlaceholder): its slot functions are plain
// members. The executable has a second, non-virtual copy of three of them
// (Send_Message, Get_Message, Num_Send), called by the modem dialogs.
//
// Not converted: Init 0x5F16E0, Service (slot 1, 0x5F1C60), the phone
// book set-up 0x5F19E0, the port close 0x5F1B70 and the destructor
// 0x5F1650 / 0x5F3650 (slot 0): they reach the serial port object at
// 0xB72D20 (0x774000..0x776000). The object here owns nothing at its end.
class NullModemClass
{
public:
	// The game's one (0xA8EA70), built by the initializer 0x4E8060 with
	// NullModemClass(0x10, 0x10, 0xEC, 0x1234).
	static NullModemClass Instance;

	// Not in the executable: an empty manager, for tests.
	NullModemClass() = default;

	// (?) The queue sizes and the packet length for Init's connection,
	// and its magic number; the timing a RetryDelta of 60, no retry limit
	// and a Timeout of 1200; the rest as the fields below give them.
	NullModemClass(int numsend, int numreceive, int maxlen, unsigned short magicnum);

	// (?) Slot 4 (?): Connected: 1 while the port is open (Shutdown clears
	// it).
	int Num_Connections();

	// (?) The connection deleted (through its slot 0, when there is one)
	// and the three buffers freed, each pointer cleared; Connected cleared.
	// Answers 1.
	int Shutdown();

	// (?) The connection's send queue emptied (CommBufferClass::
	// Init_Send_Queue, when there is a connection). Answers 1.
	int Init_Send_Queue();

	// (?) Slot 13: the timing kept, and set on the connection (read
	// unchecked); `global` is not looked at.
	void Set_Timing(int retrydelta, int maxretries, int timeout, bool global);

	// (?) Slot 14: Set_Timing with `global` set (through the table).
	void Set_Global_Timing(int retrydelta, int maxretries, int timeout);

	// (?) The non-virtual copy of slot 2 (three arguments): `buflen` bytes
	// of `buf` queued on the connection (its Send_Packet, slot 2, with
	// `ack_req` and no Forward byte) while Connected; 0 otherwise. A
	// refusal counts in SendOverflows.
	int Send_Message(void const * buf, int buflen, int ack_req);

	// (?) Slot 2: Send_Message's work; `id` is not looked at.
	int Send_Private_Message(void const * buf, int buflen, int ack_req, int id);

	// (?) The non-virtual copy of slot 3: the connection's next packet
	// (its Get_Packet, slot 4) while Connected; 0 otherwise.
	int Get_Message(void * buf, int * buflen);

	// (?) Slot 3: Get_Message's work; `*id` is left as it is.
	int Get_Private_Message(void * buf, int * buflen, int * id);

	// (?) Slots 5 and 6: 0 for any `id`.
	int Connection_ID(int index);
	int Connection_Index(int id);

	// (?) The non-virtual copy: the connection's send queue count
	// (SendQueued), 0 without a connection.
	int Num_Send();

	// (?) Slots 7 and 9 (the id is not looked at): the same.
	int Global_Num_Send();
	int Num_Send(int id);

	// (?) Slots 8 and 10: its receive queue count (ReceiveQueued).
	int Global_Num_Receive();
	int Num_Receive(int id);

	// (?) Slot 11: the connection's queue starts its response times from 0
	// (CommBufferClass::Reset_Response_Time(true)) whatever `reset` says.
	void Reset_Response_Time(bool reset);

	// (?) Slot 12: the connection's average response time
	// (CommBufferClass::AverageResponse); 0 without a connection.
	unsigned Response_Time();

	// (?) The packet (its header first) of the first send entry still to
	// be acknowledged: not done, its code PACKET_DATA_ACK (0). Null when
	// there is none. The connection is read unchecked.
	char * First_Unacknowledged();

	// (?) Slot 15: CommBufferClass::Configure of the connection's queue
	// (when there is a connection) with the five values; `index` is not
	// looked at.
	void Configure_Queue(int index, int value44, int value48, int value4C, int value50, int value54);

	void * VTablePlaceholder = nullptr;   // +0x00  0x7EEFDC in the executable
	char * unknown_04 = nullptr;          // +0x04  (?) a buffer of MaxPacketLen bytes (Init)
	int MaxPacketLen = 0;                 // +0x08  (?) the connection's packet length
	char * unknown_0C = nullptr;          // +0x0C  (?) a buffer of unknown_10 bytes (Init)
	int unknown_10 = 0;                   // +0x10  (the constructor: 500)
	int unknown_14 = 0;                   // +0x14  (Init: 0)
	int unknown_18 = 0;                   // +0x18  (the constructor: -1)
	int unknown_1C = 0;                   // +0x1C
	int unknown_20 = 0;                   // +0x20
	int unknown_24 = 0;                   // +0x24  (the constructor: 3000)
	int unknown_28 = 0;                   // +0x28  (the constructor: 1200)
	int unknown_2C = 0;                   // +0x2C  (the constructor: 60)
	char unknown_30 = 0;                  // +0x30  (the constructor: '+')
	void * unknown_34 = nullptr;          // +0x34  (?) the 0x1C-byte phone book entry 0x5F19E0 makes
	ConnectionClass * Connection = nullptr; // +0x38  the one connection (Init)
	int Connected = 0;                    // +0x3C  (?) set while the port is open
	int PortHandle = 0;                   // +0x40  (?) the serial port's handle, -1 when closed (the constructor: -1)
	int NumSend = 0;                      // +0x44  (?) the connection's send queue size
	int NumReceive = 0;                   // +0x48  (?) its receive queue size
	std::uint16_t MagicNum = 0;           // +0x4C  (?) its magic number
	char * SerialBuffer = nullptr;        // +0x50  (?) the bytes read from the port, (packet length + 11) * NumReceive
	int SerialBufferSize = 0;             // +0x54
	unsigned SerialBufferUsed = 0;        // +0x58
	int RetryDelta = 0;                   // +0x5C  (the constructor: 60)
	int MaxRetries = 0;                   // +0x60  (the constructor: -1)
	int Timeout = 0;                      // +0x64  (the constructor: 1200)
	int SendOverflows = 0;                // +0x68  (?) Send_Message refusals
	int unknown_6C = 0;                   // +0x6C
	int unknown_70 = 0;                   // +0x70
};
