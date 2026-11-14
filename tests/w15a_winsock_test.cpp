// The network interface's take-down (wave 15a): WinsockInterfaceClass's
// destructor and the slots it reaches, the buffer queues' discards, and
// Game::FreeNetworkInterface, over the platform's WSOCK32 stand-ins.
// VERIFIES 0x5DA720
// VERIFIES 0x7B2780
// VERIFIES 0x7B1B80
// VERIFIES 0x7B1CA0
// VERIFIES 0x7B1D10
// VERIFIES 0x7B1C50
//
// Expected values by hand from the disassembly.
#include "game/game.h"
#include "game/globals.h"
#include "platform/winsock.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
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

std::vector<std::string> calls;

void Record()
{
	Platform::CloseSocketHandler = [](int socket) {
		calls.push_back("close " + std::to_string(socket));
		return 0;
	};
	Platform::AsyncSelectHandler = [](int socket, void * window, unsigned message, long events) {
		calls.push_back("select " + std::to_string(socket) + (window == Game::hWnd ? " window " : " other ")
			+ std::to_string(message) + " " + std::to_string(events));
		return 0;
	};
	Platform::CleanupHandler = []() {
		calls.push_back("cleanup");
		return 0;
	};
}

char windowStandIn = 0;

// An interface whose own slots record; the destructor's calls are the base
// class's all the same.
struct Derived : WinsockInterfaceClass
{
	~Derived() override { calls.push_back("derived deleted"); }
	void StopListening() override { calls.push_back("derived stop"); }
	void Close_Sockets() override { calls.push_back("derived close"); }
};

void TestDestructor()
{
	Game::hWnd = &windowStandIn;
	calls.clear();
	WinsockInterfaceClass * const object = new Derived;
	object->WinsockInitialised = true;
	object->Socket = 5;
	object->AlternateSocket = 6;
	delete object;
	Check("destructor: the class's own stop, close and the clean-up, in order", calls == std::vector<std::string>{
		"derived deleted", "select 5 window 0 0", "select 6 window 0 0", "close 5", "close 6", "cleanup"});

	// Not set up: nothing.
	calls.clear();
	WinsockInterfaceClass * const idle = new WinsockInterfaceClass;
	idle->Socket = 5;
	delete idle;
	Check("destructor: not set up, no socket call", calls.empty());

	// The queues' storage is let go with the object (their own heap
	// storage; the buffers themselves are not freed here).
	WinsockInterfaceClass * const queued = new WinsockInterfaceClass;
	queued->InBuffers.AddItem(&queued->StaticInBuffer[0]);
	queued->OutBuffers.AddItem(&queued->StaticOutBuffer[0]);
	queued->AltOutBuffers.AddItem(&queued->StaticAltOutBuffer[0]);
	Check("destructor: the queues' storage their own", queued->InBuffers.IsAllocated && queued->OutBuffers.IsAllocated
		&& queued->AltOutBuffers.IsAllocated);
	delete queued;
	Game::hWnd = nullptr;
}

void TestSockets()
{
	WinsockInterfaceClass * const object = new WinsockInterfaceClass;
	calls.clear();
	object->Socket = -1;
	object->AlternateSocket = 7;
	object->Close_Sockets();
	Check("close: only the open one", calls == std::vector<std::string>{"close 7"} && object->Socket == -1
		&& object->AlternateSocket == -1);
	calls.clear();
	object->Close_Sockets();
	Check("close: none open, nothing", calls.empty());

	// StopListening needs the game's window.
	object->Socket = 8;
	object->AlternateSocket = 9;
	Game::hWnd = nullptr;
	object->StopListening();
	Check("stop: no window, nothing", calls.empty());
	Game::hWnd = &windowStandIn;
	object->Socket = -1;
	object->StopListening();
	Check("stop: only the open one, to the window, message 0, no events",
		calls == std::vector<std::string>{"select 9 window 0 0"});
	Game::hWnd = nullptr;
	delete object;
}

void TestDiscards()
{
	WinsockInterfaceClass * const object = new WinsockInterfaceClass;
	using Buffer = WinsockInterfaceClass::WinsockBufferType;
	Buffer * const ownA = &object->StaticInBuffer[0];
	Buffer * const ownB = &object->StaticInBuffer[3];
	ownA->InUse = true;
	ownB->InUse = true;
	Buffer * const heap = new Buffer;
	heap->Allocated = true;
	object->InBuffers.AddItem(ownA);
	object->InBuffers.AddItem(heap);
	object->InBuffers.AddItem(ownB);
	object->StaticInBuffersInUse = 5;
	object->StaticInBufferPos = 4;
	object->DiscardInBuffers();
	Check("discard in: the queue emptied", object->InBuffers.Count == 0);
	Check("discard in: the class's own no longer in use", !ownA->InUse && !ownB->InUse);
	Check("discard in: counted none in use, the next is the first", object->StaticInBuffersInUse == 0
		&& object->StaticInBufferPos == 0);

	Buffer * const out = &object->StaticOutBuffer[1];
	Buffer * const alt = &object->StaticAltOutBuffer[2];
	out->InUse = true;
	alt->InUse = true;
	Buffer * const altHeap = new Buffer;
	altHeap->Allocated = true;
	object->OutBuffers.AddItem(out);
	object->AltOutBuffers.AddItem(altHeap);
	object->AltOutBuffers.AddItem(alt);
	object->StaticOutBuffersInUse = 1;
	object->StaticOutBufferPos = 2;
	object->StaticAltOutBuffersInUse = 3;
	object->StaticAltOutBufferPos = 4;
	object->StaticInBufferPos = 6;
	object->DiscardOutBuffers();
	Check("discard out: both queues emptied", object->OutBuffers.Count == 0 && object->AltOutBuffers.Count == 0);
	Check("discard out: the class's own no longer in use", !out->InUse && !alt->InUse);
	Check("discard out: the counts and positions back to 0", object->StaticOutBuffersInUse == 0
		&& object->StaticOutBufferPos == 0 && object->StaticAltOutBuffersInUse == 0 && object->StaticAltOutBufferPos == 0);
	Check("discard out: the in queue's position untouched", object->StaticInBufferPos == 6);
	delete object;
}

int deletions = 0;

struct Counted : WinsockInterfaceClass
{
	~Counted() override { ++deletions; }
};

void TestFreeNetworkInterface()
{
	Game::NetworkText[0] = u'a';
	Game::NetworkText[1] = u'b';
	WinsockInterfaceClass::Instance = new Counted;
	Game::FreeNetworkInterface();
	Check("free: the interface deleted, the pointer cleared", deletions == 1 && WinsockInterfaceClass::Instance == nullptr);
	Check("free: the text's first character cleared", Game::NetworkText[0] == 0 && Game::NetworkText[1] == u'b');
	Game::NetworkText[0] = u'c';
	Game::FreeNetworkInterface();
	Check("free: no interface, the text all the same", deletions == 1 && Game::NetworkText[0] == 0);
	Game::NetworkText[1] = 0;
}

} // namespace

int main()
{
	Record();
	TestDestructor();
	TestSockets();
	TestDiscards();
	TestFreeNetworkInterface();
	Platform::CloseSocketHandler = nullptr;
	Platform::AsyncSelectHandler = nullptr;
	Platform::CleanupHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
