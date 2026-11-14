// The network interface's set-up (wave 16b, upper range):
// WinsockInterfaceClass::Init over the platform's WSOCK32 stand-ins
// (WSAStartup and EnumProtocols steered by handlers, MessageBoxA
// recorded). Expected values by hand from the disassembly.
// VERIFIES 0x7B1DE0
#include "game/globals.h"
#include "platform/window.h"
#include "platform/winsock.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

std::vector<std::string> calls;
unsigned short startupVersion = 0;
int startupAnswer = 0;
unsigned short answeredVersion = 0x101;
int enumAnswer = 0;
std::vector<unsigned> frameSizes;
std::vector<int> askedProtocols;
unsigned long askedLength = 0;

// An interface whose two discards record (the base slots also run).
struct Recording : WinsockInterfaceClass
{
	void DiscardInBuffers() override
	{
		calls.push_back("discard in");
		WinsockInterfaceClass::DiscardInBuffers();
	}
	void DiscardOutBuffers() override
	{
		calls.push_back("discard out");
		WinsockInterfaceClass::DiscardOutBuffers();
	}
};

char windowStandIn = 0;

void Install()
{
	Platform::StartupHandler = [](unsigned short version, void * data) {
		calls.push_back("startup");
		startupVersion = version;
		unsigned char * const bytes = static_cast<unsigned char *>(data);
		bytes[0] = static_cast<unsigned char>(answeredVersion);
		bytes[1] = static_cast<unsigned char>(answeredVersion >> 8);
		return startupAnswer;
	};
	Platform::EnumProtocolsHandler = [](int const * protocols, Platform::WinsockProtocolInfo * buffer,
		unsigned long * length) {
		calls.push_back("enum");
		askedProtocols.clear();
		for (int const * p = protocols; *p != 0; ++p) {
			askedProtocols.push_back(*p);
		}
		askedLength = *length;
		if (enumAnswer > 0) {
			for (int i = 0; i < enumAnswer; ++i) {
				buffer[i].MessageSize = frameSizes[static_cast<std::size_t>(i)];
				buffer[i].Name = "protocol";
			}
		}
		return enumAnswer;
	};
	Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) {
		calls.push_back(std::string("box ") + (window == &windowStandIn ? "game " : "other ") + text + " / "
			+ caption + " " + std::to_string(type));
		return 1;
	};
}

void Uninstall()
{
	Platform::StartupHandler = nullptr;
	Platform::EnumProtocolsHandler = nullptr;
	Platform::MessageBoxHandler = nullptr;
}

void TestInit()
{
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &windowStandIn;
	Install();

	// The smallest size above 400 among those not 0 or -1.
	{
		auto net = std::make_unique<Recording>();
		net->Socket = 5;
		net->MaxPacketSize = 7;
		enumAnswer = 4;
		frameSizes = {1000, 0, 0xFFFFFFFFu, 576};
		Check("init: true", net->Init());
		Check("init: the order of the calls", calls == (std::vector<std::string>{"discard in", "discard out",
			"startup", "enum"}));
		Check("init: version 1.1 asked, UDP and IPX enumerated in 0x1000 bytes", startupVersion == 0x101
			&& askedProtocols == (std::vector<int>{17, 1000}) && askedLength == 0x1000);
		Check("init: the smallest frame size", net->MaxPacketSize == 576);
		Check("init: set up, no socket", net->WinsockInitialised && net->Socket == -1);
		calls.clear();
		net->Socket = 9;
		Check("init: once set up, true at once", net->Init() && calls.empty() && net->Socket == 9);
		net->WinsockInitialised = false; // the destructor would close the sockets
	}
	calls.clear();

	// Sizes of 400 and below are not taken: 0x222 stays.
	{
		auto net = std::make_unique<Recording>();
		enumAnswer = 2;
		frameSizes = {400, 1500};
		Check("init, small frame: true", net->Init() && net->MaxPacketSize == 0x222);
		net->WinsockInitialised = false;
	}
	calls.clear();

	// No protocols, or the enumeration failing: 0x222, still set up.
	{
		auto net = std::make_unique<Recording>();
		enumAnswer = 0;
		Check("init, no protocols: 0x222", net->Init() && net->MaxPacketSize == 0x222 && net->WinsockInitialised);
		net->WinsockInitialised = false;
		enumAnswer = -1;
		net->MaxPacketSize = 3;
		Check("init, no enumeration: 0x222", net->Init() && net->MaxPacketSize == 0x222 && net->WinsockInitialised);
		net->WinsockInitialised = false;
	}
	calls.clear();

	// WSAStartup failing, or a version other than 1.1: false, not set up.
	{
		auto net = std::make_unique<Recording>();
		startupAnswer = 10091; // WSASYSNOTREADY
		net->MaxPacketSize = 3;
		Check("init, startup failed: false", !net->Init() && !net->WinsockInitialised && net->MaxPacketSize == 3
			&& calls == (std::vector<std::string>{"discard in", "discard out", "startup"}));
		startupAnswer = 0;
		answeredVersion = 0x0202;
		Check("init, version 2.2: refused (quirk)", !net->Init() && !net->WinsockInitialised && net->MaxPacketSize == 3);
		answeredVersion = 0x0001;
		Check("init, version 1.0: refused", !net->Init() && !net->WinsockInitialised);
		answeredVersion = 0x0101;
	}
	calls.clear();

	// The packet loss warning, once.
	{
		WinsockInterfaceClass::Unknown_B780A0 = 2;
		WinsockInterfaceClass::PacketLossWarned = false;
		auto net = std::make_unique<Recording>();
		enumAnswer = 0;
		Check("init, packet loss: true", net->Init());
		Check("init, packet loss: the box first", !calls.empty()
			&& calls[0] == "box game Warning - Packet Loss Simulation mode enabled / Note 0"
			&& WinsockInterfaceClass::PacketLossWarned);
		net->WinsockInitialised = false;
		calls.clear();
		Check("init, packet loss: not again", net->Init() && calls.size() == 4 && calls[0] == "discard in");
		net->WinsockInitialised = false;
		WinsockInterfaceClass::Unknown_B780A0 = 0;
		WinsockInterfaceClass::PacketLossWarned = false;
	}
	calls.clear();

	Uninstall();
	Game::hWnd = savedWindow;
}

} // namespace

int main()
{
	TestInit();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
