// The network interface over Windows sockets (WinsockInterfaceClass), wave
// 16a network pass: the constructor and destructor body, the buffers
// handed out, the packets written, broadcast and read through the in-memory
// queues, the socket calls over the platform's loopback, the stub slots and
// the packet CRC (its step Game::Add_CRC, 0x64DE80, converted: the
// rotate-left-and-add the expected values assume).
// Expected values by hand from the disassembly.
// VERIFIES 0x7B19C0
// VERIFIES 0x7B1AB0
// VERIFIES 0x7B22E0
// VERIFIES 0x7B23B0
// VERIFIES 0x7B24E0
// VERIFIES 0x7B1BC0
// VERIFIES 0x7B25E0
// VERIFIES 0x7B2630
// VERIFIES 0x7B1720
// VERIFIES 0x7B1730
// VERIFIES 0x7B2740
// VERIFIES 0x7B2750
// VERIFIES 0x7B2760
// VERIFIES 0x7B2770
// VERIFIES 0x7B26D0
// VERIFIES 0x7B1740
// VERIFIES 0x7B1750
// VERIFIES 0x7B1760
// VERIFIES 0x7B1FD0
// VERIFIES 0x7B2050
// VERIFIES 0x7B1B50
// VERIFIES 0x7B20E0
// VERIFIES 0x7B2240
// VERIFIES 0x7B2720
// VERIFIES 0x7B2730
#include "game/globals.h"
#include "platform/window.h"
#include "platform/winsock.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Buffer = WinsockInterfaceClass::WinsockBufferType;

std::vector<std::string> calls;
int selectFailOn = -2;
char windowStandIn = 0;

void Record()
{
	Platform::CloseSocketHandler = [](int socket) {
		calls.push_back("close " + std::to_string(socket));
		return 0;
	};
	Platform::AsyncSelectHandler = [](int socket, void *, unsigned message, long events) {
		calls.push_back("select " + std::to_string(socket) + " " + std::to_string(message) + " "
			+ std::to_string(events));
		return socket == selectFailOn ? -1 : 0;
	};
	Platform::CleanupHandler = []() {
		calls.push_back("cleanup");
		return 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		calls.push_back(std::string("message ") + (window == &windowStandIn ? "window " : "other ")
			+ std::to_string(message) + " " + std::to_string(wParam) + " " + std::to_string(lParam));
		return 0;
	};
}

void Unrecord()
{
	Platform::CloseSocketHandler = nullptr;
	Platform::AsyncSelectHandler = nullptr;
	Platform::CleanupHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
}

// An interface whose socket message is its socket plus 0x400.
struct Messaging : WinsockInterfaceClass
{
	unsigned Socket_Message(int socket) override { return 0x400u + static_cast<unsigned>(socket); }
};

void TestConstruction()
{
	WinsockInterfaceClass * const winsock = new WinsockInterfaceClass;
	Check("ctor", winsock->MaxPacketSize == 0x240 && winsock->Socket == -1 && winsock->AlternateSocket == -1
		&& !winsock->WinsockInitialised && winsock->InBuffers.Count == 0 && winsock->StaticOutBuffersInUse == 0);
	Check("ctor: the alternate buffers marked", winsock->StaticAltOutBuffer[0].Bool1
		&& winsock->StaticAltOutBuffer[127].Bool1 && !winsock->StaticOutBuffer[127].Bool1
		&& !winsock->StaticInBuffer[5].InUse && !winsock->StaticOutBuffer[5].Allocated);

	Game::hWnd = &windowStandIn;
	calls.clear();
	winsock->Close();
	Check("Close: not set up, nothing", calls.empty());
	winsock->WinsockInitialised = true;
	winsock->Socket = 5;
	winsock->AlternateSocket = 6;
	winsock->Close();
	Check("Close", calls == std::vector<std::string>{"select 5 0 0", "select 6 0 0", "close 5", "close 6", "cleanup"}
		&& !winsock->WinsockInitialised && winsock->Socket == -1);
	winsock->WinsockInitialised = true;
	winsock->Socket = 7;
	calls.clear();
	delete winsock;
	Check("destructor body: set up", calls == std::vector<std::string>{"select 7 0 0", "close 7", "cleanup"});
}

void TestBuffers()
{
	WinsockInterfaceClass * const winsock = new WinsockInterfaceClass;
	Buffer * first = winsock->Get_New_Out_Buffer(false);
	Check("Get_New_Out_Buffer: the first of the class's own", first == &winsock->StaticOutBuffer[0] && first->InUse
		&& !first->Bool1 && !first->Bool2 && winsock->StaticOutBuffersInUse == 1 && winsock->StaticOutBufferPos == 1);
	winsock->StaticOutBuffer[1].InUse = true;
	winsock->StaticOutBuffer[1].Bool2 = true;
	Check("Get_New_Out_Buffer: one in use passed over", winsock->Get_New_Out_Buffer(false) == &winsock->StaticOutBuffer[2]
		&& winsock->StaticOutBufferPos == 3);
	winsock->StaticAltOutBufferPos = 127;
	Buffer * alternate = winsock->Get_New_Out_Buffer(true);
	Check("Get_New_Out_Buffer: the alternate ones, round", alternate == &winsock->StaticAltOutBuffer[127]
		&& alternate->Bool1 && winsock->StaticAltOutBufferPos == 0 && winsock->StaticAltOutBuffersInUse == 1);
	winsock->StaticOutBuffersInUse = 0x80;
	Buffer * heap = winsock->Get_New_Out_Buffer(false);
	Check("Get_New_Out_Buffer: from the heap when all are counted", heap->Allocated && heap->InUse
		&& winsock->StaticOutBuffersInUse == 0x80 && winsock->StaticOutBufferPos == 3);
	delete heap;
	for (Buffer & buffer : winsock->StaticOutBuffer) {
		buffer.InUse = true;
	}
	winsock->StaticOutBuffersInUse = 5;
	Check("Get_New_Out_Buffer: none free while fewer are counted", winsock->Get_New_Out_Buffer(false) == nullptr);

	Buffer * in = winsock->Get_New_In_Buffer();
	Check("Get_New_In_Buffer", in == &winsock->StaticInBuffer[0] && in->InUse && !in->Bool1
		&& winsock->StaticInBuffersInUse == 1 && winsock->StaticInBufferPos == 1);
	winsock->StaticInBuffersInUse = 0x80;
	Buffer * inHeap = winsock->Get_New_In_Buffer();
	Check("Get_New_In_Buffer: from the heap", inHeap->Allocated && inHeap->InUse);
	delete inHeap;
	delete winsock;
}

void TestWriteAndRead()
{
	Messaging * const winsock = new Messaging;
	winsock->Socket = 3;
	winsock->AlternateSocket = 4;
	Game::hWnd = &windowStandIn;
	calls.clear();
	unsigned char const data[6] = {1, 0, 0, 0, 0x33, 0x44};
	unsigned char address[12];
	for (int i = 0; i < 12; ++i) {
		address[i] = static_cast<unsigned char>(0xA0 + i);
	}
	winsock->WriteTo(data, 6, address, 12, false, true, 0x1F90);
	Buffer const * sent = winsock->OutBuffers.Count == 1 ? winsock->OutBuffers.Items[0] : nullptr;
	Check("WriteTo: queued", sent == &winsock->StaticOutBuffer[0] && sent->BufferLen == 6
		&& std::memcmp(sent->Buffer, data, 6) == 0 && std::memcmp(sent->Header, address, 12) == 0
		&& sent->SrcPort == 0x1F90 && sent->Bool2 && !sent->IsBroadcast && !sent->Bool1);
	// 0 -> 1 -> rotl(1) + 0x4433.
	Check("WriteTo: its CRC", sent->CRC == 0x4435);
	Check("WriteTo: the window told", calls == std::vector<std::string>{"message window 1027 0 2"});
	calls.clear();
	winsock->WriteTo(data, 4, address, 12, true, false, 7);
	Check("WriteTo: the alternate socket", winsock->AltOutBuffers.Count == 1 && winsock->OutBuffers.Count == 1
		&& winsock->AltOutBuffers.Items[0]->Bool1 && calls == std::vector<std::string>{"message window 1028 0 2"});
	calls.clear();
	winsock->Broadcast(data, 5, false);
	Buffer const * broadcast = winsock->OutBuffers.Items[1];
	// 0 -> 1 -> rotl(1) + 0x33.
	Check("Broadcast", winsock->OutBuffers.Count == 2 && broadcast->IsBroadcast && broadcast->BufferLen == 5
		&& broadcast->CRC == 0x35 && calls == std::vector<std::string>{"message window 1027 0 2"});
	winsock->DiscardOutBuffers();

	// Read: the oldest packet in.
	Buffer * in = winsock->Get_New_In_Buffer();
	std::memcpy(in->Buffer, "hello", 5);
	in->BufferLen = 5;
	std::memcpy(in->Header, "0123456789abcdefXYZ", 16);
	in->SrcPort = 0x1234;
	winsock->InBuffers.AddItem(in);
	Buffer * other = winsock->Get_New_In_Buffer();
	other->BufferLen = 2;
	std::memcpy(other->Buffer, "ok", 2);
	winsock->InBuffers.AddItem(other);
	char got[16] = {};
	char from[20] = {};
	int length = 0;
	int addressLength = 20;
	unsigned short port = 0;
	Check("Read: the oldest", winsock->Read(got, &length, from, &addressLength, &port) == 5 && length == 5
		&& std::memcmp(got, "hello", 5) == 0 && addressLength == 16 && std::memcmp(from, "0123456789abcdef", 16) == 0
		&& from[16] == 0 && port == 0x1234);
	Check("Read: its buffer free", !in->InUse && winsock->StaticInBuffersInUse == 1 && winsock->InBuffers.Count == 1
		&& winsock->InBuffers.Items[0] == other);
	addressLength = 4;
	std::memset(from, 0, sizeof(from));
	Check("Read: the next, the address cut", winsock->Read(got, &length, from, &addressLength, &port) == 2
		&& addressLength == 4 && winsock->InBuffers.Count == 0 && winsock->StaticInBuffersInUse == 0);
	Check("Read: none", winsock->Read(got, &length, from, &addressLength, &port) == 0);
	delete winsock;
}

void TestSockets()
{
	Messaging * const winsock = new Messaging;
	winsock->Socket = 3;
	calls.clear();
	Check("StartListening: one socket", winsock->StartListening() && calls == std::vector<std::string>{"select 3 1023 3"});
	winsock->AlternateSocket = 4;
	selectFailOn = 4;
	calls.clear();
	Platform::WinsockLastError = 0;
	Check("StartListening: the alternate fails", !winsock->StartListening()
		&& calls == std::vector<std::string>{"select 3 1023 3", "select 4 1028 3"});
	selectFailOn = 3;
	calls.clear();
	Check("StartListening: the primary fails", !winsock->StartListening() && calls.size() == 1);
	selectFailOn = -2;

	Platform::Winsock_Reset();
	int const error = 5;
	Platform::Winsock_SetSockOpt(8, 0xFFFF, 0x1007, &error, 4);
	winsock->Clear_Socket_Error(8);
	int value = -1;
	Check("Clear_Socket_Error", Platform::Winsock_Option(8, 0xFFFF, 0x1007, &value) && value == 0
		&& Platform::WinsockOptionLog == 2);
	Platform::Winsock_Reset();
	Check("Set_Socket_Options: the interface's socket", winsock->Set_Socket_Options(-1) == 1
		&& Platform::Winsock_Option(3, 0xFFFF, 0x1002, &value) && value == 0x20000
		&& Platform::Winsock_Option(3, 0xFFFF, 0x1001, &value) && value == 0x20000 && Platform::WinsockOptionLog == 2);
	Check("Set_Socket_Options: another", winsock->Set_Socket_Options(9) == 1
		&& Platform::Winsock_Option(9, 0xFFFF, 0x1001, &value));
	Platform::Winsock_Reset();

	char name[16] = {};
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("Get_Host_Name", winsock->Get_Host_Name(name, 16) && std::strcmp(name, "host") == 0);
#endif
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("Get_Host_Name: too short", !winsock->Get_Host_Name(name, 2) && Platform::WinsockLastError == 10014);
#endif
	Platform::Winsock_Reset();

	winsock->Set_Net_Card(6);
	Check("Set_Net_Card", winsock->NetCard == 6);

	WinsockInterfaceClass plain;
	plain.Slot_11(1, 2);
	plain.Slot_12();
	Check("the stub slots", plain.Slot_13() == 0 && plain.Socket_Message(3) == 0 && !plain.Open_Socket(5)
		&& plain.Slot_16(1, 2, 3, 4) == 1 && plain.Slot_18() == 0 && plain.Slot_19(1) == 0);

	WinsockInterfaceClass::Set_Unknown_B780A0(41);
	Check("Set and Get of 0xB780A0", WinsockInterfaceClass::Get_Unknown_B780A0() == 41
		&& WinsockInterfaceClass::Unknown_B780A0 == 41);
	WinsockInterfaceClass::Set_Unknown_B780A0(0);
	delete winsock;
}

void TestCRC()
{
	WinsockInterfaceClass * const winsock = new WinsockInterfaceClass;
	Buffer * buffer = new Buffer;
	unsigned char const words[11] = {1, 0, 0, 0, 2, 0, 0, 0, 0x33, 0x44, 0x55};
	std::memcpy(buffer->Buffer, words, 11);
	buffer->Buffer[11] = 0x66;
	buffer->BufferLen = 10;
	buffer->CRC = 99;
	winsock->Build_Packet_CRC(buffer);
	// 0 -> 1 -> rotl(1) + 2 = 4 -> rotl(4) + 0x4433 (the part word's two bytes).
	Check("Build_Packet_CRC", buffer->CRC == 0x443B);
	Check("Passes_CRC_Check", winsock->Passes_CRC_Check(buffer));
	buffer->BufferLen = 11;
	Check("Passes_CRC_Check: another length", !winsock->Passes_CRC_Check(buffer));
	winsock->Build_Packet_CRC(buffer);
	// The last part word's three bytes: rotl(4) + 0x554433.
	Check("Build_Packet_CRC: three bytes over", buffer->CRC == 0x55443B && winsock->Passes_CRC_Check(buffer));
	buffer->BufferLen = 641;
	winsock->Build_Packet_CRC(buffer);
	Check("Build_Packet_CRC: too long, 0", buffer->CRC == 0);
	buffer->BufferLen = 0x280;
	Check("Passes_CRC_Check: 640 bytes fail", !winsock->Passes_CRC_Check(buffer));
	buffer->BufferLen = 0;
	winsock->Build_Packet_CRC(buffer);
	Check("Build_Packet_CRC: empty", buffer->CRC == 0 && winsock->Passes_CRC_Check(buffer));
	delete buffer;
	delete winsock;
}

} // namespace

int main()
{
	Record();
	TestConstruction();
	TestBuffers();
	TestWriteAndRead();
	TestSockets();
	TestCRC();
	Unrecord();
	Game::hWnd = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
