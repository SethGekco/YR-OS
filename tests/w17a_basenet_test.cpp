// Two small foundation functions (wave 17a): BaseClass's constructor and
// Game::Network::Init. Expected values by hand from the disassembly. The
// network manager runs on a stand-in for the Windows sockets interface
// that answers every socket call (as tests/w16m_ipx_test.cpp does). The
// global channel's translation that Network::Init turns off for a -DESTNET
// address is already off on a channel Init has just made (unknown_C4 0),
// so that call shows nothing here: only that the address is read and the
// answer is right.
// VERIFIES 0x42E6F0
// VERIFIES 0x5DA6C0
#include "base/baseclass.h"
#include "game/game.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestBase()
{
	// A block full of 0xCD first, so each field is seen to be set.
	alignas(BaseClass) unsigned char block[sizeof(BaseClass)];
	std::memset(block, 0xCD, sizeof block);
	BaseClass * const base = new (block) BaseClass();
	Check("base: the node list empty, growing by ten", base->BaseNodes.Count == 0
		&& base->BaseNodes.CapacityIncrement == 10 && base->BaseNodes.Capacity == 0 && base->BaseNodes.Items == nullptr
		&& !base->BaseNodes.IsAllocated);
	Check("base: the two cell lists empty, growing by ten", base->Cells_24.Count == 0
		&& base->Cells_24.CapacityIncrement == 10 && base->Cells_24.Items == nullptr && base->Cells_38.Count == 0
		&& base->Cells_38.CapacityIncrement == 10 && base->Cells_38.Items == nullptr);
	Check("base: no percent built, no centre, no area, no owner", base->PercentBuilt == 0 && base->Center.X == 0
		&& base->Center.Y == 0 && base->BaseAreaX == 0 && base->BaseAreaY == 0 && base->BaseAreaWidth == 0
		&& base->BaseAreaHeight == 0 && base->Owner == nullptr);
	base->~BaseClass();
}

// The Windows sockets interface, its sockets set up: every call answers
// at once.
struct Ready : WinsockInterfaceClass
{
	Ready()
	{
		WinsockInitialised = true;
	}

	~Ready() override
	{
		WinsockInitialised = false; // no StopListening / WSACleanup on the way out
	}

	void StopListening() override
	{
	}

	bool Open_Socket(unsigned short) override
	{
		++Opens;
		return true;
	}

	bool StartListening() override
	{
		return true;
	}

	void Close_Sockets() override
	{
	}

	int Opens = 0;
};

void TestNetworkInit()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	WinsockInterfaceClass * const old = WinsockInterfaceClass::Instance;
	Ready * const winsock = new Ready;
	WinsockInterfaceClass::Instance = winsock;

	// A LAN game without IPX: the manager's Init fails, false.
	session.GameMode = 3;
	session.HasDestNet = 0;
	manager.IPXStatus = 0;
	Check("network: no IPX, false", !Game::Network::Init() && manager.GlobalChannel == nullptr);

	// A LAN game with IPX: true, the socket opened.
	manager.IPXStatus = 1;
	Check("network: a LAN game, true", Game::Network::Init() && winsock->Opens == 1 && manager.GlobalChannel != nullptr);

	// With a -DESTNET address: the network number read, still true; the
	// translation stays off.
	unsigned char const network[4] = {1, 2, 3, 4};
	unsigned char const node[6] = {5, 6, 7, 8, 9, 10};
	session.DestNet.Set(network, node, 0);
	session.HasDestNet = 1;
	Check("network: -DESTNET, true", Game::Network::Init() && winsock->Opens == 2
		&& manager.GlobalChannel != nullptr && manager.GlobalChannel->unknown_C4 == 0);

	// An Internet game: no socket opened, the address not used, true.
	session.GameMode = 4;
	Check("network: an Internet game, true", Game::Network::Init() && winsock->Opens == 2);

	// No sockets interface: the manager's Init fails, false.
	WinsockInterfaceClass::Instance = nullptr;
	session.GameMode = 3;
	Check("network: no sockets interface, false", !Game::Network::Init());

	session.GameMode = 0;
	session.HasDestNet = 0;
	WinsockInterfaceClass::Instance = old;
	delete winsock;
}

} // namespace

int main()
{
	TestBase();
	TestNetworkInit();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_basenet: all passed\n");
	return 0;
}
