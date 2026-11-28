#include "winsock/udpinterfaceclass.h"

#include "game/globals.h"
#include "platform/byteorder.h"
#include "ipx/ipxconnclass.h"
#include "platform/window.h"
#include "platform/winsock.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "session/nodenametype.h"
#include "ui/inputmanagerclass.h"

#include <cstdio>
#include <cstring>

IPXAddressClass UDPInterfaceClass::LoopbackAddress; // 0xA8DBB0 (zeroed in the executable; the broadcast address here until set)
bool UDPInterfaceClass::MalformedPacketSeen = false; // 0xB78124

namespace {

unsigned const Loopback = 0x7F000001u; // 127.0.0.1, before htonl

// Every item of `list` freed and taken off from the front (operator delete,
// then RemoveItem(0) inline), as the destructor and slot 12 do.
void Free_All(DynamicVectorClass<unsigned char *> & list)
{
	while (list.Count != 0) {
		delete[] list.Items[0]; // 0x7C8B3D; four bytes from operator new
		list.RemoveItem(0);
	}
}

// The four bytes of a list item as the packets carry them.
unsigned Word_At(unsigned char const * bytes)
{
	unsigned value;
	std::memcpy(&value, bytes, 4);
	return value;
}

// Binds `socket` to `port` (host order) on every interface (INADDR_ANY);
// the padding of the executable's sockaddr is its stack (zero here).
int Bind_To(int socket, unsigned short port)
{
	Platform::WinsockAddress address;
	address.Family = 2; // AF_INET
	address.Port = Platform_SwapBytes16(port); // htons, 0x7C8968
	address.Address = Platform_SwapBytes32(0); // htonl, 0x7C8962
	return Platform::Winsock_Bind(socket, &address, 16); // 0x7C8998
}

// SO_LINGER off: a linger of two zero words.
void No_Linger(int socket)
{
	unsigned short const linger[2] = {0, 0};
	Platform::Winsock_SetSockOpt(socket, 0xFFFF, 0x80, linger, 4); // SOL_SOCKET, SO_LINGER; 0x7C89A4
}

} // namespace

// gamemd 0x7B2DB0 UDPInterfaceClass::UDPInterfaceClass()
UDPInterfaceClass::UDPInterfaceClass()
{
	// WinsockInterfaceClass() (0x7B19C0) has run; the two lists are empty
	// (no storage, growing by 10). Port, NextSpareSocket, NextAddressPort
	// 0 and Socket -1 by their initializers.
}

// gamemd 0x7B4170 UDPInterfaceClass::~UDPInterfaceClass() (deleting)
// gamemd 0x7B2E50 UDPInterfaceClass::~UDPInterfaceClass()
UDPInterfaceClass::~UDPInterfaceClass()
{
	Free_All(BroadcastAddresses); // +0x3F338
	Free_All(LocalAddresses);     // +0x3F550
	Close(); // 0x7B1B50: StopListening and Close_Sockets of this class, through the vtable
	// The two lists' destructors (inline) and the base class's (0x7B1AB0)
	// follow.
}

// gamemd 0x7B36C0 UDPInterfaceClass::WriteTo(void *, int, void *, int, bool, bool, unsigned short) (?)
void UDPInterfaceClass::WriteTo(void const * buffer, int buflen, void const * address, int addresslen,
	bool alternate, bool bool2, unsigned short port)
{
	if (address != nullptr && static_cast<IPXAddressClass const *>(address)->IsBroadcast()) { // 0x53EE00
		Broadcast(buffer, buflen, alternate); // slot 4
		return;
	}
	WinsockInterfaceClass::WriteTo(buffer, buflen, address, addresslen, alternate, bool2, port); // 0x7B23B0
}

// gamemd 0x7B3720 UDPInterfaceClass::Broadcast(void *, int, bool) (?)
void UDPInterfaceClass::Broadcast(void const * buffer, int buflen, bool alternate)
{
	for (int i = 0; i < BroadcastAddresses.Count; ++i) { // +0x3F348
		WinsockBufferType * const packet = Get_New_Out_Buffer(alternate); // 0x7B20E0
		if (packet == nullptr) {
			continue; // the executable writes through the null buffer
		}
		// More than 640 bytes would run past the buffer in the executable:
		// cut here.
		std::memcpy(packet->Buffer, buffer, static_cast<std::size_t>(buflen < 0 ? 0 : (buflen > 640 ? 640 : buflen)));
		packet->BufferLen = buflen;  // +0x10
		packet->IsBroadcast = true;  // +0x14
		std::memset(packet->Header, 0, sizeof(packet->Header));
		unsigned const to = Word_At(BroadcastAddresses.Items[i]); // +0x3F33C
		std::memcpy(packet->Header + 4, &to, 4);
		packet->SrcPort = words3F350[i]; // +0x3F350, +0x1A
		Build_Packet_CRC(packet); // slot 21
		int socket;
		if (alternate) {
			AltOutBuffers.AddItem(packet); // +0x38, inline
			socket = AlternateSocket;      // +0x3F070
		} else {
			OutBuffers.AddItem(packet);    // +0x20, inline
			socket = WinsockInterfaceClass::Socket; // +0x3F06C
		}
		Platform::Send_Message(Game::hWnd, Socket_Message(socket), 0, 2); // slot 14; SendMessageA, 0xB73550
		Message_Pump(); // 0x5D4D50
	}
}

// gamemd 0x7B3890 UDPInterfaceClass::StartListening() (?)
bool UDPInterfaceClass::StartListening()
{
	if (WinsockInterfaceClass::StartListening()) { // 0x7B1BC0
		for (int i = 0; i < NextSpareSocket; ++i) { // +0x3F330
			unsigned const message = Socket_Message(-1); // slot 14
			if (Platform::Winsock_AsyncSelect(SpareSockets[i], Game::hWnd, message, 3) == -1) { // 0x7C89BC; +0x3F300
				// "Async select failed on spare socket."
				return false;
			}
		}
	}
	Message_Pump(); // 0x5D4D50
	return true;
}

// gamemd 0x7B3900 UDPInterfaceClass::StopListening() (?)
void UDPInterfaceClass::StopListening()
{
	WinsockInterfaceClass::StopListening(); // 0x7B1C50
	Close_Spare_Sockets(); // slot 28
}

// gamemd 0x7B2FF0 UDPInterfaceClass::Slot_11(char const *, unsigned short) (?)
void UDPInterfaceClass::Slot_11(char const * address, unsigned short port)
{
	unsigned char * const bytes = new unsigned char[4]; // operator new(4), 0x7C8E17
	// The four numbers are not set first: when sscanf parses fewer, the
	// rest keep the stack's bytes (quirk kept).
	int a;
	int b;
	int c;
	int d;
	if constexpr (Fixes::Enabled) {
		// FIX UDPAddressUnparsed: the executable's numbers keep its stack's
		// garbage when sscanf parses fewer than four, which C++ cannot
		// reproduce; this starts them at 0.
		a = 0;
		b = 0;
		c = 0;
		d = 0;
	}
	std::sscanf(address, "%d.%d.%d.%d", &a, &b, &c, &d); // 0x7CA530; 0x83D9FC
	bytes[0] = static_cast<unsigned char>(a);
	bytes[1] = static_cast<unsigned char>(b);
	bytes[2] = static_cast<unsigned char>(c);
	bytes[3] = static_cast<unsigned char>(d);
	if (port == 0) {
		port = static_cast<unsigned short>(GamePort); // 0x841F30
	}
	// The port goes in before the list is asked, unchecked (quirk kept:
	// from the 257th on it is written past the 256 words, into
	// LocalAddresses).
	bool store = true;
	if constexpr (Fixes::Enabled) {
		// FIX UDPBroadcastPortBound: the executable writes the 257th and
		// later ports past the 256 words (into LocalAddresses); this drops
		// them.
		store = BroadcastAddresses.Count < 256;
	}
	if (store) {
		words3F350[BroadcastAddresses.Count] = static_cast<std::int16_t>(port); // +0x3F350
	}
	if (!BroadcastAddresses.AddItem(bytes)) { // inline
		delete[] bytes; // lost in the executable
	}
}

// gamemd 0x7B2F90 UDPInterfaceClass::Slot_12() (?)
void UDPInterfaceClass::Slot_12()
{
	Free_All(BroadcastAddresses);
}

// gamemd 0x7B40F0 UDPInterfaceClass::Slot_13() (?)
int UDPInterfaceClass::Slot_13()
{
	return 2;
}

// gamemd 0x7B4100 UDPInterfaceClass::Socket_Message(int) (?)
unsigned UDPInterfaceClass::Socket_Message(int socket)
{
	if (socket == WinsockInterfaceClass::Socket || socket == -1) { // +0x3F06C
		return 0x474;
	}
	return socket == AlternateSocket ? 0x475u : 0u; // +0x3F070
}

// gamemd 0x7B3450 UDPInterfaceClass::Open_Socket(unsigned short) (?)
bool UDPInterfaceClass::Open_Socket(unsigned short)
{
	if (!WinsockInitialised && !Initialise()) { // +0x3F068; slot 25
		return false;
	}
	OpenSocket(GamePort); // slot 23, 0x841F30
	// "About to query the host name"
	// The name's buffer is not cleared: when gethostname fails its stack
	// bytes are looked up as they are (quirk kept).
	char name[0x80];
	if constexpr (Fixes::Enabled) {
		// FIX UDPHostNameUnset: the executable looks up its stack's garbage
		// as the name when gethostname fails, which C++ cannot reproduce;
		// this looks up an empty name.
		name[0] = 0;
	}
	if (Platform::Winsock_GetHostName(name, 0x80) != 0) { // 0x7C89CE
		// "Host name is '%s'" (printed on a failure: the test is inverted)
	}
	// "About to call gethostbyname"
	Platform::WinsockHost const * const host = Platform::Winsock_GetHostByName(name); // 0x7C8980
	if (host == nullptr) {
		Platform::Winsock_GetLastError(); // "gethostbyname failed! Error code %d" (0x830E28)
	}
	Free_All(LocalAddresses); // +0x3F550
	bool listed = true;
	if constexpr (Fixes::Enabled) {
		// FIX UDPNoHostEntry: the executable reads h_addr_list through the
		// null host a failed gethostbyname answers (a fault); this leaves
		// the list empty.
		listed = host != nullptr;
	}
	if (listed) {
		for (unsigned char * const * entry = host->Addresses; *entry != nullptr; ++entry) { // +0x0C
			// "Found local address: %d.%d.%d.%d"
			unsigned char * const copy = new unsigned char[4]; // 0x7C8E17
			std::memcpy(copy, *entry, 4);
			if (!LocalAddresses.AddItem(copy)) { // inline
				delete[] copy; // lost in the executable
			}
		}
	}
	// "About to open alternate UDP socket"
	AlternateSocket = Platform::Winsock_Socket(2, 2, 0); // AF_INET, SOCK_DGRAM; 0x7C899E; +0x3F070
	if (AlternateSocket == -1) {
		return false;
	}
	// "About to bind the UDP socket"
	if (Bind_To(AlternateSocket, static_cast<unsigned short>(AlternatePort)) == -1) { // 0x841F38
		Close_Sockets(); // slot 1
		return false;
	}
	No_Linger(AlternateSocket);
	WinsockInterfaceClass::Set_Socket_Options(AlternateSocket); // 0x7B2630
	// "Alternate UDP Socket init complete"
	return true;
}

// gamemd 0x7B3AA0 UDPInterfaceClass::Slot_16(void *, unsigned, unsigned, long) (?)
int UDPInterfaceClass::Slot_16(void *, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	bool alternate = false;
	int socket;
	if (message == 0x474) {
		socket = WinsockInterfaceClass::Socket; // +0x3F06C
		int const given = static_cast<int>(wParam);
		if (given != socket) {
			for (int i = 0; i < NextSpareSocket; ++i) {
				if (SpareSockets[i] == given) {
					socket = SpareSockets[i];
					break;
				}
			}
		}
	} else if (message == 0x475) {
		socket = AlternateSocket; // +0x3F070
		alternate = true;
	} else {
		return 1;
	}
	unsigned const events = static_cast<unsigned>(lParam);
	unsigned const error = events >> 16;

	if ((events & 0xFFFF) == 1) { // FD_READ
		if (error != 0) {
			// "FD_READ - Got error code %d"
			Clear_Socket_Error(socket); // slot 9
			return 0;
		}
		Platform::WinsockAddress from;
		int fromLength = 16;
		int const got = Platform::Winsock_RecvFrom(socket, ReceiveBuffer, 0x280, 0, &from, &fromLength); // 0x7C89AA; +0x3F074
		if (got == -1) {
			Clear_Socket_Error(socket);
			return 0;
		}
		if (got == 0) {
			return 0;
		}
		// A broadcast of this computer's own comes back: ignored.
		if (!alternate && !Game::Network::UseRouteServer) { // 0xA8DBA0
			for (int i = 0; i < LocalAddresses.Count; ++i) { // +0x3F560
				if (Word_At(LocalAddresses.Items[i]) == from.Address) {
					return 0;
				}
			}
		}
		int const loss = Get_Unknown_B780A0(); // 0x7B2730: the simulated loss in percent
		if (loss > 0 && Randomizer::Global.RandomRanged(0, 99) <= loss) { // 0x65C7E0 on 0x886B88
			return 0;
		}
		WinsockBufferType * const packet = Get_New_In_Buffer(); // 0x7B2240
		if constexpr (Fixes::Enabled) {
			if (packet == nullptr) {
				// FIX UDPReadNoBuffer: the executable writes the packet through
				// the null buffer Get_New_In_Buffer answers when all are in use
				// (a fault); this drops the packet.
				return 0;
			}
		}
		int const length = got - 4;
		packet->BufferLen = length; // +0x10
		std::int32_t crc;
		std::memcpy(&crc, ReceiveBuffer, 4);
		packet->CRC = crc;          // +0x1C
		packet->Bool1 = alternate;  // +0x17
		packet->Bool2 = false;      // +0x18
		// rep movsd / movsb of `length` bytes (quirk kept: fewer than four
		// bytes read make a count past 4 GB, a fault).
		std::size_t copy = static_cast<std::size_t>(static_cast<unsigned>(length));
		if constexpr (Fixes::Enabled) {
			// FIX UDPReadShortPacket: the executable copies a negative length
			// (fewer than four bytes read) as a count past 4 GB; this copies
			// nothing for it.
			copy = length > 0 ? static_cast<std::size_t>(length) : 0;
		}
		std::memcpy(packet->Buffer, ReceiveBuffer + 4, copy); // +0x3F078
		if (!Passes_CRC_Check(packet)) { // slot 22
			std::memcpy(packet->Header + 4, &from.Address, 4);
			// "Throwing away malformed packet from %d . %d . %d . %d ; %d"
			if (!MalformedPacketSeen) {
				MalformedPacketSeen = true;
			}
			if (packet->Allocated) { // +0x16
				delete packet; // 0x7C8B3D
				return 0;
			}
			// Quirk kept: the in buffer is handed back, but the out
			// buffers' count goes down (the shared tail of the FD_WRITE
			// path).
			packet->InUse = false; // +0x15
			--StaticOutBuffersInUse; // +0x3F060
			return 0;
		}
		std::memset(packet->Header, 0, sizeof(packet->Header));
		if (from.Address == Platform_SwapBytes32(Loopback)) { // htonl
			packet->SrcPort = 0;
			std::memcpy(packet->Header, &LoopbackAddress, 12); // 0xA8DBB0, three words
		} else {
			packet->SrcPort = static_cast<std::int16_t>(Platform_SwapBytes16(from.Port)); // ntohs, 0x7C8974
			std::memcpy(packet->Header + 4, &from.Address, 4);
		}
		InBuffers.AddItem(packet); // +0x08, inline: lost when the queue is full and may not grow
		return 0;
	}

	if ((events & 0xFFFF) != 2) { // FD_WRITE
		return 0;
	}
	if (Socket != -1) { // +0x3F334: a selected spare socket sends
		for (int i = 0; i < NextSpareSocket; ++i) {
			if (SpareSockets[i] == Socket) {
				socket = Socket; // "FD_WRITE - Using socket %d"
			}
		}
	}
	if (error != 0) {
		// "FD_WRITE - Got error code %d"
		Clear_Socket_Error(socket); // slot 9
		return 0;
	}
	DynamicVectorClass<WinsockBufferType *> & queue = alternate ? AltOutBuffers : OutBuffers; // +0x38 / +0x20
	if (queue.Count == 0) {
		// "FD_WRITE - No OutBuffers left - nothing to do" (or AltOutBuffers)
		return 0;
	}
	WinsockBufferType * const packet = queue.Items[0];
	Platform::WinsockAddress to;
	to.Family = 2;
	std::memcpy(&to.Address, packet->Header + 4, 4);
	to.Port = Platform_SwapBytes16(static_cast<unsigned short>(packet->SrcPort)); // htons
	if (alternate) {
		// Anything not for this computer goes to port 1235 on it.
		if (to.Address != Platform_SwapBytes32(Loopback)) {
			to.Port = Platform_SwapBytes16(static_cast<unsigned short>(AlternateTargetPort)); // 0x841F34
			to.Address = Platform_SwapBytes32(Loopback);
		}
	} else {
		unsigned short const port = packet->SrcPort != 0 ? static_cast<unsigned short>(packet->SrcPort)
			: static_cast<unsigned short>(GamePort); // 0x841F30
		to.Port = Platform_SwapBytes16(port);
		unsigned loopbackNode;
		std::memcpy(&loopbackNode, LoopbackAddress.NodeAddress, 4); // 0xA8DBB4
		if (to.Address == loopbackNode) {
			bool toServer = NodeNameType::Array.Count == 0; // 0xA8DA84
			if (!toServer) {
				IPXAddressClass host;
				std::memcpy(&host, NodeNameType::Array.Items[0]->Address, sizeof(host)); // +0x28 of the first node
				toServer = LoopbackAddress == host; // 0x53EE70
			}
			if (toServer) {
				to.Address = Platform_SwapBytes32(Loopback);
				to.Port = Platform_SwapBytes16(static_cast<unsigned short>(RouteServer::Port)); // 0x841F3C
			}
		}
	}
	unsigned short const port = Platform_SwapBytes16(to.Port); // ntohs
	bool unreachable = false;
	for (int i = 0; i < NextAddressPort; ++i) { // +0x3F568
		if (static_cast<unsigned short>(Ports[i]) == port && static_cast<unsigned>(Addresses[i]) == to.Address) {
			unreachable = true; // "FD_WRITE - %d.%d.%d.%d ; %d is unreachable"
			break;
		}
	}
	if (!unreachable) {
		// "sendto %d.%d.%d.%d ; %d": the CRC word and the data.
		unsigned char data[4 + 640];
		std::memcpy(data, &packet->CRC, 4);
		int const length = packet->BufferLen; // +0x10
		std::memcpy(data + 4, packet->Buffer, static_cast<std::size_t>(length < 0 ? 0 : (length > 640 ? 640 : length)));
		if (Platform::Winsock_SendTo(socket, data, length + 4, 0, &to, 16) == -1 // 0x7C89B0
			&& Platform::Winsock_GetLastError() != 10035) { // WSAEWOULDBLOCK
			// "sendto returned error %d"
			Clear_Socket_Error(socket); // slot 9
			return 0;
		}
	}
	// Sent, unreachable, or refused as WSAEWOULDBLOCK (quirk kept: dropped
	// unsent): off the queue.
	queue.RemoveItem(0); // inline
	if (packet->Allocated) {
		delete packet;
		return 0;
	}
	packet->InUse = false;
	if (alternate) {
		--StaticAltOutBuffersInUse; // +0x3F064
	} else {
		--StaticOutBuffersInUse; // +0x3F060
	}
	return 0;
}

// gamemd 0x7B4140 UDPInterfaceClass::Slot_18() (?)
int UDPInterfaceClass::Slot_18()
{
	return LocalAddresses.Count; // +0x3F560
}

// gamemd 0x7B4150 UDPInterfaceClass::Slot_19(int) (?)
unsigned char * UDPInterfaceClass::Slot_19(int index)
{
	return LocalAddresses.Items[index]; // +0x3F554, unchecked
}

// gamemd 0x7B30B0 UDPInterfaceClass::OpenSocket(int)
bool UDPInterfaceClass::OpenSocket(int port)
{
	if (WinsockInterfaceClass::Socket != -1) { // +0x3F06C
		Platform::Winsock_CloseSocket(WinsockInterfaceClass::Socket); // 0x7C8992
		WinsockInterfaceClass::Socket = -1;
	}
	// "About to open primary UDP socket"
	WinsockInterfaceClass::Socket = Platform::Winsock_Socket(2, 2, 0); // AF_INET, SOCK_DGRAM; 0x7C899E
	if (WinsockInterfaceClass::Socket == -1) {
		return false;
	}
	unsigned short const asked = static_cast<unsigned short>(port); // the low word only
	unsigned short bound;
	if (asked != 0) {
		Port = static_cast<std::int16_t>(asked); // +0x3F2FC
		bound = asked;
	} else {
		Port = 0;
		bound = static_cast<unsigned short>(GamePort); // 0x841F30
	}
	// "About to bind the UDP socket to port %d"
	if (Bind_To(WinsockInterfaceClass::Socket, bound) == -1) {
		Platform::Winsock_GetLastError(); // "Bind failed with error code %d"
		Close_Sockets(); // slot 1
		return false;
	}
	No_Linger(WinsockInterfaceClass::Socket);
	WinsockInterfaceClass::Set_Socket_Options(-1); // 0x7B2630: the primary socket
	// "Primary UDP Socket init complete"
	return true;
}

// gamemd 0x7B4160 UDPInterfaceClass::Get_Port() (?)
unsigned short UDPInterfaceClass::Get_Port()
{
	return static_cast<unsigned short>(Port); // +0x3F2FC
}

// gamemd 0x7B3430 UDPInterfaceClass::Initialise() (?)
bool UDPInterfaceClass::Initialise()
{
	if (!Init()) { // 0x7B1DE0
		return false;
	}
	NextSpareSocket = 0; // +0x3F330
	return true;
}

// gamemd 0x7B31E0 UDPInterfaceClass::Open_Spare_Socket(unsigned short) (?)
bool UDPInterfaceClass::Open_Spare_Socket(unsigned short port)
{
	if (port == 0) {
		return false;
	}
	for (int i = 0; i < NextSpareSocket; ++i) {
		if (static_cast<unsigned short>(SpareSocketPorts[i]) == port) { // +0x3F320
			return false;
		}
	}
	// "About to open spare UDP socket"
	int const socket = Platform::Winsock_Socket(2, 2, 0); // 0x7C899E
	if (socket == -1) {
		return false;
	}
	// "Got spare socket %d", "About to bind the UDP socket to port %d"
	bool refused = Bind_To(socket, port) == -1;
	if constexpr (Fixes::Enabled) {
		// FIX UDPSpareSocketBound: the executable adds a ninth and later
		// spare socket past its eight slots (SpareSockets, SpareSocketPorts:
		// into the fields after them); this refuses it like a failed bind.
		refused = refused || NextSpareSocket >= 8;
	}
	if (refused) {
		// "Failed to bind spare socket to port %d"
		Platform::Winsock_CloseSocket(socket); // 0x7C8992
		return false;
	}
	SpareSocketPorts[NextSpareSocket] = static_cast<std::int16_t>(port);
	SpareSockets[NextSpareSocket] = socket; // +0x3F300
	++NextSpareSocket;
	WinsockInterfaceClass::Set_Socket_Options(socket); // 0x7B2630
	// "Spare UDP Socket init complete"
	return true;
}

// gamemd 0x7B3310 UDPInterfaceClass::Close_Spare_Socket(unsigned short) (?)
void UDPInterfaceClass::Close_Spare_Socket(unsigned short port)
{
	if (port == 0) {
		return;
	}
	int found = 0;
	while (found < NextSpareSocket && static_cast<unsigned short>(SpareSocketPorts[found]) != port) {
		++found;
	}
	if (found >= NextSpareSocket) {
		return;
	}
	// "Closing spare socket %d"
	Platform::Winsock_CloseSocket(SpareSockets[found]); // 0x7C8992
	if (SpareSockets[found] == Socket) { // +0x3F334
		Socket = -1;
	}
	for (int i = found; i < NextSpareSocket - 1; ++i) {
		SpareSockets[i] = SpareSockets[i + 1];
		SpareSocketPorts[i] = SpareSocketPorts[i + 1];
	}
	--NextSpareSocket;
}

// gamemd 0x7B3A20 UDPInterfaceClass::Close_Spare_Sockets() (?)
void UDPInterfaceClass::Close_Spare_Sockets()
{
	for (int i = 0; i < NextSpareSocket; ++i) {
		// "Closing spare socket %d"
		Platform::Winsock_AsyncSelect(SpareSockets[i], Game::hWnd, 0, 0); // 0x7C89BC
		Platform::Winsock_CloseSocket(SpareSockets[i]); // 0x7C8992
	}
	NextSpareSocket = 0;
	Socket = -1;
}

// gamemd 0x7B33D0 UDPInterfaceClass::Select_Spare_Socket(unsigned short) (?)
void UDPInterfaceClass::Select_Spare_Socket(unsigned short port)
{
	if (port != 0 && port != GamePort) { // 0x841F30, compared as a whole word
		for (int i = 0; i < NextSpareSocket; ++i) {
			if (static_cast<unsigned short>(SpareSocketPorts[i]) == port) {
				Socket = SpareSockets[i];
				return;
			}
		}
	}
	Socket = -1;
}

// gamemd 0x7B3920 UDPInterfaceClass::Mark_Unreachable(unsigned const *, unsigned short) (?)
void UDPInterfaceClass::Mark_Unreachable(unsigned const * address, unsigned short port)
{
	if (NextAddressPort >= 16) { // +0x3F568
		return;
	}
	for (int i = 0; i < NextAddressPort; ++i) {
		if (static_cast<unsigned short>(Ports[i]) == port && static_cast<unsigned>(Addresses[i]) == *address) {
			return;
		}
	}
	// "Marking address %d.%d.%d.%d ; %d as unreachable"
	Addresses[NextAddressPort] = static_cast<int>(*address); // +0x3F56C
	Ports[NextAddressPort] = static_cast<std::int16_t>(port); // +0x3F5AC
	++NextAddressPort;
}

// gamemd 0x7B39D0 UDPInterfaceClass::Is_Reachable(unsigned const *, unsigned short) const (?)
bool UDPInterfaceClass::Is_Reachable(unsigned const * address, unsigned short port) const
{
	for (int i = 0; i < NextAddressPort; ++i) {
		if (static_cast<unsigned short>(Ports[i]) == port && static_cast<unsigned>(Addresses[i]) == *address) {
			return false;
		}
	}
	return true;
}
