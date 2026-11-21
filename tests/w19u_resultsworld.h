#pragma once
// Wave 19b (upper range): for tests that reach Game::SendStatisticsPacket
// (0x6C6F50), converted in wave 19b (it was a seam the tests answered).
//
// The function sends the game's results to the online service through
// WOL::NetUtil (RequestGameresSend) when there is one, and keeps them in
// Game::KeptResultsQueue. W19uResults::Scope puts a NetUtil object in
// place for its length whose RequestGameresSend calls `sent` (a test logs
// "statistics" there, where its handler used to), answers the processor's
// speed (0x5CAFC0, not converted; asked for the sending player when there
// is a human house) with 0, and empties the queue and puts the earlier
// NetUtil back when it ends. Sends() counts the sends.

#include "game/gametime.h"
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
		: Sent(std::move(sent)), Earlier(WOL::NetUtil), Speed(0x5CAFC0, []() -> int { return 0; })
	{
		WOL::NetUtil = this;
	}

	~Scope()
	{
		WOL::NetUtil = Earlier;
		::operator delete(Game::KeptResultsQueue.Items);
		Game::KeptResultsQueue = Game::KeptResultsList{};
	}

	Scope(Scope const &) = delete;
	Scope & operator=(Scope const &) = delete;

	int Sends() const { return Count; }

	long QueryInterface(void const *, void **) override { return 0; }
	unsigned long AddRef() override { return 1; }
	unsigned long Release() override { return 1; }
	long RequestGameresSend(char const *, int, unsigned char *, int length) override
	{
		++Count;
		LastLength = length;
		if (Sent) {
			Sent();
		}
		return 0;
	}
	long RequestLadderSearch(char const *, int, char const *, unsigned long, int, int, int, int, int) override { return 0; }
	long RequestLadderList(char const *, int, char const *, unsigned long, int, int, int) override { return 0; }
	long RequestPing(char const *, int, int *) override { return 0; }
	long PumpMessages() override { return 0; }

	int LastLength = 0;

private:
	std::function<void()> Sent;
	WOL::INetUtil * Earlier;
	Pending::Handler Speed;
	int Count = 0;
};

} // namespace W19uResults
