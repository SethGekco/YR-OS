#pragma once
// Wave 19b (upper range): for tests that reach Game::SendStatisticsPacket
// (0x6C6F50), converted in wave 19b (it was a seam the tests answered).
//
// The function sends the game's results to the online service through
// WOL::NetUtil (RequestGameresSend) when there is one, and keeps them in
// Game::KeptResultsQueue. W19uResults::Scope puts a NetUtil object in
// place for its length whose RequestGameresSend calls `sent` (a test logs
// "statistics" there, where its handler used to), has no performance
// counter for its length (QueryPerformanceFrequency fails), so that the
// processor's speed (CPU::Speed 0x5CAFC0, converted in wave 20a; asked for
// the sending player when there is a human house) is 0 at once, and
// empties the queue and puts the earlier NetUtil and counter back when it
// ends. Sends() counts the sends.

#include "game/gametime.h"
#include "platform/perfcounter.h"
#include "runtime/pending.h"
#include "session/wol.h"

#include <functional>
#include <new>
#include <utility>

namespace W19uResults {

class Scope : public WOL::INetUtil
{
public:
	explicit Scope(std::function<void()> sent = {})
		: Sent(std::move(sent)), Earlier(WOL::NetUtil), EarlierFrequency(Platform::QueryPerformanceFrequencyHandler)
	{
		WOL::NetUtil = this;
		Platform::QueryPerformanceFrequencyHandler = [](long long * frequency) {
			*frequency = 0;
			return false;
		};
	}

	~Scope()
	{
		WOL::NetUtil = Earlier;
		Platform::QueryPerformanceFrequencyHandler = EarlierFrequency;
		::operator delete(Game::KeptResultsQueue.Items);
		Game::KeptResultsQueue = Game::KeptResultsList{};
	}

	Scope(Scope const &) = delete;
	Scope & operator=(Scope const &) = delete;

	int Sends() const { return Count; }

	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL RequestGameresSend(char const *, int, unsigned char *, int length) override
	{
		++Count;
		LastLength = length;
		if (Sent) {
			Sent();
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestLadderSearch(char const *, int, char const *, unsigned long, int, int, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestLadderList(char const *, int, char const *, unsigned long, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestPing(char const *, int, int *) override { return 0; }
	long OPENYR_SYSTEM_CALL PumpMessages() override { return 0; }

	int LastLength = 0;

private:
	std::function<void()> Sent;
	WOL::INetUtil * Earlier;
	bool (*EarlierFrequency)(long long * frequency);
	int Count = 0;
};

} // namespace W19uResults
