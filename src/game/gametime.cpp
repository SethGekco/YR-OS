#include "game/gametime.h"

#include "runtime/pending.h"
#include "runtime/systemtimer.h"

namespace Game {

unsigned GameStartTime = 0;
unsigned GameStartTimeHigh = 0;
unsigned GameDuration = 0;
bool GameRunning = false;
bool StatisticsSent = false;

// gamemd 0x6C87F0 Game::RegisterGameStartTime()
void RegisterGameStartTime()
{
	GameStartTime = SystemTimer::GetTime();
	// The original copies an uninitialized stack word into the next
	// global; nothing reads it, so it is left as it is here.
	GameRunning = true;
}

// gamemd 0x6C8820 Game::RegisterGameEndTime()
void RegisterGameEndTime()
{
	unsigned const now = SystemTimer::GetTime();
	GameRunning = false;
	GameDuration = now - GameStartTime;
}

// pending 0x6C6F50 Game::SendStatisticsPacket()
void SendStatisticsPacket(bool flag)
{
	Pending::Call<void>(0x6C6F50, flag);
}

} // namespace Game
