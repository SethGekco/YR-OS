#include "ipx/nullmodemclass.h"

#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemconnclass.h"
#include "serial/winmodemclass.h"
#include "game/globals.h"
#include "lobby/modemregistry.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fixes.h"
#include "runtime/timer.h"
#include "session/sessionclass.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

// gamemd 0x4E8060 NullModemClass::Instance initializer (?)
// gamemd 0x4E8090 NullModemClass::Instance exit routine (?)
// With the atexit destructor 0x4E8090, which runs 0x5F1650.
NullModemClass NullModemClass::Instance(0x10, 0x10, 0xEC, 0x1234); // 0xA8EA70

// gamemd 0x5BBEE0 ModemRegistryEntry::~ModemRegistryEntry() (?)
ModemRegistryEntry::~ModemRegistryEntry()
{
	char ** const strings[7] = {&Name, &Port, &ErrorControlOn, &ErrorControlOff, &CompressionOn, &CompressionOff,
		&FlowControlHard}; // +0x00 .. +0x18
	for (char ** string : strings) {
		if (*string != nullptr) {
			::operator delete(*string); // 0x7C8B3D
			*string = nullptr;
		}
	}
}

// gamemd 0x5F15C0 NullModemClass::NullModemClass(int, int, int, unsigned short) (?)
NullModemClass::NullModemClass(int numsend, int numreceive, int maxlen, unsigned short magicnum)
{
	NumSend = numsend;       // +0x44
	NumReceive = numreceive; // +0x48
	MaxPacketLen = maxlen;   // +0x08
	MagicNum = magicnum;     // +0x4C
	unknown_2C = 0x3C;
	RetryDelta = 0x3C;       // +0x5C
	PortHandle = -1;         // +0x40
	Connection = nullptr;
	SerialBuffer = nullptr;
	unknown_04 = nullptr;
	unknown_10 = 500;
	unknown_0C = nullptr;
	unknown_18 = -1;
	unknown_1C = 0;
	unknown_20 = 0;
	unknown_24 = 3000;
	unknown_28 = 0x4B0;
	unknown_30 = 0x2B;
	SendOverflows = 0;       // +0x68
	unknown_6C = 0;
	unknown_70 = 0;
	Connected = 0;           // +0x3C
	MaxRetries = -1;         // +0x60
	Timeout = 0x4B0;         // +0x64
	unknown_34 = nullptr;
}

// gamemd 0x5F1650 NullModemClass::~NullModemClass() (?)
// gamemd 0x5F3650 NullModemClass::~NullModemClass() (deleting) (?)
NullModemClass::~NullModemClass()
{
	if (unknown_34 != nullptr) { // +0x34
		delete unknown_34; // 0x5BBED0 (a jump to the destructor 0x5BBEE0), 0x7C8B3D; the pointer is left as it is
	}
	Shutdown(); // 0x5F1960
	if (PortHandle != -1) { // +0x40: Close_Port in line
		if (WinModemClass::Instance == nullptr) {
			return;
		}
		WinModemClass::Instance->Serial_Port_Close(); // 0x774950
		delete WinModemClass::Instance;
		WinModemClass::Instance = nullptr;
		PortHandle = -1;
		Shutdown();
	}
	if (WinModemClass::Instance != nullptr) {
		delete WinModemClass::Instance; // slot 0 with the flag
		WinModemClass::Instance = nullptr;
	}
}

// gamemd 0x5F1950 NullModemClass::Num_Connections() (?)
int NullModemClass::Num_Connections()
{
	return Connected; // +0x3C
}

// gamemd 0x5F1960 NullModemClass::Shutdown() (?)
int NullModemClass::Shutdown()
{
	if (Connection != nullptr) {
		delete Connection; // its slot 0 with the flag
		Connection = nullptr;
	}
	if (SerialBuffer != nullptr) {
		::operator delete(SerialBuffer); // 0x7C8B3D
		SerialBuffer = nullptr;
	}
	if (unknown_04 != nullptr) {
		::operator delete(unknown_04);
		unknown_04 = nullptr;
	}
	if (unknown_0C != nullptr) {
		::operator delete(unknown_0C);
		unknown_0C = nullptr;
	}
	Connected = 0;
	return 1;
}

// gamemd 0x5F19C0 NullModemClass::Init_Send_Queue() (?)
int NullModemClass::Init_Send_Queue()
{
	if (Connection != nullptr) {
		Connection->Queue->Init_Send_Queue(); // 0x48B390
	}
	return 1;
}

// gamemd 0x5F1BC0 NullModemClass::Set_Timing(int, int, int, bool) (?)
void NullModemClass::Set_Timing(int retrydelta, int maxretries, int timeout, bool)
{
	MaxRetries = maxretries; // +0x60
	Timeout = timeout;       // +0x64
	RetryDelta = retrydelta; // +0x5C
	// The connection is read without a check (Init made it).
	Connection->RetryDelta = static_cast<unsigned>(retrydelta); // +0x28
	Connection->MaxRetries = static_cast<unsigned>(MaxRetries); // +0x2C
	Connection->Timeout = static_cast<unsigned>(Timeout);       // +0x30
}

// gamemd 0x5F3540 NullModemClass::Set_Global_Timing(int, int, int) (?)
void NullModemClass::Set_Global_Timing(int retrydelta, int maxretries, int timeout)
{
	Set_Timing(retrydelta, maxretries, timeout, true); // slot 13
}

// gamemd 0x5F1BF0 NullModemClass::Send_Message(void *, int, int) (?)
int NullModemClass::Send_Message(void const * buf, int buflen, int ack_req)
{
	if (Connected == 0) {
		return 0;
	}
	int const sent = Connection->Send_Packet(buf, buflen, ack_req, 0); // slot 2
	if (sent == 0) {
		++SendOverflows; // +0x68
	}
	return sent;
}

// gamemd 0x5F3560 NullModemClass::Send_Private_Message(void *, int, int, int) (?)
int NullModemClass::Send_Private_Message(void const * buf, int buflen, int ack_req, int)
{
	// Send_Message's body again (a copy in the executable).
	if (Connected == 0) {
		return 0;
	}
	int const sent = Connection->Send_Packet(buf, buflen, ack_req, 0); // slot 2
	if (sent == 0) {
		++SendOverflows;
	}
	return sent;
}

// gamemd 0x5F1C30 NullModemClass::Get_Message(void *, int *) (?)
int NullModemClass::Get_Message(void * buf, int * buflen)
{
	if (Connected == 0) {
		return 0;
	}
	return Connection->Get_Packet(buf, buflen); // slot 4
}

// gamemd 0x5F35A0 NullModemClass::Get_Private_Message(void *, int *, int *) (?)
int NullModemClass::Get_Private_Message(void * buf, int * buflen, int *)
{
	if (Connected == 0) {
		return 0;
	}
	return Connection->Get_Packet(buf, buflen); // slot 4
}

// gamemd 0x5F3440 NullModemClass::Change_Priority(int) (?)
int NullModemClass::Change_Priority(int)
{
	return 0;
}

// gamemd 0x5F3520 NullModemClass::Connection_ID(int) (?)
int NullModemClass::Connection_ID(int)
{
	return 0;
}

// gamemd 0x5F3530 NullModemClass::Connection_Index(int) (?)
int NullModemClass::Connection_Index(int)
{
	return 0;
}

// gamemd 0x5F1EA0 NullModemClass::Num_Send() (?)
int NullModemClass::Num_Send()
{
	if (Connection != nullptr) {
		return Connection->Queue->SendQueued; // +0x28
	}
	return 0;
}

// gamemd 0x5F1EC0 NullModemClass::Num_Receive() (?)
int NullModemClass::Num_Receive()
{
	if (Connection != nullptr) { // +0x38
		return Connection->Queue->ReceiveQueued; // +0x04, +0x38
	}
	return 0;
}

// gamemd 0x5F34A0 NullModemClass::Send_Modem_Command(char const *, char, char *, int, int, int) (?)
int NullModemClass::Send_Modem_Command(char const * command, char terminator, char * buffer, int length, int delay,
	int retries)
{
	return WinModemClass::Instance->Send_Command_To_Modem(command, terminator, buffer, length, delay, retries,
		-1); // 0xB72D20; slot 7
}

// gamemd 0x5F34D0 NullModemClass::Verify_And_Convert_To_Int(char const *) (?)
int NullModemClass::Verify_And_Convert_To_Int(char const * text)
{
	int const length = static_cast<int>(std::strlen(text));
	for (int i = 0; i < length; ++i) {
		// isdigit (0x7C998C) of the sign-extended byte (movsx). A byte
		// above 0x7F is a negative index into the C library's table in
		// the executable (what lies before it); taken as no digit here.
		int const c = static_cast<signed char>(text[i]);
		if (c < '0' || c > '9') {
			return -1;
		}
	}
	return std::atoi(text); // 0x7C9BFD
}

// gamemd 0x5F35D0 NullModemClass::Global_Num_Send() (?)
int NullModemClass::Global_Num_Send()
{
	if (Connection != nullptr) {
		return Connection->Queue->SendQueued;
	}
	return 0;
}

// gamemd 0x5F35F0 NullModemClass::Global_Num_Receive() (?)
int NullModemClass::Global_Num_Receive()
{
	if (Connection != nullptr) {
		return Connection->Queue->ReceiveQueued; // +0x38
	}
	return 0;
}

// gamemd 0x5F3610 NullModemClass::Num_Send(int) (?)
int NullModemClass::Num_Send(int)
{
	if (Connection != nullptr) {
		return Connection->Queue->SendQueued;
	}
	return 0;
}

// gamemd 0x5F3630 NullModemClass::Num_Receive(int) (?)
int NullModemClass::Num_Receive(int)
{
	if (Connection != nullptr) {
		return Connection->Queue->ReceiveQueued;
	}
	return 0;
}

// gamemd 0x5F1F00 NullModemClass::Reset_Response_Time(bool) (?)
void NullModemClass::Reset_Response_Time(bool)
{
	if (Connection != nullptr) {
		Connection->Queue->Reset_Response_Time(true); // 0x48BAA0 with 1
	}
}

// gamemd 0x5F1EE0 NullModemClass::Response_Time() (?)
unsigned NullModemClass::Response_Time()
{
	if (Connection != nullptr) {
		return Connection->Queue->AverageResponse(); // 0x48BA80
	}
	return 0;
}

// gamemd 0x5F1F20 NullModemClass::First_Unacknowledged() (?)
char * NullModemClass::First_Unacknowledged()
{
	// The count is read again through the connection on every step.
	for (int i = 0; i < Connection->Queue->SendQueued; ++i) {
		CommBufferClass::SendEntry * const entry = Connection->Queue->Get_Send(i); // 0x48B720
		if (entry != nullptr && entry->Buffer[2] == 0 /* PACKET_DATA_ACK */
			&& (entry->Flags & CommBufferClass::FlagDone) == 0) {
			return entry->Buffer; // +0x14
		}
	}
	return nullptr;
}

// gamemd 0x5F1F70 NullModemClass::Configure_Queue(int, int, int, int, int, int) (?)
void NullModemClass::Configure_Queue(int, int value44, int value48, int value4C, int value50, int value54)
{
	if (Connection != nullptr) {
		Connection->Queue->Configure(value44, value48, value4C, value50, value54); // 0x48BAD0
	}
}

namespace {

// The port names by number (Init's at 0x832310..0x83231F, Detect_Port's
// own copies at 0x832340..0x83234F); null for a number not known. Port 1
// (a modem by name) is handled by the callers.
char const * Port_Name(int port)
{
	switch (port) {
	case 0x3F8:
		return "COM1";
	case 0x2F8:
		return "COM2";
	case 0x3E8:
		return "COM3";
	case 0x2E8:
		return "COM4";
	default:
		return nullptr;
	}
}

} // namespace

char const * NullModemClass::Find_Modem_Port(char const * name)
{
	if (unknown_34 != nullptr) { // +0x34
		delete unknown_34; // 0x5BBED0 (a jump to the destructor 0x5BBEE0), 0x7C8B3D
		unknown_34 = nullptr;
	}
	for (int index = 0; index < 10; ++index) {
		ModemRegistryEntry * const entry = new ModemRegistryEntry; // operator new(0x1C)
		ModemRegistry::Construct(entry, index); // 0x5BB6E0
		unknown_34 = entry;
		// A modem without a Name is passed over; `name` is read unchecked
		// when the modem has one (FIX NullModemNullName, see Init: a null
		// name matches nothing).
		if (entry->Name != nullptr && (!Fixes::Enabled || name != nullptr) && std::strcmp(name, entry->Name) == 0) {
			return entry->Port; // +0x04
		}
		delete entry; // 0x5BBED0, 0x7C8B3D
		unknown_34 = nullptr;
	}
	return name;
}

// gamemd 0x5F16E0 NullModemClass::Init(int, int, char *, int, char, int, int) (?)
int NullModemClass::Init(int port, int, char const * devName, int baud, char parity, int wordLength, int stopBits)
{
	// "NullModemClass::Init" (0x4068E0, compiled out).
	PortHandle = WinModemClass::Instance != nullptr ? WinModemClass::Instance->Get_Port_Handle() : -1; // +0x40; 0x7754C0
	if (Connection == nullptr) { // +0x38
		// "Creating connection class"
		NullModemConnClass * const connection = new NullModemConnClass(NumSend, NumReceive, MaxPacketLen, MagicNum); // 0x5EF100
		Connection = connection;
		connection->RetryDelta = static_cast<unsigned>(RetryDelta); // +0x28 <- +0x5C
		Connection->MaxRetries = static_cast<unsigned>(MaxRetries); // +0x2C <- +0x60
		Connection->Timeout = static_cast<unsigned>(Timeout);       // +0x30 <- +0x64
		SerialBufferSize = (Connection->MaxPacketLen + 11) * NumReceive; // +0x54; +0x1C
		SerialBuffer = static_cast<char *>(::operator new(static_cast<std::size_t>(static_cast<unsigned>(SerialBufferSize)))); // +0x50
		unknown_04 = static_cast<char *>(::operator new(static_cast<std::size_t>(static_cast<unsigned>(MaxPacketLen))));
		unknown_0C = static_cast<char *>(::operator new(static_cast<std::size_t>(static_cast<unsigned>(unknown_10))));
	} else {
		// "Connection already exists"
	}
	SerialBufferUsed = 0; // +0x58
	unknown_14 = 0;
	if (WinModemClass::Instance == nullptr) {
		WinModemClass::Instance = new WinModemClass; // operator new(0x2088); 0x774120
	}
	char const * name = nullptr;
	if (port == 1) {
		// FIX NullModemNullName: the executable's byte compare of the
		// modems' names with the device name (Find_Modem_Port, inline here
		// and in Detect_Port) reads a null name; this matches nothing with
		// it.
		name = Find_Modem_Port(devName);
	} else {
		name = Port_Name(port);
	}
	PortHandle = WinModemClass::Instance->Serial_Port_Open(name, baud, parity, wordLength, stopBits); // slot 1
	if (PortHandle == -1) {
		return 0;
	}
	// "Ready to initialise connection"
	static_cast<NullModemConnClass *>(Connection)->Init(PortHandle); // 0x5EF170
	Connected = 1; // +0x3C
	return 1;
}

// gamemd 0x5F19E0 NullModemClass::Detect_Port(SerialSettingsType *) (?)
int NullModemClass::Detect_Port(SerialSettingsType const * settings)
{
	if (WinModemClass::Instance == nullptr) {
		WinModemClass::Instance = new WinModemClass; // 0x774120
	} else {
		WinModemClass::Instance->Serial_Port_Close(); // 0x774950
	}
	int const baud = settings->Baud; // +0x08
	int const port = settings->Port; // +0x00
	char const * name = nullptr;
	if (port == 1) {
		name = Find_Modem_Port(settings->ModemName); // +0x30
	} else {
		name = Port_Name(port);
		if (name == nullptr) {
			return 1;
		}
	}
	if (WinModemClass::Instance->Serial_Port_Open(name, baud, 0, 8, 1) == -1) { // slot 1
		return 1;
	}
	WinModemClass::Instance->Serial_Port_Close();
	return 0;
}

// gamemd 0x5F1B70 NullModemClass::Close_Port() (?)
void NullModemClass::Close_Port()
{
	if (PortHandle == -1 || WinModemClass::Instance == nullptr) { // +0x40; 0xB72D20
		return;
	}
	WinModemClass::Instance->Serial_Port_Close(); // 0x774950
	delete WinModemClass::Instance; // slot 0 with the flag
	WinModemClass::Instance = nullptr;
	PortHandle = -1;
	Shutdown(); // 0x5F1960
}

// gamemd 0x5F3170 NullModemClass::Hangup_Modem() (?)
bool NullModemClass::Hangup_Modem()
{
	// The serial port object (0xB72D20) is read again before each call.
	if (PortHandle == -1 || WinModemClass::Instance == nullptr) { // +0x40
		return false;
	}
	unsigned & flags = SessionClass::Instance.ModemFlags; // 0xA8DAB8
	flags &= ~1u;
	// The answers land 4 bytes into an 84-byte frame buffer (the escape's
	// four bytes before them); the "ATZ" answer from the escape's start
	// (scratch either way).
	char answer[0x54] = {};
	if (WinModemClass::Instance->Send_Command_To_Modem("AT", '\r', answer, 0x51, 0x5A, 1, -1) == 2) { // slot 7; 0x832678
		flags |= 1;
		return true;
	}
	WinModemClass::Instance->Set_Serial_DTR(false); // slot 4
	Delay_Ticks(0x35); // 0x4A50A0
	WinModemClass::Instance->Set_Serial_DTR(true);
	if (WinModemClass::Instance->Send_Command_To_Modem("AT", '\r', answer, 0x51, 0x5A, 1, -1) == 2) {
		flags |= 1;
		return true;
	}
	for (int left = unknown_2C; left > 0;) { // +0x2C
		left = WinModemClass::Instance->Get_Modem_Result(left, answer, 0x51, -1); // slot 5
	}
	unsigned char escape[4] = {
		static_cast<unsigned char>(unknown_30), static_cast<unsigned char>(unknown_30),
		static_cast<unsigned char>(unknown_30), 0}; // +0x30
	WinModemClass::Instance->Write_To_Serial_Port(escape, 3); // 0x774C70
	for (int left = unknown_2C; left > 0;) {
		left = WinModemClass::Instance->Get_Modem_Result(left, answer, 0x51, -1);
		if (std::strncmp(answer, "OK", 2) == 0) { // 0x7CA610; 0x81FD14
			break;
		}
	}
	if (WinModemClass::Instance->Send_Command_To_Modem("ATH", '\r', answer, 0x51, unknown_28, 1, -1) != 2) { // 0x832A0C; +0x28
		flags |= 1;
		return false;
	}
	bool const reset = WinModemClass::Instance->Send_Command_To_Modem("ATZ", '\r', answer, 0x51, 0x3C, 1, -1) == 2; // 0x832A08
	flags |= 1;
	return reset;
}

// gamemd 0x5F3320 NullModemClass::Setup_Modem_Echo(void (*)(char)) (?)
void NullModemClass::Setup_Modem_Echo(void (*echo)(char))
{
	WinModemClass::Instance->Set_Echo_Function(echo); // slot 8
}

// gamemd 0x5F3350 NullModemClass::Mark_Line_Ends() (?)
void NullModemClass::Mark_Line_Ends()
{
	char * const text = Instance.unknown_0C; // 0xA8EA7C
	// The length is taken again after each byte.
	for (std::size_t i = 0; i < std::strlen(text); ++i) {
		if (text[i] == '\r') {
			text[i] = 1;
		} else if (text[i] == '\n') {
			text[i] = 2;
		}
	}
}

// gamemd 0x5F33A0 NullModemClass::Clear_Echo_Buffer() (?)
void NullModemClass::Clear_Echo_Buffer()
{
	unknown_0C[0] = 0; // +0x0C
	unknown_14 = 0;    // +0x14
}

// gamemd 0x5F3450 NullModemClass::Get_Modem_Status() (?)
unsigned NullModemClass::Get_Modem_Status()
{
	unsigned status = WinModemClass::Instance->Get_Modem_Status(); // slot 3
	char answer[0x54] = {};
	if (WinModemClass::Instance->Send_Command_To_Modem("AT", '\r', answer, 0x51, 0x5A, 1, -1) == 2) { // slot 7
		status &= ~0x80u;
	}
	return status;
}

// gamemd 0x5F0040 NullModemClass::Close_Modem() (?)
void NullModemClass::Close_Modem()
{
	if ((Unsorted::RecordingFlag & 2) == 0 && SessionClass::Instance.GameMode == 1) { // 0xA8D5F8; 0xA8B238
		Instance.Hangup_Modem();
	}
	Instance.Close_Port();
}

// gamemd 0x5F0070 NullModemClass::Sign_Off() (?)
void NullModemClass::Sign_Off()
{
	if ((Unsorted::RecordingFlag & 2) != 0) {
		return;
	}
	unsigned char packet[0x6F] = {};
	packet[0] = 0x13;
	Instance.Send_Message(packet, 0x6F, 0); // 0x5F1BF0
	Instance.Send_Message(packet, 0x6F, 0);
	int const start = TickStopwatch::Instance.Value(); // 0x887338
	while (static_cast<unsigned>(TickStopwatch::Instance.Value() - start) < 0x1E) {
		Instance.Service(); // 0x5F1C60
	}
}

namespace {

// The executable's memmove (0x7CA090) of the buffer's bytes from `from`
// on (`count` of them) to its start.
void Shift_Down(char * buffer, unsigned from, unsigned count)
{
	std::memmove(buffer, buffer + from, count);
}

std::uint16_t Word_At(char const * bytes)
{
	std::uint16_t word = 0;
	std::memcpy(&word, bytes, 2);
	return word;
}

} // namespace

// gamemd 0x5F1C60 NullModemClass::Service() (?)
int NullModemClass::Service()
{
	if (Connected == 0) { // +0x3C
		return 0;
	}
	// The connection (Init makes it with the port) and the serial port
	// object are called through unchecked.
	if constexpr (Fixes::Enabled) {
		// FIX NullModemServiceUnready: the executable calls through the
		// connection and the serial port object unchecked (null before
		// Init); this serves nothing without either.
		if (Connection == nullptr || WinModemClass::Instance == nullptr) { // +0x38; 0xB72D20
			return 0;
		}
	}
	char * const buffer = SerialBuffer; // +0x50
	SerialBufferUsed += static_cast<unsigned>(WinModemClass::Instance->Read_From_Serial_Port(
		buffer + SerialBufferUsed, SerialBufferSize - static_cast<int>(SerialBufferUsed))); // +0x58, +0x54; 0x774B30
	unsigned const used = SerialBufferUsed;
	if (used < 11) {
		return Connection->Service(); // slot 5
	}
	int const last = static_cast<int>(used) - 2;
	int start = 0;
	bool found = false;
	for (; start <= last; ++start) {
		if (Word_At(buffer + start) == 0xDABD) {
			found = true;
			break;
		}
	}
	if (!found) {
		// The last byte kept (start is used - 1 here).
		Shift_Down(buffer, static_cast<unsigned>(start), 1);
		SerialBufferUsed = 1;
		return Connection->Service();
	}
	unsigned const at = static_cast<unsigned>(start);
	unsigned const left = used - at;
	if (left < 6) {
		Shift_Down(buffer, at, left);
		SerialBufferUsed -= at;
		return Connection->Service();
	}
	if (Word_At(buffer + at + 4) != 0xDEAF) {
		// Skipped by the start mark.
		Shift_Down(buffer, at + 2, used - (at + 2));
		SerialBufferUsed -= at + 2;
		return Connection->Service();
	}
	int const length = Word_At(buffer + at + 2);
	if (length > MaxPacketLen) { // +0x08, signed
		// A debug print of the excess (0x832420, 0x4068E0) is compiled out.
		Shift_Down(buffer, at + 2, used - (at + 2));
		SerialBufferUsed -= at + 2;
		return Connection->Service();
	}
	unsigned const end = static_cast<unsigned>(length) + 10 + at;
	if (end > used) {
		if (at != 0) {
			Shift_Down(buffer, at, left);
			SerialBufferUsed -= at;
		}
		return Connection->Service();
	}
	// The checksum after the packet; the frame's last byte (the carriage
	// return) is not looked at.
	std::uint32_t sum = 0;
	std::memcpy(&sum, buffer + at + 6 + length, 4);
	if (NullModemConnClass::Checksum(buffer + at + 6, length) != sum) { // 0x5EF240
		++unknown_70; // +0x70
		// A debug print (0x832400) is compiled out.
		Shift_Down(buffer, at + 2, used - (at + 2));
		SerialBufferUsed -= at + 2;
		return Connection->Service();
	}
	if (Connection->Receive_Packet(buffer + at + 6, length) == 0) { // slot 3
		++unknown_6C; // +0x6C
	}
	// The frame with the bytes before it gone, the carriage return after
	// it kept (end is the checksum's end).
	Shift_Down(buffer, end, used - end);
	SerialBufferUsed -= end;
	return Connection->Service();
}
