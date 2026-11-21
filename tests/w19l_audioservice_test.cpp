// The sound system's service, Audio::Service (wave 19b): nothing without a
// device or while it runs already; otherwise the sound clock is read and,
// when more than 33 ticks passed since the last service (the 64-bit
// difference), the events' service (AudioEventTag::ServiceAll, real: no
// events here, so a round is all it leaves; the mouse's note says how many
// rounds ran before it), the tracked sounds, the announcer, the music (all
// three real and idle here: nothing tracked, no announcer stream, no
// scores) and the active mouse (WWMouseClass::UpdateActive 0x7B84D0, real
// since wave 20a: its surface notes the mouse's slot-26 question) run and the
// reading becomes the last service. The clock is noted only outside the
// events' service, whose shared level reads it as well. Expected values by
// hand from the disassembly.
// VERIFIES 0x406F70
#include "audio/audiocontroller.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

unsigned long long Now = 0;
std::string seen;
unsigned roundBefore = 0;

unsigned long long Clock()
{
	if (AudioEventTag::Servicing == 0) {
		seen += "clock ";
	}
	return Now;
}

// The active mouse's surface: WWMouseClass::Update asks its slot 26 once a
// call, which is where the mouse's service is noted.
struct MouseSurface : Surface
{
	MouseSurface() : Surface(8, 8) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool vt_entry_68(unsigned, unsigned) override;
};

// Audio::Service with the events' round noted first.
void Service()
{
	roundBefore = AudioEventTag::ServiceRound;
	Audio::Service();
}

bool MouseSurface::vt_entry_68(unsigned, unsigned)
{
	seen += Audio::ServiceBusy == 1 ? "mouse(busy" : "mouse(";
	seen += ", events " + std::to_string(AudioEventTag::ServiceRound - roundBefore) + ") ";
	return false;
}

} // namespace

int main()
{
	static MouseSurface mouseSurface;
	static WWMouseClass mouse;
	mouse.DrawSurface = &mouseSurface; // +0x24
	WWMouseClass::ActiveMouse = &mouse; // 0xB78164
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventTag::List.InitHead();
	auto const savedClock = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = Clock;
	alignas(8) static unsigned char deviceBytes[8];
	AudioDeviceTag * const standIn = reinterpret_cast<AudioDeviceTag *>(deviceBytes);

	// No device: the clock is not even read.
	Audio::Device = nullptr;
	Audio::LastService = 0;
	Now = 100;
	seen.clear();
	Service();
	Check("no device: nothing", seen.empty() && Audio::LastService == 0);

	// Busy: nothing, and still busy.
	Audio::Device = standIn;
	Audio::ServiceBusy = 1;
	Service();
	Check("busy: nothing", seen.empty() && Audio::ServiceBusy == 1);
	Audio::ServiceBusy = 0;

	// 33 ticks since the last service: the clock read, nothing due.
	Audio::LastService = 1000;
	Now = 1033;
	Service();
	Check("33 ticks: only the clock", seen == "clock " && Audio::LastService == 1000 && Audio::ServiceBusy == 0);

	// 34: the events (one round), then the mouse (busy meanwhile), the
	// reading kept.
	seen.clear();
	Now = 1034;
	Service();
	Check("34 ticks: serviced", seen == "clock mouse(busy, events 1) " && Audio::LastService == 1034
		&& Audio::ServiceBusy == 0);

	// The difference in 64 bits: across the low word's wrap 16 ticks are
	// not due; a clock gone back (the difference's high word set) is.
	seen.clear();
	Audio::LastService = 0x1FFFFFFF0ull;
	Now = 0x200000000ull;
	Service();
	Check("wrap: 16 ticks not due", seen == "clock " && Audio::LastService == 0x1FFFFFFF0ull);
	seen.clear();
	Now = 0x1FFFFFFEFull;
	Service();
	Check("clock gone back: due", seen == "clock mouse(busy, events 1) " && Audio::LastService == 0x1FFFFFFEFull);
	// A whole 2^32 ticks with the same low word: due.
	seen.clear();
	Now = 0x2FFFFFFEFull;
	Service();
	Check("2^32 ticks: due", seen == "clock mouse(busy, events 1) " && Audio::LastService == 0x2FFFFFFEFull);

	Audio::Device = nullptr;
	Audio::LastService = 0;
	WWMouseClass::ActiveMouse = nullptr;
	AudioController::SystemStarted = savedStarted;
	Game::AudioGetTimeCallback = savedClock;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
