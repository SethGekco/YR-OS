// Game::ShutDown (wave 14a) over the platform's COM and posted-message
// stand-ins, with no main window: the message pump (0x5D4D50) only runs
// while a window exists, so it is not reached. Of the two frees at the end
// the network interface's (Game::FreeNetworkInterface, 0x5DA720, converted
// in wave 15a and pinned in w15a_winsock_test) deletes a recording
// interface; Game::FreeGameData (0x6BE1C0, converted in wave 20a and
// pinned in w20a_freegamedata_test) runs for real on the empty state, its
// run seen when it closes the application mutex (Game::AppMutex), one of
// its last steps. Expected values by hand from the disassembly.
// VERIFIES 0x6BEC60
#include "game/game.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "platform/com.h"
#include "platform/window.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Log;

// A mouse that records being released and deleted.
class Mouse : public WWMouseClass
{
public:
	~Mouse() override { Log += "deleted;"; }
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void ReleaseMouse() override { Log += "released;"; }
};

std::size_t postedAtNetwork = 0;

// A network interface that records being deleted.
struct Interface : WinsockInterfaceClass
{
	~Interface() override
	{
		Log += "network;";
		postedAtNetwork = Platform_PostedMessages().size();
	}
};

ClassID const NoId{0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};

// The application mutex FreeGameData closes: its close logged with the
// length of the posted-message queue then.
int appMutex = 0;
std::size_t postedAtData = 0;

void CloseHandle(void * handle)
{
	if (handle == &appMutex) {
		Log += "data;";
		postedAtData = Platform_PostedMessages().size();
	}
}

void TestShutDown()
{
	Game::hWnd = nullptr;
	Game::ShutdownState = 0;
	Platform_PostedMessages().clear();
	Platform_OleInitialize(nullptr);
	unsigned long registration = 0xFFFFFFFFul;
	Check("setup: registered", Platform_RegisterActiveObject(&Game::Application, NoId, 1, &registration) == 0);
	Game::ActiveObjectRegistration = registration;
	WWMouseClass::Instance = new Mouse;
	void * const shape = ::operator new(64);
	Game::MouseShape = static_cast<SHPStruct *>(shape);
	Game::MouseShapeAllocated = true;
	Log.clear();

	WinsockInterfaceClass::Instance = new Interface;
	Platform::CloseHandleHandler = CloseHandle;
	Game::AppMutex = &appMutex;

	Game::ShutDown();

	Check("state: 1, no window to move it on", Game::ShutdownState == 1);
	auto const & posted = Platform_PostedMessages();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("posted: WM_DESTROY to the (absent) window, then WM_QUIT 0", posted.size() == 2
		&& posted[0].Window == nullptr && posted[0].Id == 2 && posted[0].WParam == 0 && posted[0].LParam == 0
		&& posted[1].Window == nullptr && posted[1].Id == 0x12 && posted[1].WParam == 0);
#endif
	Check("active object revoked, registration -1", !Platform_IsActiveObjectRegistered(registration)
		&& Game::ActiveObjectRegistration == 0xFFFFFFFFul);
	Check("application disconnected", Platform_LastDisconnectedObject() == &Game::Application);
	Check("OLE closed", Platform_OleInitializeCount() == 0);
	Check("mouse released, deleted, then the frees", Log == "released;deleted;network;data;");
	Check("mouse pointer cleared", WWMouseClass::Instance == nullptr);
	Check("mouse shape no longer allocated, pointer kept", !Game::MouseShapeAllocated && Game::MouseShape == shape);
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("the frees after WM_QUIT", postedAtNetwork == 2 && postedAtData == 2);
#endif
	Check("the network interface pointer cleared", WinsockInterfaceClass::Instance == nullptr);
	Check("the mutex cleared", Game::AppMutex == nullptr);

	// Again, with nothing left: no revocation (another registration
	// survives), no mouse, no shape freed (the pointer now names a local),
	// OLE not taken below zero.
	unsigned long other = 0;
#ifdef _WIN32
	// The system's running-object table wants OLE up (ShutDown closed it).
	Platform_OleInitialize(nullptr);
#endif
	Check("again: registered", Platform_RegisterActiveObject(&Game::Application, NoId, 1, &other) == 0);
	SHPStruct local{};
	Game::MouseShape = &local;
	Game::ShutdownState = 0;
	Platform_PostedMessages().clear();
	Log.clear();
	WinsockInterfaceClass::Instance = new Interface;
	Game::AppMutex = &appMutex;
	Game::ShutDown();
	Check("again: the other registration stays", Platform_IsActiveObjectRegistered(other)
		&& Game::ActiveObjectRegistration == 0xFFFFFFFFul);
	Check("again: OLE count stays 0", Platform_OleInitializeCount() == 0);
	Check("again: only the frees", Log == "network;data;" && WWMouseClass::Instance == nullptr);
	Check("again: the shape untouched", Game::MouseShape == &local && !Game::MouseShapeAllocated);
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("again: the two posts", Platform_PostedMessages().size() == 2);
#endif
	Platform_RevokeActiveObject(other, nullptr);

	// Allocated with no shape: only the flag is cleared.
	Game::MouseShape = nullptr;
	Game::MouseShapeAllocated = true;
	Game::ShutDown();
	Check("allocated without a shape: flag cleared", !Game::MouseShapeAllocated && Game::MouseShape == nullptr);
	Platform_PostedMessages().clear();
	Platform::CloseHandleHandler = nullptr;
}

} // namespace

int main()
{
	TestShutDown();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
