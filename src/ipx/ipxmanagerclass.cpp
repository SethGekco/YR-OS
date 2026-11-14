#include "ipx/ipxmanagerclass.h"

#include "ipx/commbufferclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"

IPXManagerClass IPXManagerClass::Instance; // 0xA8E9C0

// gamemd 0x542450 IPXManagerClass::ResponseTime()
unsigned IPXManagerClass::ResponseTime()
{
	unsigned longest = 0;
	// The count is read again each round. Deliberate: no more than the
	// seven slots are looked at (the original reads on past them).
	for (int i = 0; i < NumConnections && i < 7; ++i) { // +0x44
		unsigned const time = Connection[i]->Queue->AverageResponse(); // +0x28, +0x04; 0x48BA80
		if (time > longest) { // unsigned
			longest = time;
		}
	}
	if (MulticastConnection != nullptr) { // +0x50
		unsigned const time = MulticastConnection->Queue->AverageResponse();
		if (time > longest) {
			return time;
		}
	}
	return longest;
}

// gamemd 0x540C60 IPXManagerClass::SetTiming(int, int, int, bool)
void IPXManagerClass::SetTiming(int retrydelta, int maxretries, int timeout, bool global)
{
	RetryDelta = retrydelta; // +0x58
	MaxRetries = maxretries; // +0x5C
	Timeout = timeout;       // +0x60
	// Two debug prints ("IPX Manager: RetryDelta = %d", "MaxAhead is %d"
	// with 0xA8B550), compiled out (0x4068E0).
	if (global) {
		SetGlobalTiming(RetryDelta, MaxRetries, Timeout); // slot 14
	}
	// The count is read again each round.
	for (int i = 0; i < NumConnections && i < 7; ++i) { // +0x44
		Connection[i]->RetryDelta = RetryDelta; // +0x28; +0x28
		Connection[i]->MaxRetries = MaxRetries; // +0x2C
		Connection[i]->Timeout = Timeout;       // +0x30
	}
	if (MulticastConnection != nullptr) { // +0x50
		MulticastConnection->RetryDelta = RetryDelta;
		MulticastConnection->MaxRetries = MaxRetries;
		MulticastConnection->Timeout = Timeout;
	}
}

// gamemd 0x540D10 IPXManagerClass::SetGlobalTiming(int, int, int) (?)
void IPXManagerClass::SetGlobalTiming(int retrydelta, int maxretries, int timeout)
{
	if (GlobalChannel != nullptr) { // +0x48
		GlobalChannel->RetryDelta = retrydelta;
		GlobalChannel->MaxRetries = maxretries;
		GlobalChannel->Timeout = timeout;
	}
}

// gamemd 0x540D40 IPXManagerClass::SaveGlobalTiming() (?)
void IPXManagerClass::SaveGlobalTiming()
{
	if (GlobalChannel != nullptr) {
		Global1RetryDelta = GlobalChannel->RetryDelta; // +0x64
		Global1Timing = GlobalChannel->MaxRetries;     // +0x68
		Global1RetryTimeout = GlobalChannel->Timeout;  // +0x6C
	}
}

// gamemd 0x540D60 IPXManagerClass::RestoreGlobalTiming() (?)
void IPXManagerClass::RestoreGlobalTiming()
{
	if (GlobalChannel != nullptr) {
		GlobalChannel->RetryDelta = Global1RetryDelta;
		GlobalChannel->MaxRetries = Global1Timing;
		GlobalChannel->Timeout = Global1RetryTimeout;
	}
}

// gamemd 0x540D80 IPXManagerClass::SetSecondaryTiming(int, int, int) (?)
void IPXManagerClass::SetSecondaryTiming(int retrydelta, int maxretries, int timeout)
{
	if (IPXGlobalConn2 != nullptr) { // +0x4C
		IPXGlobalConn2->RetryDelta = retrydelta;
		IPXGlobalConn2->MaxRetries = maxretries;
		IPXGlobalConn2->Timeout = timeout;
	}
	if (MulticastConnection != nullptr) { // +0x50
		MulticastConnection->RetryDelta = retrydelta;
		MulticastConnection->MaxRetries = maxretries;
		MulticastConnection->Timeout = timeout;
	}
}

// gamemd 0x540F90 IPXManagerClass::Num_Connections() (?)
int IPXManagerClass::Num_Connections()
{
	return NumConnections; // +0x44
}

// gamemd 0x540FA0 IPXManagerClass::Connection_ID(int) (?)
int IPXManagerClass::Connection_ID(int index)
{
	// Deliberate: an index past the seven slots is refused as one past
	// NumConnections is.
	if (index > -1 && index < NumConnections && index < 7) {
		return Connection[index]->ID; // +0x28; +0x64
	}
	return -1;
}

// gamemd 0x540FC0 IPXManagerClass::Connection_Name(int) (?)
WideChar * IPXManagerClass::Connection_Name(int id)
{
	for (int i = 0; i < NumConnections && i < 7; ++i) {
		if (Connection[i]->ID == id) {
			return Connection[i]->Name; // +0x68
		}
	}
	return nullptr;
}

// gamemd 0x541000 IPXManagerClass::Connection_Address(int) (?)
IPXAddressClass * IPXManagerClass::Connection_Address(int id)
{
	for (int i = 0; i < NumConnections && i < 7; ++i) {
		if (Connection[i]->ID == id) {
			return &Connection[i]->Address; // +0x4C
		}
	}
	return nullptr;
}

// gamemd 0x541040 IPXManagerClass::Connection_Index(int) (?)
int IPXManagerClass::Connection_Index(int id)
{
	for (int i = 0; i < NumConnections && i < 7; ++i) {
		if (Connection[i]->ID == id) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x541070 IPXManagerClass::Channel_Index(ConnectionClass const *) (?)
int IPXManagerClass::Channel_Index(ConnectionClass const * connection)
{
	for (int i = 0; i < NumConnections && i < 7; ++i) {
		if (Connection[i] == connection) {
			return i;
		}
	}
	if (connection == MulticastConnection) { // +0x50
		return -4;
	}
	if (connection == IPXGlobalConn2) { // +0x4C
		return -3;
	}
	// (connection != GlobalChannel) - 2 in the executable.
	return connection == GlobalChannel ? -2 : -1; // +0x48
}

// gamemd 0x5422D0 IPXManagerClass::Global_Num_Send() (?)
int IPXManagerClass::Global_Num_Send()
{
	if (IPXStatus != 0 && Listening != 0) { // +0x04, +0x05
		return GlobalChannel->Queue->SendQueued; // +0x48; +0x04; +0x28
	}
	return 0;
}

// gamemd 0x5422F0 IPXManagerClass::Global_Num_Receive() (?)
int IPXManagerClass::Global_Num_Receive()
{
	if (IPXStatus != 0 && Listening != 0) {
		return GlobalChannel->Queue->ReceiveQueued; // +0x38
	}
	return 0;
}

// gamemd 0x542310 IPXManagerClass::Second_Num_Send() (?)
int IPXManagerClass::Second_Num_Send()
{
	if (IPXStatus != 0 && Listening != 0 && IPXGlobalConn2 != nullptr) { // +0x4C
		return IPXGlobalConn2->Queue->SendQueued;
	}
	return 0;
}

// gamemd 0x542330 IPXManagerClass::Second_Num_Receive() (?)
int IPXManagerClass::Second_Num_Receive()
{
	if (IPXStatus != 0 && Listening != 0 && IPXGlobalConn2 != nullptr) {
		return IPXGlobalConn2->Queue->ReceiveQueued;
	}
	return 0;
}

// gamemd 0x542350 IPXManagerClass::Num_Send(int) (?)
int IPXManagerClass::Num_Send(int id)
{
	int const count = NumConnections; // read once
	if (IPXStatus == 0 || Listening == 0 || count == 0) {
		return 0;
	}
	if (id == -1) {
		int largest = 0;
		for (int i = 0; i < count && i < 7; ++i) {
			int const queued = Connection[i]->Queue->SendQueued;
			if (largest < queued) {
				largest = queued;
			}
		}
		return largest;
	}
	int const index = Connection_Index(id); // slot 6
	if (index != -1) {
		return Connection[index]->Queue->SendQueued;
	}
	return 0;
}

// gamemd 0x5423C0 IPXManagerClass::Num_Receive(int) (?)
int IPXManagerClass::Num_Receive(int id)
{
	int const count = NumConnections;
	if (IPXStatus == 0 || Listening == 0 || count == 0) {
		return 0;
	}
	if (id == -1) {
		int largest = 0;
		for (int i = 0; i < count && i < 7; ++i) {
			int const queued = Connection[i]->Queue->ReceiveQueued; // +0x38
			if (largest < queued) {
				largest = queued;
			}
		}
		return largest;
	}
	int const index = Connection_Index(id);
	if (index != -1) {
		return Connection[index]->Queue->ReceiveQueued;
	}
	return 0;
}

// gamemd 0x542430 IPXManagerClass::Set_Socket(int) (?)
void IPXManagerClass::Set_Socket(int socket)
{
	unsigned const low = static_cast<unsigned>(socket) & 0xFFu;
	unsigned const high = (static_cast<unsigned>(socket) >> 8) & 0xFFu;
	Socket = static_cast<std::uint16_t>((low << 8) | high); // +0x22
}
