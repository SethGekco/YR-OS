#include "winsock/ipxinterfaceclass.h"

#include "ipx/ipxaddressclass.h"
#include "platform/byteorder.h"
#include "platform/osversion.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"

#include <cstdio>
#include <cstring>

bool IPXInterfaceClass::MalformedPacketSeen = false; // 0xB7801C

namespace {

int const AddressFamilyIpx = 6;    // AF_IPX
int const ProtocolIpx = 1000;      // NSPROTO_IPX, the option level of the IPX options
int const OptionPacketType = 0x4000;   // IPX_PTYPE
int const OptionFilterType = 0x4001;   // IPX_FILTERPTYPE
int const OptionAddress = 0x4007;      // IPX_ADDRESS
int const OptionMaxAdapterNum = 0x400D; // IPX_MAX_ADAPTER_NUM
int const WouldBlock = 10035;      // WSAEWOULDBLOCK

// IPX_ADDRESS_DATA, the record IPX_ADDRESS reads (24 bytes): the card
// asked for in, its address out.
struct IpxAddressData
{
	int AdapterNum = 0;            // +0x00
	unsigned char Network[4] = {}; // +0x04
	unsigned char Node[6] = {};    // +0x08
	bool Wan = false;              // +0x0E
	bool Status = false;           // +0x0F
	int MaxPacket = 0;             // +0x10
	unsigned LinkSpeed = 0;        // +0x14
};
static_assert(sizeof(IpxAddressData) == 24, "IPX_ADDRESS_DATA is 24 bytes");

// The sockaddr_ipx in the WinsockAddress the calls take (its first 14
// bytes; the two after are zero).
Platform::WinsockAddress To_Sockaddr(Platform::WinsockIpxAddress const & ipx)
{
	Platform::WinsockAddress address;
	std::memcpy(static_cast<void *>(&address), &ipx, sizeof(ipx));
	return address;
}

Platform::WinsockIpxAddress From_Sockaddr(Platform::WinsockAddress const & address)
{
	Platform::WinsockIpxAddress ipx;
	std::memcpy(static_cast<void *>(&ipx), &address, sizeof(ipx));
	return ipx;
}

// The buffer's header as the IPX address it holds (twelve bytes).
IPXAddressClass Header_Address(WinsockInterfaceClass::WinsockBufferType const & buffer)
{
	IPXAddressClass address;
	std::memcpy(&address, buffer.Header, sizeof(address));
	return address;
}

// Hands an out or in buffer back: freed when it came from the heap, else
// no longer in use and one fewer of the out buffers counted (for the in
// buffer of a malformed packet too: the original's shared tail).
void Release(WinsockInterfaceClass & self, WinsockInterfaceClass::WinsockBufferType * buffer)
{
	if (buffer->Allocated) { // +0x16
		delete buffer; // 0x7C8B3D
		return;
	}
	buffer->InUse = false; // +0x15
	--self.StaticOutBuffersInUse; // +0x3F060
}

} // namespace

// gamemd 0x7B0D90 IPXInterfaceClass::IPXInterfaceClass() (?)
IPXInterfaceClass::IPXInterfaceClass()
{
	// WinsockInterfaceClass() (0x7B19C0) has run.
	std::memset(NetworkNumber, 0xFF, sizeof(NetworkNumber)); // +0x3F2FC
	std::memset(BroadcastNode, 0xFF, sizeof(BroadcastNode)); // +0x3F300, +0x3F304
	std::memset(LocalNode, 0xFF, sizeof(LocalNode));         // +0x3F306, +0x3F30A
}

// gamemd 0x7B1790 IPXInterfaceClass::~IPXInterfaceClass() (?)
IPXInterfaceClass::~IPXInterfaceClass()
{
	// ~WinsockInterfaceClass (0x7B1AB0) follows; the flag frees the object.
}

// gamemd 0x7B1770 IPXInterfaceClass::Slot_13() (?)
int IPXInterfaceClass::Slot_13()
{
	return 1;
}

// gamemd 0x7B1780 IPXInterfaceClass::Socket_Message(int) (?)
unsigned IPXInterfaceClass::Socket_Message(int)
{
	return 0x473;
}

// gamemd 0x7B0DD0 IPXInterfaceClass::Get_Net_Card_Address(int, sockaddr_ipx *) (?)
int IPXInterfaceClass::Get_Net_Card_Address(int card, Platform::WinsockIpxAddress * address)
{
	int const scratch = Platform::Winsock_Socket(AddressFamilyIpx, 2, ProtocolIpx); // SOCK_DGRAM; 0x7C899E
	if (scratch == -1) {
		return 0;
	}
	Platform::WinsockIpxAddress any;
	any.Family = AddressFamilyIpx;
	Platform::WinsockAddress const anyAddress = To_Sockaddr(any);
	if (Platform::Winsock_Bind(scratch, &anyAddress, 14) == -1) { // 0x7C8998
		Platform::Winsock_CloseSocket(scratch); // 0x7C8992
		return 0;
	}
	int count = 1;
	int length = 4;
	OSVersionClass const & os = OSVersionClass::Instance; // 0x887598
	if (os.IsWin9x && os.Major == 4 && os.Minor == 0) { // +0x8C, +0x00, +0x04
		// "Skipping IPX_MAX_ADAPTER_NUM call for Windows 95"
	} else if (Platform::Winsock_GetSockOpt(scratch, ProtocolIpx, OptionMaxAdapterNum, &count, &length) == 0) { // 0x7C898C
		if (card >= count) {
			// Quirk kept: the scratch socket is not closed.
			return 0;
		}
	} else {
		// "getsockopt with IPX_MAX_ADAPTER_NUM failed with error %d"
	}
	IpxAddressData data;
	data.AdapterNum = card;
	int dataLength = 24;
	if (Platform::Winsock_GetSockOpt(scratch, ProtocolIpx, OptionAddress, &data, &dataLength) == -1) {
		// "Failed to get address of net card %d - error %d"
		Platform::Winsock_CloseSocket(scratch);
		return 0;
	}
	std::memcpy(address->Network, data.Network, 4); // +2
	std::memcpy(NetworkNumber, data.Network, 4);     // +0x3F2FC
	std::memcpy(address->Node, data.Node, 6);        // +6
	Platform::Winsock_CloseSocket(scratch);
	return 1;
}

// gamemd 0x7B0F50 IPXInterfaceClass::Get_Net_Card_Address_String(int, char *, int) (?)
int IPXInterfaceClass::Get_Net_Card_Address_String(int card, char * text, int length)
{
	if (!WinsockInitialised) { // +0x3F068
		return 0;
	}
	Platform::WinsockIpxAddress address;
	int const found = Get_Net_Card_Address(card, &address);
	if (found == 0) {
		return found;
	}
	char line[256];
	unsigned char const * n = address.Network;
	unsigned char const * m = address.Node;
	if (found == 2) {
		// Never taken: Get_Net_Card_Address answers 0 or 1.
		std::snprintf(line, sizeof(line), "?? ?? ?? ?? : %02x %02x %02x %02x %02x %02x", m[0], m[1], m[2], m[3], m[4],
			m[5]); // 0x7C8EF4 sprintf
	} else {
		std::snprintf(line, sizeof(line), "%02x %02x %02x %02x : %02x %02x %02x %02x %02x %02x", n[0], n[1], n[2], n[3],
			m[0], m[1], m[2], m[3], m[4], m[5]);
	}
	int const used = static_cast<int>(std::strlen(line));
	if (length <= used) {
		return 0;
	}
	std::memcpy(text, line, static_cast<std::size_t>(used) + 1);
	return found;
}

// gamemd 0x7B10C0 IPXInterfaceClass::Open_Socket(unsigned short) (?)
bool IPXInterfaceClass::Open_Socket(unsigned short socket)
{
	if (!WinsockInitialised) {
		if (!Init()) { // 0x7B1DE0, directly
			return false;
		}
	} else if (Socket != -1) { // +0x3F06C
		return false;
	}
	SocketNumber = socket; // +0x3F30C
	// "IPX Socket number is %04x"
	Platform::WinsockIpxAddress bindAddress;
	bindAddress.Family = AddressFamilyIpx;
	std::memset(bindAddress.Node, 0xFF, sizeof(bindAddress.Node));
	bindAddress.Socket = Platform_SwapBytes16(socket); // htons, 0x7C8968
	// "About to create an IPX socket"
	Socket = Platform::Winsock_Socket(AddressFamilyIpx, 2, ProtocolIpx);
	if (Socket == -1) {
		// "Failed to create IPX socket - error code %d."
		Platform::Winsock_CloseSocket(Socket); // on -1, as written
		return false;
	}
	// "IPX Socket created OK"
	if (Get_Net_Card_Address(NetCard, &bindAddress) == 0) { // +0x3F2F8
		// "IPX Error - failed to get the net card address"
		Platform::Winsock_CloseSocket(Socket); // quirk kept: Socket keeps the closed number
		return false;
	}
	// "IPX net card address is %02x ... : %02x ..."
	std::memcpy(LocalNode, bindAddress.Node, sizeof(LocalNode)); // +0x3F306
	// "About to bind IPX Socket"
	Platform::WinsockAddress const bound = To_Sockaddr(bindAddress);
	if (Platform::Winsock_Bind(Socket, &bound, 16) == -1) { // a length of 16 for the 14-byte sockaddr_ipx
		// "IPX socket bind failed with error code %d"
		Platform::Winsock_CloseSocket(Socket);
		return false;
	}
	// "IPX Socket bound OK"
	int const on = 1;
	int const packetType = 4;
	if (Platform::Winsock_SetSockOpt(Socket, 0xFFFF, 0x20, &on, 4) == -1) { // SOL_SOCKET, SO_BROADCAST; 0x7C89A4
		// "Failed to set IPX socket option SO_BROADCAST - error code %d."
	}
	if (Platform::Winsock_SetSockOpt(Socket, ProtocolIpx, OptionPacketType, &packetType, 4) == -1) {
		// "Failed to set IPX protocol option IPX_PTYPE - error code %d."
	}
	if (Platform::Winsock_SetSockOpt(Socket, ProtocolIpx, OptionFilterType, &packetType, 4) == -1) {
		// "Failed to set IPX protocol option IPX_FILTERTYPE - error code %d."
	}
	WinsockInterfaceClass::Set_Socket_Options(-1); // 0x7B2630, directly
	// "IPX Socket init complete"
	return true;
}

// gamemd 0x7B13D0 IPXInterfaceClass::Slot_16(void *, unsigned, unsigned, long) (?)
int IPXInterfaceClass::Slot_16(void *, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (message != 0x473) {
		return 1;
	}
	unsigned const events = static_cast<unsigned>(lParam);
	unsigned const error = events >> 16;
	unsigned const event = events & 0xFFFF;

	if (event == 1) { // FD_READ
		if (error != 0) {
			Clear_Socket_Error(Socket); // slot 9
			return 0;
		}
		Platform::WinsockAddress fromAddress;
		int fromLength = 14;
		int const got = Platform::Winsock_RecvFrom(Socket, ReceiveBuffer, 0x280, 0, &fromAddress, &fromLength); // 0x7C89AA
		if (got == -1) {
			if (Platform::Winsock_GetLastError() != WouldBlock) { // 0x7C897A
				Clear_Socket_Error(Socket);
			}
			return 0;
		}
		if (got == 0) {
			return 0;
		}
		Platform::WinsockIpxAddress const from = From_Sockaddr(fromAddress);
		// This computer's own broadcast come back: ignored.
		if (std::memcmp(from.Network, NetworkNumber, 4) == 0 && std::memcmp(from.Node, LocalNode, 6) == 0) {
			return 0;
		}
		int const loss = Get_Unknown_B780A0(); // 0x7B2730: the simulated loss in percent
		if (loss > 0 && Randomizer::Global.RandomRanged(0, 99) <= loss) { // 0x65C7E0 on 0x886B88
			return 0;
		}
		WinsockBufferType * const packet = Get_New_In_Buffer(); // 0x7B2240
		if constexpr (Fixes::Enabled) {
			if (packet == nullptr) {
				// FIX IPXReadNoBuffer: the executable writes the packet through
				// the null buffer Get_New_In_Buffer answers when all are in use
				// (a fault); this drops the packet.
				return 0;
			}
		}
		int const length = got - 4;
		packet->BufferLen = length; // +0x10
		std::int32_t crc;
		std::memcpy(&crc, ReceiveBuffer, 4); // +0x3F074
		packet->CRC = crc; // +0x1C
		// rep movsd / movsb of `length` bytes (quirk kept: fewer than four
		// bytes read make a count past 4 GB, a fault).
		std::size_t copy = static_cast<std::size_t>(static_cast<unsigned>(length));
		if constexpr (Fixes::Enabled) {
			// FIX IPXReadShortPacket: the executable copies a negative length
			// (fewer than four bytes read) as a count past 4 GB; this copies
			// nothing for it.
			copy = length > 0 ? static_cast<std::size_t>(length) : 0;
		}
		std::memcpy(packet->Buffer, ReceiveBuffer + 4, copy); // +0x3F078
		if (!Passes_CRC_Check(packet)) { // slot 22
			// "Throwing away malformed packet"
			if (!MalformedPacketSeen) {
				MalformedPacketSeen = true;
			}
			Release(*this, packet); // quirk kept: an in buffer, the out count goes down
			return 0;
		}
		IPXAddressClass sender = Header_Address(*packet);
		sender.Set(from.Network, from.Node, 0); // 0x53ED20
		std::memcpy(packet->Header, &sender, sizeof(sender));
		InBuffers.AddItem(packet); // +0x08, inline: lost when the queue is full and may not grow
		return 0;
	}

	if (event != 2) { // FD_WRITE
		return 0;
	}
	if (error != 0) {
		Clear_Socket_Error(Socket);
		return 0;
	}
	while (OutBuffers.Count != 0) { // +0x30
		WinsockBufferType * const packet = OutBuffers.Items[0];
		Platform::WinsockIpxAddress to;
		to.Family = AddressFamilyIpx;
		to.Socket = Platform_SwapBytes16(static_cast<unsigned short>(SocketNumber)); // htons of the word at +0x3F30C
		if (packet->IsBroadcast) { // +0x14
			std::memcpy(to.Network, NetworkNumber, 4); // +0x3F2FC
			std::memcpy(to.Node, BroadcastNode, 6);    // +0x3F300
		} else {
			Header_Address(*packet).Get(to.Network, to.Node); // 0x53EDA0
		}
		// The CRC word and the data, as one block from +0x1C.
		unsigned char data[4 + 640];
		std::memcpy(data, &packet->CRC, 4);
		int const length = packet->BufferLen;
		std::memcpy(data + 4, packet->Buffer, static_cast<std::size_t>(length < 0 ? 0 : (length > 640 ? 640 : length)));
		Platform::WinsockAddress const toAddress = To_Sockaddr(to);
		if (Platform::Winsock_SendTo(Socket, data, length + 4, 0, &toAddress, 14) == -1 // 0x7C89B0
			&& Platform::Winsock_GetLastError() != WouldBlock) {
			Clear_Socket_Error(Socket); // slot 9; the packet stays queued
			return 0;
		}
		// Sent, or refused as WSAEWOULDBLOCK (quirk kept: dropped unsent).
		OutBuffers.RemoveItem(0); // inline
		Release(*this, packet);
	}
	return 0;
}
