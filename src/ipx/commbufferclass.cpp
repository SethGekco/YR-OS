#include "ipx/commbufferclass.h"

#include "messagelist/messagelistclass.h"

#include <cstring>

namespace {

// The stores the executable makes with rep movs: `length` bytes, nothing
// for a length below 1 (a negative one would copy about 4 GB there).
void Copy(void * to, void const * from, int length)
{
	if (length > 0) {
		std::memcpy(to, from, static_cast<std::size_t>(length));
	}
}

} // namespace

// gamemd 0x48B0E0 CommBufferClass::CommBufferClass(int, int, int, int) (?)
CommBufferClass::CommBufferClass(int numsend, int numreceive, int maxlen, int extralen)
	: MaxSend(numsend), MaxReceive(numreceive), MaxPacketSize(maxlen), MaxExtraSize(extralen)
{
	// operator new of 0x24 and 0x18 bytes an entry and 4 an
	// index; the entries' buffers MaxPacketSize bytes, their extra buffers
	// MaxExtraSize bytes when that is positive. A count below 1 makes
	// empty tables here (operator new of 0 or less in the executable).
	SendQueue = new SendEntry[numsend > 0 ? numsend : 0];
	ReceiveQueue = new ReceiveEntry[numreceive > 0 ? numreceive : 0];
	SendIndex = new int[numsend > 0 ? numsend : 0];
	ReceiveIndex = new int[numreceive > 0 ? numreceive : 0];
	for (int i = 0; i < MaxSend; ++i) {
		SendQueue[i].Buffer = new char[maxlen > 0 ? maxlen : 0];
		SendQueue[i].ExtraBuffer = MaxExtraSize < 1 ? nullptr : new char[MaxExtraSize];
	}
	for (int i = 0; i < MaxReceive; ++i) {
		ReceiveQueue[i].Buffer = new char[maxlen > 0 ? maxlen : 0];
		ReceiveQueue[i].ExtraBuffer = MaxExtraSize < 1 ? nullptr : new char[MaxExtraSize];
	}
	Init();
}

// gamemd 0x48B1F0 CommBufferClass::~CommBufferClass()
// gamemd 0x48BB00 CommBufferClass::~CommBufferClass() (the deleting one, slot 0)
CommBufferClass::~CommBufferClass()
{
	for (int i = 0; i < MaxSend; ++i) {
		delete[] SendQueue[i].Buffer; // 0x7C8B3D
		delete[] SendQueue[i].ExtraBuffer;
	}
	for (int i = 0; i < MaxReceive; ++i) {
		delete[] ReceiveQueue[i].Buffer;
		delete[] ReceiveQueue[i].ExtraBuffer;
	}
	delete[] SendQueue;
	delete[] ReceiveQueue;
	delete[] SendIndex;
	delete[] ReceiveIndex;
}

// gamemd 0x48B2A0 CommBufferClass::Init() (?)
void CommBufferClass::Init()
{
	SendTotal = 0;     // +0x2C
	ReceiveTotal = 0;  // +0x3C
	DelaySum = 0;      // +0x14
	DelayCount = 0;    // +0x18
	AverageResponseTime = 0;
	MaxResponseTime = 0;
	SendQueued = 0;    // +0x28
	ReceiveQueued = 0; // +0x38
	for (int i = 0; i < MaxSend; ++i) {
		SendEntry & entry = SendQueue[i];
		entry.Flags &= ~(FlagActive | FlagDone | FlagBad);
		entry.FirstTime = 0;
		entry.LastTime = 0;
		entry.SendCount = 0;
		entry.BufLen = 0;
		entry.ExtraLen = 0;
		entry.Port = 0;
		SendIndex[i] = 0;
	}
	for (int i = 0; i < MaxReceive; ++i) {
		ReceiveEntry & entry = ReceiveQueue[i];
		entry.Flags &= ~(FlagActive | FlagDone | FlagBad);
		entry.ReceiveTime = 0;
		entry.BufLen = 0;
		entry.ExtraLen = 0;
		ReceiveIndex[i] = 0;
	}
	Unknown44[0] = 0; // +0x44
	Unknown44[1] = 0; // +0x48
	Unknown44[2] = 0; // +0x4C
	Unknown44[4] = 0; // +0x54; +0x50 is left as it is
}

// gamemd 0x48B390 CommBufferClass::Init_Send_Queue() (?)
void CommBufferClass::Init_Send_Queue()
{
	SendQueued = 0;
	for (int i = 0; i < MaxSend; ++i) {
		SendEntry & entry = SendQueue[i];
		entry.Flags &= ~(FlagActive | FlagDone | FlagBad);
		entry.FirstTime = 0;
		entry.LastTime = 0;
		entry.SendCount = 0;
		entry.BufLen = 0;
		entry.ExtraLen = 0;
		entry.Port = 0;
		SendIndex[i] = 0;
	}
}

// gamemd 0x48B410 CommBufferClass::Queue_Send(void *, int, void *, int, unsigned short)
int CommBufferClass::Queue_Send(void const * buf, int buflen, void const * extrabuf, int extralen, unsigned short port)
{
	if (SendQueued == MaxSend) {
		// "Queue_Send: No room in send queue" (0x81D214) to the
		// compiled-out debug print (0x4068E0).
		return 0;
	}
	if (MaxPacketSize < buflen) {
		// "buflen > MaxPacketSize by %d bytes" (0x81D1F0).
		return 0;
	}
	int slot = 0;
	for (; slot < MaxSend; ++slot) {
		if ((SendQueue[slot].Flags & FlagActive) == 0) {
			break;
		}
	}
	if (slot >= MaxSend) {
		return 0;
	}
	SendEntry & entry = SendQueue[slot];
	entry.Flags |= FlagActive;
	entry.Flags &= ~(FlagDone | FlagBad);
	entry.FirstTime = 0;
	entry.LastTime = 0;
	entry.SendCount = 0;
	entry.BufLen = buflen;
	entry.Port = port;
	Copy(entry.Buffer, buf, buflen);
	if (extrabuf == nullptr || extralen < 1 || MaxExtraSize < extralen) {
		entry.ExtraLen = 0;
	} else {
		Copy(entry.ExtraBuffer, extrabuf, extralen);
		entry.ExtraLen = extralen;
	}
	SendIndex[SendQueued] = slot;
	++SendTotal;
	++SendQueued;
	return 1;
}

// gamemd 0x48B570 CommBufferClass::UnQueue_Send(void *, int *, int, void *, int *, unsigned short *) (?)
int CommBufferClass::UnQueue_Send(void * buf, int * buflen, int index, void * extrabuf, int * extralen, unsigned short * port)
{
	if (SendQueued == 0) {
		return 0;
	}
	// The executable reads the index table at `index` unchecked; outside
	// the table it would read past it: no entry here.
	if (index < 0 || index >= MaxSend) {
		return 0;
	}
	SendEntry & entry = SendQueue[SendIndex[index]];
	if ((entry.Flags & FlagActive) == 0) {
		return 0;
	}
	if (buf != nullptr) {
		Copy(buf, entry.Buffer, entry.BufLen);
		*buflen = entry.BufLen;
	}
	if (extrabuf != nullptr && extralen != nullptr) {
		Copy(extrabuf, entry.ExtraBuffer, entry.ExtraLen);
		*extralen = entry.ExtraLen;
	}
	if (port != nullptr) {
		*port = entry.Port;
	}
	entry.Flags &= ~(FlagActive | FlagDone | FlagBad);
	entry.FirstTime = 0;
	entry.LastTime = 0;
	entry.SendCount = 0;
	entry.BufLen = 0;
	entry.ExtraLen = 0;
	entry.Port = 0;
	for (int i = index; i < SendQueued - 1; ++i) {
		SendIndex[i] = SendIndex[i + 1];
	}
	SendIndex[SendQueued - 1] = 0;
	--SendQueued;
	return 1;
}

// gamemd 0x48B720 CommBufferClass::Get_Send(int) (?)
CommBufferClass::SendEntry * CommBufferClass::Get_Send(int index)
{
	// Unchecked in the executable (an index past SendQueued names whatever
	// the table holds there, 0 once closed up); outside the table: null.
	if (index < 0 || index >= MaxSend) {
		return nullptr;
	}
	SendEntry & entry = SendQueue[SendIndex[index]];
	return (entry.Flags & FlagActive) != 0 ? &entry : nullptr;
}

// gamemd 0x48B750 CommBufferClass::Queue_Receive(void *, int, void *, int) (?)
int CommBufferClass::Queue_Receive(void const * buf, int buflen, void const * extrabuf, int extralen)
{
	if (ReceiveQueued == MaxReceive || MaxPacketSize < buflen) {
		return 0;
	}
	int slot = 0;
	for (; slot < MaxReceive; ++slot) {
		if ((ReceiveQueue[slot].Flags & FlagActive) == 0) {
			break;
		}
	}
	if (slot >= MaxReceive) {
		// "Can't queue incoming packet: Unable to find a free receive
		// buffer" (0x81D238), compiled out.
		return 0;
	}
	ReceiveEntry & entry = ReceiveQueue[slot];
	entry.Flags |= FlagActive;
	entry.Flags &= ~(FlagDone | FlagBad);
	entry.ReceiveTime = static_cast<unsigned>(TickStopwatch::Instance.Value()); // 0x887338; 0x6C8C40
	entry.BufLen = buflen;
	Copy(entry.Buffer, buf, buflen);
	if (extrabuf == nullptr || extralen < 1 || MaxExtraSize < extralen) {
		entry.ExtraLen = 0;
	} else {
		Copy(entry.ExtraBuffer, extrabuf, extralen);
		entry.ExtraLen = extralen;
	}
	ReceiveIndex[ReceiveQueued] = slot;
	++ReceiveQueued;
	++ReceiveTotal;
	return 1;
}

// gamemd 0x48B890 CommBufferClass::UnQueue_Receive(void *, int *, int, void *, int *) (?)
int CommBufferClass::UnQueue_Receive(void * buf, int * buflen, int index, void * extrabuf, int * extralen)
{
	if (ReceiveQueued == 0) {
		return 0;
	}
	if (index < 0 || index >= MaxReceive) { // as UnQueue_Send
		return 0;
	}
	ReceiveEntry & entry = ReceiveQueue[ReceiveIndex[index]];
	if ((entry.Flags & FlagActive) == 0) {
		return 0;
	}
	if (buf != nullptr) {
		Copy(buf, entry.Buffer, entry.BufLen);
		*buflen = entry.BufLen;
	}
	if (extrabuf != nullptr && extralen != nullptr) {
		Copy(extrabuf, entry.ExtraBuffer, entry.ExtraLen);
		*extralen = entry.ExtraLen;
	}
	entry.Flags &= ~(FlagActive | FlagDone | FlagBad);
	entry.BufLen = 0;
	entry.ExtraLen = 0; // the time stays
	for (int i = index; i < ReceiveQueued - 1; ++i) {
		ReceiveIndex[i] = ReceiveIndex[i + 1];
	}
	ReceiveIndex[ReceiveQueued - 1] = 0;
	--ReceiveQueued;
	return 1;
}

// gamemd 0x48B9E0 CommBufferClass::Get_Receive(int) (?)
CommBufferClass::ReceiveEntry * CommBufferClass::Get_Receive(int index)
{
	if (index < 0 || index >= MaxReceive) { // as Get_Send
		return nullptr;
	}
	ReceiveEntry & entry = ReceiveQueue[ReceiveIndex[index]];
	return (entry.Flags & FlagActive) != 0 ? &entry : nullptr;
}

// gamemd 0x48BA10 CommBufferClass::Add_Delay(unsigned) (?)
void CommBufferClass::Add_Delay(unsigned delay)
{
	if (DelayCount == 0x100) {
		DelaySum += delay - AverageResponseTime;
		// The sum over 256, rounded half up.
		AverageResponseTime = (DelaySum >> 8) + ((DelaySum & 0xFF) > 0x7F ? 1u : 0u);
	} else {
		++DelayCount;
		DelaySum += delay;
		AverageResponseTime = DelaySum / DelayCount;
	}
	if (MaxResponseTime < delay) {
		MaxResponseTime = delay;
	}
}

// gamemd 0x48BA80 CommBufferClass::AverageResponse() const (?)
unsigned CommBufferClass::AverageResponse() const
{
	return AverageResponseTime; // +0x1C
}

// gamemd 0x48BA90 CommBufferClass::MaxResponse() const (?)
unsigned CommBufferClass::MaxResponse() const
{
	return MaxResponseTime; // +0x20
}

// gamemd 0x48BAA0 CommBufferClass::Reset_Response_Time(bool) (?)
void CommBufferClass::Reset_Response_Time(bool reset)
{
	if (reset) {
		DelaySum = 0;
		DelayCount = 0;
		AverageResponseTime = 0;
		MaxResponseTime = 0;
		return;
	}
	DelayCount = 1;
	DelaySum = AverageResponseTime;
	MaxResponseTime = AverageResponseTime;
}

// gamemd 0x48BAD0 CommBufferClass::Configure(int, int, int, int, int) (?)
void CommBufferClass::Configure(int value44, int value48, int value4C, int value50, int value54)
{
	Unknown44[0] = value44;
	Unknown44[1] = value48;
	Unknown44[2] = value4C;
	Unknown44[3] = value50;
	Unknown44[4] = value54;
}
