#include "game/game.h"

#include "game/globals.h"
#include "platform/datetime.h"
#include "runtime/debuglog.h"
#include "runtime/randomizer.h"
#include "runtime/randomstraw.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"
#include "ui/sessionipb.h"
#include "wol/options.h"

namespace Game {

unsigned FixedSeed = 0; // 0xA8ED98

namespace {

// The new generator of `seed` copied over both generators (the
// constructor builds it on the stack, `rep movsd` copies 0x3F4 bytes).
void Reseed(unsigned seed)
{
	ScenarioClass::Instance->Random = Randomizer(seed); // 0x65C6D0, +0x218
	Randomizer::Global = Randomizer(seed);              // 0x886B88
}

} // namespace

// gamemd 0x52FC20 Game::InitRandom()
void InitRandom()
{
	Debug::Log("Init random number\n"); // 0x4068E0, 0x826600
	if (SessionClass::Instance.LoadGame == 0 // 0xA8B8B8
		&& (Unsorted::RecordingFlag & 2) == 0 // 0xA8D5F8
		&& SessionIpb::Get_Mode() == 0) {    // 0x53E720
		unsigned seed = static_cast<unsigned>(Unsorted::Seed); // 0xA8ED94
		int const mode = SessionClass::Instance.GameMode; // 0xA8B238
		if (mode == static_cast<int>(GameMode::Campaign) || mode == static_cast<int>(GameMode::Skirmish)) {
			Platform::SystemTime now;
			Platform::Get_System_Time(&now); // GetSystemTime, 0x7E10D4
			RandomStraw & straw = RandomStraw::CryptRandom; // 0xA8E7B0
			straw.Seed_Byte(static_cast<char>(now.Milliseconds)); // 0x661850 (the word pushed, its low byte taken)
			straw.Seed_Bit(now.Second);
			straw.Seed_Bit(now.Second >> 1);
			straw.Seed_Bit(now.Second >> 2);
			straw.Seed_Bit(now.Second >> 3);
			straw.Seed_Bit(now.Second >> 4);
			straw.Seed_Bit(now.Minute);
			straw.Seed_Bit(now.Minute >> 1);
			straw.Seed_Bit(now.Minute >> 2);
			straw.Seed_Bit(now.Minute >> 3);
			straw.Seed_Bit(now.Minute >> 4);
			straw.Seed_Bit(now.Hour);
			straw.Seed_Bit(now.Day);
			straw.Seed_Bit(now.DayOfWeek);
			straw.Seed_Bit(now.Month);
			straw.Seed_Bit(now.Year);
			seed = FixedSeed; // 0xA8ED98
			if (seed == 0) {
				// Quirk kept: the straw's four bytes land in the seed and
				// are overwritten at once by the tick count.
				straw.Get(&Unsorted::Seed, 4); // 0x661C10
				seed = Platform::Get_Tick_Count(); // GetTickCount, 0x7E1138
			}
		}
		Unsorted::Seed = static_cast<int>(seed);
		Debug::Log("Seed is %08x\n", Unsorted::Seed); // 0x8265F0
		Reseed(static_cast<unsigned>(Unsorted::Seed));
		return;
	}
	Reseed(static_cast<unsigned>(Unsorted::Seed));
	Debug::Log("Seed is %08x\n", Unsorted::Seed); // 0x8265F0
}

} // namespace Game
