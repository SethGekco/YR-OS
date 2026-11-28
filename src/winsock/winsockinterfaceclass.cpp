#include "winsock/winsockinterfaceclass.h"

#include "game/globals.h"
#include "session/framecrc.h"
#include "platform/window.h"
#include "platform/winsock.h"
#include "runtime/fixes.h"
#include "ui/inputmanagerclass.h"

#include <cstring>
#include <vector>

WinsockInterfaceClass * WinsockInterfaceClass::Instance = nullptr; // 0x887628
int WinsockInterfaceClass::Unknown_B780A0 = 0;                     // 0xB780A0
bool WinsockInterfaceClass::PacketLossWarned = false;              // 0xB7809C

namespace {

// The front buffer of `queue` taken out until it is empty: one of the
// class's own is no longer in use (`inUse` one less), one from the heap is
// freed (operator delete). The executable carries RemoveItem(0) inline.
void Discard(DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *> & queue, int & inUse)
{
	while (queue.Count != 0) { // +0x10 of the queue
		WinsockInterfaceClass::WinsockBufferType * const buffer = queue.Items[0];
		if (buffer->Allocated) { // +0x16
			delete buffer; // 0x7C8B3D
		} else {
			buffer->InUse = false; // +0x15
			--inUse;
		}
		queue.RemoveItem(0);
	}
}

} // namespace

// gamemd 0x7B19C0 WinsockInterfaceClass::WinsockInterfaceClass() (?)
WinsockInterfaceClass::WinsockInterfaceClass()
{
	// The queues (DynamicVectorClass's own constructor, inline: no items,
	// initialized, growing by 10) and the sockets (-1) are the members'.
	WinsockInitialised = false; // +0x3F068
	for (int i = 0; i < 128; ++i) {
		StaticInBuffer[i].InUse = false;      // +0x15
		StaticInBuffer[i].Allocated = false;  // +0x16
		StaticOutBuffer[i].InUse = false;
		StaticOutBuffer[i].Allocated = false;
		StaticOutBuffer[i].Bool1 = false;     // +0x17
		StaticOutBuffer[i].Bool2 = false;     // +0x18
		StaticAltOutBuffer[i].InUse = false;
		StaticAltOutBuffer[i].Allocated = false;
		StaticAltOutBuffer[i].Bool1 = true;
		StaticAltOutBuffer[i].Bool2 = false;
	}
	StaticInBuffersInUse = 0;     // +0x3F05C
	StaticOutBuffersInUse = 0;    // +0x3F060
	StaticAltOutBuffersInUse = 0; // +0x3F064
	StaticInBufferPos = 0;        // +0x3F050
	StaticOutBufferPos = 0;       // +0x3F054; +0x3F058 is not set
	MaxPacketSize = 0x240;        // +0x04
	// "WinsockInterface constructed" to the compiled-out print.
}

// gamemd 0x7B2780 WinsockInterfaceClass::~WinsockInterfaceClass()
// gamemd 0x7B1AB0 WinsockInterfaceClass::~WinsockInterfaceClass() (the body without the free)
WinsockInterfaceClass::~WinsockInterfaceClass()
{
	if (WinsockInitialised) { // +0x3F068
		WinsockInterfaceClass::StopListening(); // slot 8 through the class's vtable (0x7F79DC)
		Close_Sockets();                        // slot 1
		Platform::Winsock_Cleanup();            // WSACleanup, 0x7C89B6
		WinsockInitialised = false;
	}
	// The three queues' VectorClass destructors (vtable 0x7F7A3C) follow,
	// AltOutBuffers first.
}

// gamemd 0x7B1B80 WinsockInterfaceClass::Close_Sockets() (?)
void WinsockInterfaceClass::Close_Sockets()
{
	if (Socket != -1) { // +0x3F06C
		Platform::Winsock_CloseSocket(Socket); // closesocket, 0x7C8992
		Socket = -1;
	}
	if (AlternateSocket != -1) { // +0x3F070
		Platform::Winsock_CloseSocket(AlternateSocket);
		AlternateSocket = -1;
	}
}

// gamemd 0x7B1CA0 WinsockInterfaceClass::DiscardInBuffers()
void WinsockInterfaceClass::DiscardInBuffers()
{
	Discard(InBuffers, StaticInBuffersInUse); // +0x08, +0x3F05C
	StaticInBuffersInUse = 0;
	StaticInBufferPos = 0; // +0x3F050
}

// gamemd 0x7B1D10 WinsockInterfaceClass::DiscardOutBuffers()
void WinsockInterfaceClass::DiscardOutBuffers()
{
	Discard(OutBuffers, StaticOutBuffersInUse); // +0x20, +0x3F060
	StaticOutBuffersInUse = 0;
	StaticOutBufferPos = 0; // +0x3F054
	Discard(AltOutBuffers, StaticAltOutBuffersInUse); // +0x38, +0x3F064
	StaticAltOutBuffersInUse = 0;
	StaticAltOutBufferPos = 0; // +0x3F058
}

// gamemd 0x7B1C50 WinsockInterfaceClass::StopListening()
void WinsockInterfaceClass::StopListening()
{
	// The window is read once before the first socket and again after the
	// first call.
	if (Socket != -1 && Game::hWnd != nullptr) { // 0xB73550
		Platform::Winsock_AsyncSelect(Socket, Game::hWnd, 0, 0); // WSAAsyncSelect, 0x7C89BC
	}
	if (AlternateSocket != -1 && Game::hWnd != nullptr) {
		Platform::Winsock_AsyncSelect(AlternateSocket, Game::hWnd, 0, 0);
	}
}

// The vector functions the executable holds for the buffer queues: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x7B2B00 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::~VectorClass() (deleting)
// gamemd 0x7B2B50 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::~DynamicVectorClass() (deleting)
template VectorClass<WinsockInterfaceClass::WinsockBufferType *>::~VectorClass();
// gamemd 0x7B28A0 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::operator==(VectorClass<WinsockInterfaceClass::WinsockBufferType *> const &) const
template bool VectorClass<WinsockInterfaceClass::WinsockBufferType *>::operator==(
	VectorClass<WinsockInterfaceClass::WinsockBufferType *> const &) const;
// gamemd 0x7B28E0 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int, WinsockInterfaceClass::WinsockBufferType * *)
template bool VectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int,
	WinsockInterfaceClass::WinsockBufferType * *);
// gamemd 0x7B2A20 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int, WinsockInterfaceClass::WinsockBufferType * *)
template bool DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int,
	WinsockInterfaceClass::WinsockBufferType * *);
// gamemd 0x7B2990 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear()
template void VectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear();
// gamemd 0x7B2840 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear()
template void DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear();
// gamemd 0x7B29C0 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(WinsockInterfaceClass::WinsockBufferType * const &) const
template int VectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(
	WinsockInterfaceClass::WinsockBufferType * const &) const;
// gamemd 0x7B2AD0 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(WinsockInterfaceClass::WinsockBufferType * const &) const
template int DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(
	WinsockInterfaceClass::WinsockBufferType * const &) const;
// gamemd 0x7B2A00 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItemIndex(WinsockInterfaceClass::WinsockBufferType * const *) const
// gamemd 0x7B2870 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItemIndex(WinsockInterfaceClass::WinsockBufferType * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItemIndex(
	WinsockInterfaceClass::WinsockBufferType * const *) const;
// gamemd 0x7B2890 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItem(int) const
template WinsockInterfaceClass::WinsockBufferType * VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItem(
	int) const;

namespace {

// The message the window is sent once a buffer is queued for `socket`,
// with FD_WRITE (2) as lParam and 0 as wParam; then the input manager is
// checked (0x54F000 on 0x87F770, read unchecked in the executable).
void Notify(WinsockInterfaceClass & self, int socket)
{
	unsigned const message = self.Socket_Message(socket); // slot 14
	Platform::Send_Message(Game::hWnd, message, 0, 2); // SendMessageA, 0x7E14A4; 0xB73550
	if (InputManagerClass::Instance != nullptr) {
		InputManagerClass::Instance->Check();
	}
}

// The queue a buffer for the (alternate) socket goes in, AddItem inline.
void Queue(WinsockInterfaceClass & self, WinsockInterfaceClass::WinsockBufferType * buffer, bool alternate)
{
	(alternate ? self.AltOutBuffers : self.OutBuffers).AddItem(buffer); // +0x38 / +0x20
}

} // namespace

// gamemd 0x7B22E0 WinsockInterfaceClass::Read(void *, int *, void *, int *, unsigned short *) (?)
int WinsockInterfaceClass::Read(void * buffer, int * buflen, void * address, int * addresslen, unsigned short * port)
{
	if (InputManagerClass::Instance != nullptr) { // read unchecked in the executable
		InputManagerClass::Instance->Check(); // 0x54F000
	}
	if (InBuffers.Count == 0) { // +0x18
		return 0;
	}
	WinsockBufferType * const packet = InBuffers.Items[0];
	int const length = packet->BufferLen; // +0x10; more than 640 would read past the buffer: cut
	std::memcpy(buffer, packet->Buffer, static_cast<std::size_t>(length < 0 ? 0 : (length > 640 ? 640 : length)));
	int const header = *addresslen > 16 ? 16 : *addresslen;
	*addresslen = header;
	if (header > 0) {
		std::memcpy(address, packet->Header, static_cast<std::size_t>(header));
	}
	*port = static_cast<unsigned short>(packet->SrcPort); // +0x1A
	*buflen = packet->BufferLen;
	// RemoveItem(0), inline.
	if (InBuffers.Count > 0) {
		--InBuffers.Count;
		for (int i = 0; i < InBuffers.Count; ++i) {
			InBuffers.Items[i] = InBuffers.Items[i + 1];
		}
	}
	if (packet->Allocated) { // +0x16
		delete packet; // 0x7C8B3D
		return *buflen;
	}
	packet->InUse = false; // +0x15
	--StaticInBuffersInUse; // +0x3F05C
	return *buflen;
}

// gamemd 0x7B23B0 WinsockInterfaceClass::WriteTo(void *, int, void *, int, bool, bool, unsigned short) (?)
void WinsockInterfaceClass::WriteTo(void const * buffer, int buflen, void const * address, int addresslen,
	bool alternate, bool bool2, unsigned short port)
{
	WinsockBufferType * const packet = Get_New_Out_Buffer(alternate); // 0x7B20E0
	if (packet == nullptr) {
		return; // the executable writes through the null buffer
	}
	// More than 640 bytes of data or 16 of address would run past the
	// buffer in the executable: cut here.
	std::memcpy(packet->Buffer, buffer, static_cast<std::size_t>(buflen < 0 ? 0 : (buflen > 640 ? 640 : buflen)));
	packet->BufferLen = buflen;   // +0x10
	packet->IsBroadcast = false;  // +0x14
	packet->Bool2 = bool2;        // +0x18
	std::memcpy(packet->Header, address, static_cast<std::size_t>(addresslen < 0 ? 0 : (addresslen > 16 ? 16 : addresslen)));
	packet->SrcPort = static_cast<std::int16_t>(port); // +0x1A
	Build_Packet_CRC(packet); // slot 21
	Queue(*this, packet, alternate);
	Notify(*this, alternate ? AlternateSocket : Socket); // +0x3F070 / +0x3F06C
}

// gamemd 0x7B24E0 WinsockInterfaceClass::Broadcast(void *, int, bool) (?)
void WinsockInterfaceClass::Broadcast(void const * buffer, int buflen, bool alternate)
{
	WinsockBufferType * const packet = Get_New_Out_Buffer(alternate);
	if (packet == nullptr) {
		return; // as WriteTo
	}
	std::memcpy(packet->Buffer, buffer, static_cast<std::size_t>(buflen < 0 ? 0 : (buflen > 640 ? 640 : buflen)));
	packet->BufferLen = buflen;
	Build_Packet_CRC(packet); // slot 21
	packet->IsBroadcast = true;
	Queue(*this, packet, alternate);
	Notify(*this, alternate ? AlternateSocket : Socket);
}

// gamemd 0x7B1BC0 WinsockInterfaceClass::StartListening()
bool WinsockInterfaceClass::StartListening()
{
	if (Platform::Winsock_AsyncSelect(Socket, Game::hWnd, Socket_Message(-1), 3) == -1) { // 0x7C89BC; slot 14
		Platform::Winsock_GetLastError(); // 0x7C897A, for the compiled-out print
		return false;
	}
	if (AlternateSocket != -1) {
		unsigned const message = Socket_Message(AlternateSocket);
		if (Platform::Winsock_AsyncSelect(AlternateSocket, Game::hWnd, message, 3) == -1) {
			Platform::Winsock_GetLastError();
			return false;
		}
	}
	return true;
}

// gamemd 0x7B25E0 WinsockInterfaceClass::Clear_Socket_Error(int) (?)
void WinsockInterfaceClass::Clear_Socket_Error(int socket)
{
	int error = 0;
	int length = 4;
	Platform::Winsock_GetSockOpt(socket, 0xFFFF, 0x1007, &error, &length); // SOL_SOCKET, SO_ERROR; 0x7C898C
	error = 0;
	Platform::Winsock_SetSockOpt(socket, 0xFFFF, 0x1007, &error, length); // 0x7C89A4
}

// gamemd 0x7B2630 WinsockInterfaceClass::Set_Socket_Options(int) (?)
int WinsockInterfaceClass::Set_Socket_Options(int socket)
{
	static int const ReceiveSize = 0x20000; // 0x84DDA0
	static int const SendSize = 0x20000;    // 0x84DD9C
	if (socket == -1) {
		socket = Socket; // +0x3F06C
	}
	if (Platform::Winsock_SetSockOpt(socket, 0xFFFF, 0x1002, &ReceiveSize, 4) == -1) { // SO_RCVBUF
		Platform::Winsock_GetLastError(); // "Failed to set socket option SO_RCVBUF - error code %d"
	}
	if (Platform::Winsock_SetSockOpt(socket, 0xFFFF, 0x1001, &SendSize, 4) == -1) { // SO_SNDBUF
		Platform::Winsock_GetLastError();
	}
	return 1;
}

// gamemd 0x7B1720 WinsockInterfaceClass::Slot_11(char const *, unsigned short) (?)
void WinsockInterfaceClass::Slot_11(char const *, unsigned short)
{
}

// gamemd 0x7B1730 WinsockInterfaceClass::Slot_12() (?)
void WinsockInterfaceClass::Slot_12()
{
}

// gamemd 0x7B2740 WinsockInterfaceClass::Slot_13() (?)
int WinsockInterfaceClass::Slot_13()
{
	return 0;
}

// gamemd 0x7B2750 WinsockInterfaceClass::Socket_Message(int) (?)
unsigned WinsockInterfaceClass::Socket_Message(int)
{
	return 0;
}

// gamemd 0x7B2760 WinsockInterfaceClass::Open_Socket(unsigned short) (?)
bool WinsockInterfaceClass::Open_Socket(unsigned short)
{
	return false;
}

// gamemd 0x7B2770 WinsockInterfaceClass::Slot_16(void *, unsigned, unsigned, long) (?)
int WinsockInterfaceClass::Slot_16(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 1;
}

// gamemd 0x7B26D0 WinsockInterfaceClass::Get_Host_Name(char *, int) (?)
bool WinsockInterfaceClass::Get_Host_Name(char * name, int length)
{
	if (Platform::Winsock_GetHostName(name, length) == -1) { // 0x7C89CE
		Platform::Winsock_GetLastError(); // for the compiled-out print
		return false;
	}
	// "WinsockInterface: Host name is %s" (compiled out).
	return true;
}

// gamemd 0x7B1740 WinsockInterfaceClass::Slot_18() (?)
int WinsockInterfaceClass::Slot_18()
{
	return 0;
}

// gamemd 0x7B1750 WinsockInterfaceClass::Slot_19(int) (?)
unsigned char * WinsockInterfaceClass::Slot_19(int)
{
	return nullptr;
}

// gamemd 0x7B1760 WinsockInterfaceClass::Set_Net_Card(int) (?)
void WinsockInterfaceClass::Set_Net_Card(int card)
{
	NetCard = card; // +0x3F2F8
}

namespace {

// The CRC steps of slots 21 and 22: the data a word at a time, then the
// part word left (masked to its bytes).
void Sum(WinsockInterfaceClass::WinsockBufferType const & packet, unsigned * crc)
{
	int const words = packet.BufferLen / 4; // signed, toward zero
	int i = 0;
	for (; i < words; ++i) {
		int word;
		std::memcpy(&word, packet.Buffer + i * 4, 4);
		Game::Add_CRC(crc, word); // 0x64DE80
	}
	int const rest = packet.BufferLen & 3;
	if (rest != 0) {
		unsigned word = 0;
		std::memcpy(&word, packet.Buffer + i * 4, 4); // a whole word is read
		word &= 0xFFFFFFFFu >> (32 - rest * 8);
		Game::Add_CRC(crc, static_cast<int>(word));
	}
}

} // namespace

// gamemd 0x7B1FD0 WinsockInterfaceClass::Build_Packet_CRC(WinsockInterfaceClass::WinsockBufferType *) (?)
void WinsockInterfaceClass::Build_Packet_CRC(WinsockBufferType * buffer)
{
	unsigned crc = 0;
	buffer->CRC = 0; // +0x1C
	// A length over 640 (the executable does not look) reads past the
	// buffer: no sum here.
	if (buffer->BufferLen <= 640) {
		Sum(*buffer, &crc);
	}
	buffer->CRC = static_cast<int>(crc);
}

// gamemd 0x7B2050 WinsockInterfaceClass::Passes_CRC_Check(WinsockInterfaceClass::WinsockBufferType *) (?)
bool WinsockInterfaceClass::Passes_CRC_Check(WinsockBufferType * buffer)
{
	if (buffer->BufferLen >= 0x280) {
		return false;
	}
	unsigned crc = 0;
	Sum(*buffer, &crc);
	if (crc == static_cast<unsigned>(buffer->CRC)) {
		return true;
	}
	// "Error in Winsock packet CRC" (compiled out).
	return false;
}

// gamemd 0x7B1DE0 WinsockInterfaceClass::Init()
bool WinsockInterfaceClass::Init()
{
	// "WinsockInterface init." (the print 0x4068E0 is compiled out, as are
	// the others below).
	if (WinsockInitialised) { // +0x3F068
		// "WinsockInterface already initialised"
		return true;
	}
	if (Unknown_B780A0 > 0 && !PacketLossWarned) { // 0xB780A0, 0xB7809C
		PacketLossWarned = true;
		Platform::Message_Box(Game::hWnd, "Warning - Packet Loss Simulation mode enabled", "Note", 0); // 0xB73550; 0x7E1460
	}
	// The WSADATA block: 0x590 bytes from operator new (0x7C8E17), freed
	// (0x7C8B3D) on every way out.
	std::vector<unsigned char> data(0x590, 0);
	Socket = -1; // +0x3F06C
	DiscardInBuffers();  // slot 5
	DiscardOutBuffers(); // slot 6
	// "About to call WSAStartup"
	int const error = Platform::Winsock_Startup(0x101, data.data()); // 0x7C89C8
	if (error != 0) {
		// "Winsock failed to initialise - error code %d."
		return false;
	}
	// "Winsock initialised OK"
	unsigned const version = static_cast<unsigned>(data[0]) | static_cast<unsigned>(data[1]) << 8; // wVersion
	// Quirk kept: the low byte must be 1 and the high byte 1, so a later
	// version is refused as "less than 1.1" too.
	if ((version & 0xFF) != 1 || ((version ^ 0x100) & 0xFFFFFF00u) != 0) {
		// "Winsock version is less than 1.1"
		return false;
	}
	// "Winsock version is %d.%d"
	MaxPacketSize = 0x222; // +0x04
	// The protocols asked about (0x84DD90): UDP (17), IPX (1000), 0. The
	// buffer is 0x1000 bytes on the stack, 128 records of 0x20.
	static int const Protocols[3] = {17, 1000, 0};
	Platform::WinsockProtocolInfo records[0x1000 / 0x20];
	unsigned long length = 0x1000;
	int const found = Platform::Winsock_EnumProtocols(Protocols, records, &length); // 0x7C89C2
	if (found == -1) {
		// "Failed to get protocol enumeration"
	} else {
		int smallest = 0x7FFFFFFF;
		// Every record the answer counts is read (quirk kept: WSAEnumProtocols
		// never counts more than the buffer holds).
		int count = found;
		if constexpr (Fixes::Enabled) {
			// FIX WinsockProtocolCount: the executable reads as many records
			// as the answer counts, past its 0x1000-byte stack buffer for more
			// than 128; this stops at the 128.
			count = found < 0x1000 / 0x20 ? found : 0x1000 / 0x20;
		}
		for (int i = 0; i < count; ++i) {
			// "Found protocol %s, max frame size is %d"
			int const size = static_cast<int>(records[i].MessageSize); // +0x18 of the record
			if (size != 0 && size != -1 && size <= smallest) {
				smallest = size;
			}
		}
		if (smallest != 0x7FFFFFFF && smallest > 400) {
			MaxPacketSize = smallest;
		}
	}
	WinsockInitialised = true;
	return true;
}

// gamemd 0x7B1B50 WinsockInterfaceClass::Close() (?)
void WinsockInterfaceClass::Close()
{
	if (WinsockInitialised) {
		StopListening();  // slot 8
		Close_Sockets();  // slot 1
		Platform::Winsock_Cleanup(); // 0x7C89B6
		WinsockInitialised = false;
	}
}

// gamemd 0x7B20E0 WinsockInterfaceClass::Get_New_Out_Buffer(bool) (?)
WinsockInterfaceClass::WinsockBufferType * WinsockInterfaceClass::Get_New_Out_Buffer(bool alternate)
{
	WinsockBufferType * own = alternate ? StaticAltOutBuffer : StaticOutBuffer;
	int & inUse = alternate ? StaticAltOutBuffersInUse : StaticOutBuffersInUse;
	int & position = alternate ? StaticAltOutBufferPos : StaticOutBufferPos;
	WinsockBufferType * buffer = nullptr;
	if (inUse == 0x80) {
		buffer = new WinsockBufferType; // operator new (0x2A0 bytes)
		buffer->Allocated = true;
		buffer->InUse = true;
	} else {
		for (int tried = 0;; ++tried) {
			if (tried > 0x7F) {
				return nullptr;
			}
			int const at = position;
			if (++position > 0x7F) {
				position = 0;
			}
			if (!own[at].InUse) {
				buffer = &own[at];
				break;
			}
		}
		buffer->InUse = true;
		++inUse;
	}
	buffer->Bool1 = alternate; // +0x17
	buffer->Bool2 = false;     // +0x18
	return buffer;
}

// gamemd 0x7B2240 WinsockInterfaceClass::Get_New_In_Buffer() (?)
WinsockInterfaceClass::WinsockBufferType * WinsockInterfaceClass::Get_New_In_Buffer()
{
	WinsockBufferType * buffer = nullptr;
	if (StaticInBuffersInUse == 0x80) { // +0x3F05C
		buffer = new WinsockBufferType;
		buffer->Allocated = true;
		buffer->InUse = true;
	} else {
		for (int tried = 0;; ++tried) {
			if (tried > 0x7F) {
				return nullptr;
			}
			int const at = StaticInBufferPos; // +0x3F050
			if (++StaticInBufferPos > 0x7F) {
				StaticInBufferPos = 0;
			}
			if (!StaticInBuffer[at].InUse) {
				buffer = &StaticInBuffer[at];
				break;
			}
		}
		buffer->InUse = true;
		++StaticInBuffersInUse;
	}
	buffer->Bool1 = false;
	buffer->Bool2 = false;
	return buffer;
}

// gamemd 0x7B2720 WinsockInterfaceClass::Set_Unknown_B780A0(int) (?)
void WinsockInterfaceClass::Set_Unknown_B780A0(int value)
{
	Unknown_B780A0 = value;
}

// gamemd 0x7B2730 WinsockInterfaceClass::Get_Unknown_B780A0() (?)
int WinsockInterfaceClass::Get_Unknown_B780A0()
{
	return Unknown_B780A0;
}
