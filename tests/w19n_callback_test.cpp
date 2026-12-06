// The game's idle work (wave 19a, network pass): Game::CallBack services
// the sound first, every time (the audio service, Audio::Service 0x406F70,
// real since wave 19b: with a stand-in device it reads the sound clock
// once, which counts here, and finds no time passed), asks the first in-game movie whether it waits (none, a null entry,
// a movie), services the global channel in a LAN or internet game
// (Game::Service_Global_Channel 0x48D1E0, real since wave 19a: seen here by
// the port probes' countdown it makes; tests/w19n_globalchannel_test.cpp
// covers it) and, in an internet game, lets the online objects
// pump their messages once a second (held, chat held, a new second);
// CallBack_False answers false after the same work. The modem part
// services the null-modem manager (a modem game, or ModemFlags bit 0 in a
// GameMode 1 game for CallBack and in any mode for Service_Modem_Progress):
// a connected manager with a stand-in serial device takes the device's
// bytes into its buffer. Its progress messages are read only while the
// scenario's byte +0x3598 is set (declared in wave 20a; 0 here: not
// exercised).
// Expected values by hand from the disassembly.
// VERIFIES 0x48D080
// VERIFIES 0x48D1D0
// VERIFIES 0x48CFD0
#include "game/game.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemconnclass.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "platform/comm.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "w19n_fakechat.h"
#include "audio/audiocontroller.h"
#include "game/globals.h"

#include <cstdio>
#include <cstring>
#include <ctime>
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

int AudioCalls = 0;

// The sound clock: each reading counted, always the time of the last
// service, so nothing is due.
unsigned long long CountedClock()
{
	++AudioCalls;
	return Audio::LastService;
}

// Whether the global channel was serviced since the last call: its first
// run makes the port probes' countdown.
bool Global_Serviced()
{
	bool const serviced = Game::PortProbeTimerMade;
	Game::PortProbeTimerMade = false;
	return serviced;
}

struct Movie : MovieHandle
{
	bool AdvanceFrame() override { return false; }
	bool Waiting() override
	{
		++Asked;
		return true;
	}
	void Pause(int) override {}
	void Stop() override {}
	bool FramesLeft() override { return false; }
	void SetPosition(int, int) override {}
	void SeekToFrame(int) override {}
	void InitSubtitles(SubtitleCallback) override {}
	int Timing() override { return 0; }
	void Blit() override {}
	int Asked = 0;
};

// The chat object counts its pumps (tests/w19n_fakechat.h).
using Chat = W19nFakeChat;

struct NetUtil : WOL::INetUtil
{
	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL RequestGameresSend(char const *, int, unsigned char *, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestLadderSearch(char const *, int, char const *, unsigned long, int, int, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestLadderList(char const *, int, char const *, unsigned long, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestPing(char const *, int, int *) override { return 0; }
	long OPENYR_SYSTEM_CALL PumpMessages() override
	{
		++Pumps;
		return 0;
	}
	int Pumps = 0;
};

void TestPlain()
{
	SessionClass::Instance.GameMode = 0;
	AudioCalls = 0;
	Game::PortProbeTimerMade = false;
	Game::CallBack();
	Check("campaign: the sound serviced once, nothing else", AudioCalls == 1 && !Global_Serviced());

	// The first movie of the list asked, a null one passed over.
	Movie movie;
	MovieHandle * entries[2] = {nullptr, &movie};
	Game::InGameMovies.Items = entries;
	Game::InGameMovies.Count = 2;
	Game::CallBack();
	Check("a null first movie is not asked", movie.Asked == 0);
	entries[0] = &movie;
	Game::CallBack();
	Check("the first movie asked once", movie.Asked == 1);
	Game::InGameMovies.Count = 0;
	Game::CallBack();
	Check("an empty list asks nobody", movie.Asked == 1);
	Game::InGameMovies.Items = nullptr;

	AudioCalls = 0;
	Check("CallBack_False: false", !Game::CallBack_False());
	Check("CallBack_False: the work done once", AudioCalls == 1);
}

void TestNetwork()
{
	SessionClass & session = SessionClass::Instance;
	for (int mode : {3, 4}) {
		session.GameMode = mode;
		WOL::PumpHeld = true; // the internet part held
		Game::PortProbeTimerMade = false;
		AudioCalls = 0;
		Game::CallBack();
		Check("LAN and internet: the global channel serviced", Global_Serviced() && AudioCalls == 1);
	}
	session.GameMode = 2;
	Game::CallBack();
	Check("modem: no global channel", !Global_Serviced());

	// The online objects pumped when the second changed.
	Chat chat;
	NetUtil util;
	WOL::Chat = &chat;
	WOL::NetUtil = &util;
	session.GameMode = 4;
	WOL::PumpHeld = true;
	WOL::LastPumpTime = -5;
	Game::CallBack();
	Check("held: nothing pumped, the time kept", chat.Pumps == 0 && util.Pumps == 0 && WOL::LastPumpTime == -5);

	WOL::PumpHeld = false;
	int const before = static_cast<int>(std::time(nullptr));
	Game::CallBack();
	int const after = static_cast<int>(std::time(nullptr));
	Check("a new second: both pumped", chat.Pumps == 1 && util.Pumps == 1);
	Check("the time noted", WOL::LastPumpTime >= before && WOL::LastPumpTime <= after);

	WOL::ChatHeld = 1;
	WOL::LastPumpTime = -5;
	Game::CallBack();
	Check("chat held: only the utility pumped", chat.Pumps == 1 && util.Pumps == 2);
	WOL::ChatHeld = 0;

	WOL::Chat = nullptr;
	WOL::LastPumpTime = -5;
	Game::CallBack();
	Check("no chat object: the utility pumped", util.Pumps == 3);

	// Not an internet game: no pumping.
	session.GameMode = 3;
	WOL::Chat = &chat;
	WOL::LastPumpTime = -5;
	Game::CallBack();
	Check("LAN: nothing pumped", chat.Pumps == 1 && util.Pumps == 3 && WOL::LastPumpTime == -5);

	WOL::Chat = nullptr;
	WOL::NetUtil = nullptr;
	WOL::LastPumpTime = 0;
	session.GameMode = 0;
}

} // namespace

namespace {

// The stand-in serial device: reads hand out Incoming (nothing pending
// once it is taken).
class Device : public Platform::CommDevice
{
public:
	bool Reset_Event(int) override { return true; }
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
		*errors = 0;
		status->Flags = 0;
		status->InQueue = static_cast<unsigned>(Incoming.size());
		status->OutQueue = 0;
		return true;
	}
	bool Read(int, void * buffer, unsigned count, unsigned * read, Platform::CommOverlapped *) override
	{
		++Reads;
		if (Incoming.empty()) {
			*read = 0;
			return false; // Last_Error 0: not pending
		}
		unsigned const n = count < Incoming.size() ? count : static_cast<unsigned>(Incoming.size());
		std::memcpy(buffer, Incoming.data(), n);
		Incoming.erase(0, n);
		*read = n;
		return true;
	}
	unsigned Last_Error() override { return 0; }
	std::string Incoming;
	int Reads = 0;
};

Device * device = nullptr;

// The bytes the manager took in the last call (two offered each time).
unsigned Taken()
{
	NullModemClass & modem = NullModemClass::Instance;
	unsigned const taken = modem.SerialBufferUsed;
	modem.SerialBufferUsed = 0;
	device->Incoming = "ab";
	return taken;
}

void TestModem()
{
	SessionClass & session = SessionClass::Instance;
	Device standIn;
	device = &standIn;
	standIn.Incoming = "ab";
	Platform::Comm = &standIn;
	WinModemClass * const port = new WinModemClass;
	WinModemClass::Instance = port;
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	NullModemConnClass * const connection = new NullModemConnClass(4, 4, 40, 0x1234);
	connection->Init(0);
	modem.Connection = connection;
	modem.Connected = 1;
	modem.MaxPacketLen = 40;
	modem.SerialBufferSize = 0x100;
	modem.SerialBuffer = static_cast<char *>(::operator new(0x100));
	std::memset(modem.SerialBuffer, 0, 0x100);
	modem.SerialBufferUsed = 0;

	session.ModemFlags = 0;
	session.GameMode = 0;
	Game::Service_Modem_Progress();
	Check("progress: not a modem game", Taken() == 0);
	session.GameMode = 2;
	Game::Service_Modem_Progress();
	Check("progress: a modem game serviced", Taken() == 2);
	session.GameMode = 0;
	session.ModemFlags = 1;
	Game::Service_Modem_Progress();
	Check("progress: ModemFlags bit 0, any mode", Taken() == 2);
	session.ModemFlags = 2;
	Game::Service_Modem_Progress();
	Check("progress: another bit", Taken() == 0);

	// CallBack: GameMode 1 with the bit, GameMode 2 always.
	AudioCalls = 0;
	session.GameMode = 1;
	session.ModemFlags = 0;
	Game::CallBack();
	Check("callback: GameMode 1 without the bit", Taken() == 0 && AudioCalls == 1);
	session.ModemFlags = 1;
	Game::CallBack();
	Check("callback: GameMode 1 with the bit", Taken() == 2);
	session.ModemFlags = 0;
	session.GameMode = 2;
	Game::CallBack();
	Check("callback: GameMode 2", Taken() == 2);
	session.GameMode = 0;
	Game::CallBack();
	Check("callback: GameMode 0", Taken() == 0);

	modem.Connection = nullptr;
	modem.Connected = 0;
	::operator delete(modem.SerialBuffer);
	modem.SerialBuffer = nullptr;
	modem.SerialBufferSize = 0;
	delete connection;
	WinModemClass::Instance = nullptr;
	delete port;
	Platform::Comm = &Platform::Default_Comm();
	device = nullptr;
}

} // namespace

int main()
{
	// A stand-in device (only its presence is asked) and the counting clock.
	AudioDeviceTag * const savedDevice = Audio::Device;
	auto const savedClock = Game::AudioGetTimeCallback;
	alignas(8) static unsigned char deviceBytes[8];
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(deviceBytes);
	Game::AudioGetTimeCallback = CountedClock;
	// The modem part reads the scenario's byte +0x3598 (0: no progress
	// messages read).
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	TestPlain();
	TestNetwork();
	TestModem();
	Check("the sound service not left busy", Audio::ServiceBusy == 0);
	ScenarioClass::Instance = savedScenario;
	Game::AudioGetTimeCallback = savedClock;
	Audio::Device = savedDevice;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
