// VERIFIES 0x697AD0
// VERIFIES 0x63F6B0
//
// SessionClass::One_Time (wave 22u, fork B2): the scenario descriptions
// read (no files here: the list stays empty), then UniqueID made from the
// millisecond clock, the free disk space and the PATH variable's
// characters, stepped in by Game::Add_CRC (rotate left one bit, add).
// The clock cannot be fixed, so the steps are undone (subtract, rotate
// right) from the answer and the clock value found must lie between the
// clock read before and after the call. The disk space is the handler's
// 5 MB free (5,120 KB); PATH is set to "A\xE9z" (0xE9 sign-extended)
// and then unset. PowerClass's constructor: the stores of 0x63F6B0 by hand
// (redraw clear, both timers started now with no time left, the counts and
// runs cleared, PowerOutput and PowerDrain -1); the one map object (built
// through the layers) shows them before anything else runs.
#include "map/mouseclass.h"
#include "platform/disk.h"
#include "platform/findfile.h"
#include "platform/time.h"
#include "power/powerclass.h"
#include "runtime/systemtimer.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Add_CRC undone: crc was rotl(before, 1) + value.
unsigned Undo(unsigned crc, int value)
{
	unsigned const rotated = crc - static_cast<unsigned>(value);
	return (rotated >> 1) | (rotated << 31);
}

unsigned Clock_Of(unsigned id, std::string const & path, bool hasPath)
{
	if (hasPath) {
		for (std::size_t i = path.size(); i-- > 0;) {
			id = Undo(id, static_cast<signed char>(path[i]));
		}
	}
	return Undo(id, 5120);
}

void TestOneTime()
{
	Platform::FindFirstHandler = [](char const *, Platform::FindData *) { return Platform::Find_Invalid(); };
	Platform::DiskFreeSpaceExHandler = [](char const *, unsigned long long * available, unsigned long long * total,
										   unsigned long long * totalFree) {
		*available = 5ull * 1024 * 1024;
		*total = 100ull * 1024 * 1024;
		*totalFree = *available;
		return true;
	};
	SessionClass & session = SessionClass::Instance;

	std::string const path = "A\xE9z";
	::setenv("PATH", path.c_str(), 1);
	unsigned const before = Platform_TimeGetTime();
	session.One_Time();
	unsigned const after = Platform_TimeGetTime();
	unsigned const clock = Clock_Of(static_cast<unsigned>(session.UniqueID), path, true);
	Check("one time: the clock, the disk and PATH stepped in", clock - before <= after - before);
	Check("one time: no scenarios", session.MultiMission.Count == 0);

	::unsetenv("PATH");
	unsigned const before2 = Platform_TimeGetTime();
	session.One_Time();
	unsigned const after2 = Platform_TimeGetTime();
	unsigned const clock2 = Clock_Of(static_cast<unsigned>(session.UniqueID), "", false);
	Check("one time: without PATH, the clock and the disk", clock2 - before2 <= after2 - before2);

	session.MultiMission.Clear();
	Platform::FindFirstHandler = nullptr;
	Platform::DiskFreeSpaceExHandler = nullptr;
}

bool Fresh(PowerClass const & power, unsigned before, unsigned after)
{
	auto const started = [before, after](CDTimerClass const & timer) {
		unsigned const start = static_cast<unsigned>(timer.StartTime);
		return start - before <= after - before && timer.TimeLeft == 0;
	};
	return !power.PowerNeedRedraw && started(power.unknown_timer_1510) && power.unknown_151C == 0
		&& started(power.unknown_timer_1520) && power.unknown_152C == 0 && power.unknown_1530 == 0
		&& power.unknown_1534 == 0 && !power.unknown_bool_1538 && power.PowerOutput == -1 && power.PowerDrain == -1;
}

} // namespace

int main()
{
	// The map object, as the layers built it (its timers started before
	// main: only the stores are checked).
	PowerClass const & map = PowerClass::Instance;
	Check("power: the map object", map.PowerOutput == -1 && map.PowerDrain == -1 && !map.PowerNeedRedraw
		&& map.unknown_timer_1510.TimeLeft == 0 && map.unknown_timer_1520.TimeLeft == 0
		&& map.unknown_timer_1510.StartTime != -1 && map.unknown_timer_1520.StartTime != -1);
	unsigned const before = SystemTimer::GetTime();
	std::unique_ptr<PowerClass> power(new PowerClass);
	unsigned const after = SystemTimer::GetTime();
	Check("power: a new layer", Fresh(*power, before, after));
	power.reset();

	::mkdir("w22u_b2_session_test.d", 0755);
	if (::chdir("w22u_b2_session_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	TestOneTime();
	if (::chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
	}
	if (failures == 0) {
		std::printf("w22u_b2_session: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
