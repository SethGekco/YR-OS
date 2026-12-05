#pragma once

#include <cstdint>

class ConnectionClass;

// (?) A modem as the registry describes it (0x1C bytes, made by 0x5BB6E0
// from its index 0 to 9, not converted: the network pass reaches it through
// a seam): seven strings of its own, null where the registry has none. The
// five after the port are the registry values ErrorControl_On,
// ErrorControl_Off, Compression_On, Compression_Off and FlowControl_Hard.
// Named by behavior.
struct ModemRegistryEntry
{
	// 0x5BBEE0 (the executable calls it through its jump 0x5BBED0): each
	// string that is there freed and its pointer nulled, in order.
	~ModemRegistryEntry();

	char * Name = nullptr;            // +0x00  the modem's name, null when there is no such modem
	char * Port = nullptr;            // +0x04  its port ("COM1")
	char * ErrorControlOn = nullptr;  // +0x08
	char * ErrorControlOff = nullptr; // +0x0C
	char * CompressionOn = nullptr;   // +0x10
	char * CompressionOff = nullptr;  // +0x14
	char * FlowControlHard = nullptr; // +0x18
};

struct SerialSettingsType;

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
// Service (slot 1) reads the serial port object (WinModemClass::Instance,
// 0xB72D20); the destructor deletes that object whatever the port's state
// (a test that keeps its own must clear the pointer first).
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

	// (?) The modem description (unknown_34) deleted when there is one (the
	// pointer is not cleared), Shutdown; then, when the port is open, the
	// port closed as Close_Port does (Shutdown again) - except that with no
	// serial port object nothing more is done; finally the serial port
	// object deleted when there still is one (WinModemClass::Instance
	// cleared). Slot 0 (0x5F3650) is the same with the object freed when
	// asked; the base ConnManClass's destructor is empty.
	~NullModemClass();

	// (?) Slot 1: the serial port read (WinModemClass::
	// Read_From_Serial_Port, into SerialBuffer after the SerialBufferUsed
	// bytes held) and the frames NullModemConnClass::Send writes found in
	// the bytes: the start mark 0xDABD (looked for from the first byte up
	// to the last but one), the length word, the mark 0xDEAF, the packet,
	// its checksum (NullModemConnClass::Checksum) and one more byte. A
	// frame whose second mark is wrong, whose length passes MaxPacketLen
	// or whose checksum is wrong (unknown_70 one more) is skipped by its
	// start mark; a whole frame goes to the connection (its Receive_Packet,
	// slot 3; refused: unknown_6C one more) and out of the buffer. Bytes of
	// a frame not complete yet are moved to the buffer's start; without a
	// start mark only the last byte is kept. One frame at most each call.
	// The answer is the connection's Service (slot 5) after any of it; 0
	// while not Connected.
	int Service();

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

	// (?) 0 for any argument (wave 21b). The null-modem dialog's code
	// calls it with 0 on its ways out (0x5EF74A, 0x5EF86A, 0x5EFE0E).
	// Named by behavior.
	int Change_Priority(int rank);

	// (?) The non-virtual copy: the connection's send queue count
	// (SendQueued), 0 without a connection.
	int Num_Send();

	// (?) The non-virtual copy of Num_Receive (0x5F1EC0, no caller reaches
	// it): the connection's receive queue count (ReceiveQueued), 0 without
	// a connection.
	int Num_Receive();

	// (?) The serial port object's Send_Command_To_Modem (slot 7) with the
	// arguments and a line delay of -1 (0x5F34A0, a __stdcall that does not
	// use an object; WinModemClass::Instance read unchecked; no caller
	// reaches it). Named by behavior.
	static int Send_Modem_Command(char const * command, char terminator, char * buffer, int length, int delay,
		int retries);

	// (?) `text` as a number (atoi) when every character is a digit
	// (isdigit), else -1 (0x5F34D0, a __stdcall; no caller reaches it).
	// The empty text is atoi's 0. Named by behavior.
	static int Verify_And_Convert_To_Int(char const * text);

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

	// Wave 17a (network pass, step 3).

	// (?) The serial port opened for a game. PortHandle first takes the
	// serial port object's (WinModemClass::Get_Port_Handle; -1 without
	// one). Without a connection one is made (operator new, 0x54 bytes:
	// NullModemConnClass(NumSend, NumReceive, MaxPacketLen, MagicNum)) and
	// given RetryDelta, MaxRetries and Timeout; then SerialBuffer
	// ((the connection's MaxPacketLen + 11) x NumReceive bytes, its size
	// kept in SerialBufferSize), unknown_04 (MaxPacketLen bytes) and the
	// echo buffer unknown_0C (unknown_10 bytes) are made. An existing
	// connection is kept as it is. SerialBufferUsed and unknown_14 cleared;
	// the serial port object made when there is none (WinModemClass::
	// Instance). The port by its number: 0x3F8 "COM1", 0x2F8 "COM2", 0x3E8
	// "COM3", 0x2E8 "COM4"; 1 the modem named `devName` (Find_Modem_Port);
	// any other none (null). The port opened (WinModemClass slot 1) with
	// `baud`, `parity`, `wordLength` and `stopBits` (`irq` is not looked
	// at); on success the connection's Init takes the handle, Connected is
	// set and the answer is 1; else 0 (the connection and buffers stay).
	// The progress prints are compiled out.
	int Init(int port, int irq, char const * devName, int baud, char parity, int wordLength, int stopBits);

	// (?) Whether the port of `settings` (its Port, Baud and ModemName)
	// cannot be used: the serial port object made when there is none, else
	// its port closed; the port by number as Init maps it (1: the modem
	// named ModemName); a number Init does not know answers 1 at once. The
	// port opened (slot 1) at the settings' Baud, no parity, 8 bits, one
	// stop bit: 1 when it cannot be; else it is closed again and the answer
	// is 0. Named by behavior.
	int Detect_Port(SerialSettingsType const * settings);

	// Not a game function: Init's and Detect_Port's modem search (inline in
	// both). unknown_34 (a modem description) deleted when there is one;
	// then the registry's modems 0 to 9 made in turn (each kept in
	// unknown_34 while it is looked at): the first whose Name is `name`
	// (a byte compare) stays in unknown_34 and its Port is the answer; each
	// other one is deleted and unknown_34 cleared. Without a match the
	// answer is `name` itself.
	char const * Find_Modem_Port(char const * name);

	// (?) The port closed when it is open (PortHandle not -1) and there is
	// a serial port object: WinModemClass::Serial_Port_Close, the object
	// deleted (its slot 0) and WinModemClass::Instance cleared, PortHandle
	// -1, then Shutdown. Named by behavior.
	void Close_Port();

	// (?) The modem told to hang up; nothing (false) when the port is not
	// open or there is no serial port object. Bit 0 of SessionClass::
	// ModemFlags is cleared while the modem is talked to (the callback then
	// leaves the port alone) and set again at every end. "AT" (a carriage
	// return after it; up to 81 bytes of answer, 90 ticks, one try) - OK
	// (2) answers true at once. Else DTR dropped (slot 4), a wait of 53
	// ticks (0x4A50A0), DTR raised and "AT" again: OK answers true. Else
	// the modem's talk read off (slot 5, from unknown_2C ticks, while time
	// is left), the escape (unknown_30 three times) written to the port, the
	// answers read again until one starts "OK" or the time is up; then
	// "ATH" (unknown_28 ticks): anything but OK answers false; then "ATZ"
	// (60 ticks): OK answers true, else false. Named by behavior.
	bool Hangup_Modem();

	// (?) The serial port object's echo function set (its slot 8; the
	// object read unchecked). Named by behavior.
	void Setup_Modem_Echo(void (*echo)(char));

	// (?) The echo buffer of the game's one (NullModemClass::Instance's
	// unknown_0C, read through the global, not `this`): each carriage
	// return made 1 and each line feed 2, up to its end (read unchecked).
	// Named by behavior.
	void Mark_Line_Ends();

	// (?) The echo buffer emptied: its first byte and its count
	// (unknown_14) cleared. Named by behavior.
	void Clear_Echo_Buffer();

	// (?) The modem's lines (the serial port object's slot 3) with RLSD
	// (0x80, the carrier) taken off when the modem answers "AT" with OK (it
	// is taking commands, so no call is up); the object is read unchecked.
	// Named by behavior.
	unsigned Get_Modem_Status();

	// (?) A free function: unless a recording plays back (Unsorted::
	// RecordingFlag bit 1), a modem game's (GameMode 1) modem hung up
	// (Hangup_Modem); then the port closed (Close_Port), both on the game's
	// one. Named by behavior.
	static void Close_Modem();

	// (?) A free function: unless a recording plays back, a sign-off packet
	// (0x6F bytes, cleared, kind 0x13 in its first byte) sent twice without
	// acknowledgement through the game's one (Send_Message), then the port
	// served (Service) for 30 ticks of the tick stopwatch. Named by
	// behavior.
	static void Sign_Off();

	void * VTablePlaceholder = nullptr;   // +0x00  0x7EEFDC in the executable
	char * unknown_04 = nullptr;          // +0x04  (?) a buffer of MaxPacketLen bytes (Init)
	int MaxPacketLen = 0;                 // +0x08  (?) the connection's packet length
	char * unknown_0C = nullptr;          // +0x0C  (?) the modem's echo: a buffer of unknown_10 bytes (Init) the echo function 0x5F1350 adds to
	int unknown_10 = 0;                   // +0x10  (the constructor: 500)
	int unknown_14 = 0;                   // +0x14  (?) the echo's count (Init: 0)
	int unknown_18 = 0;                   // +0x18  (the constructor: -1)
	int unknown_1C = 0;                   // +0x1C
	int unknown_20 = 0;                   // +0x20
	int unknown_24 = 0;                   // +0x24  (the constructor: 3000)
	int unknown_28 = 0;                   // +0x28  (the constructor: 1200) the ticks Hangup_Modem gives "ATH"
	int unknown_2C = 0;                   // +0x2C  (the constructor: 60) the ticks Hangup_Modem reads the modem's talk for
	char unknown_30 = 0;                  // +0x30  (the constructor: '+') the modem's escape character
	ModemRegistryEntry * unknown_34 = nullptr; // +0x34  (?) the modem Init and Detect_Port found by name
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
