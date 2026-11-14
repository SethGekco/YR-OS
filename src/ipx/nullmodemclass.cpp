#include "ipx/nullmodemclass.h"

#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"

// The initializer 0x4E8060 (with the atexit destructor 0x4E8090, which
// runs 0x5F1650, not converted).
NullModemClass NullModemClass::Instance(0x10, 0x10, 0xEC, 0x1234); // 0xA8EA70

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
