#pragma once

// Not a test: a probe of the game's idle work (Game::CallBack, 0x48D080)
// for the tests that answered its audio service (0x406F70) while that was
// a pending seam. The service is real since wave 19b (Audio::Service):
// without a sound device (Audio::Device null, as in these tests) it does
// nothing, so the idle work is seen at its next step instead, where
// CallBack asks the first in-game movie (Game::InGameMovies, slot 2)
// whether it waits. For its life the probe lends that list one stand-in
// movie (the list's own items, count and capacity are given back after);
// the stand-in's Waiting runs the test's function and answers false, every
// other slot does nothing. When the code under test deletes the stand-in
// (Game::StopInGameMovies) the probe notes it (Gone) and leaves the list
// as that code left it.
//
// ClockProbe sees the idle work through the sound service instead, for a
// test whose code stops the in-game movies on the way (the scenario
// clear's sidebar clear does) and would delete Probe's stand-in. For its
// life it lends Audio::Device a stand-in device whose ring of channels is
// empty (the effects' stop, pause and resume find nothing to do) and
// installs a sound clock (Game::AudioGetTimeCallback). A reading taken
// inside Audio::Service (ServiceBusy set) runs the test's function and
// answers the last service's reading, so nothing is ever due; any other
// reading goes to the clock installed before (0 without one), as without
// the probe. The music's and the announcer's code ask more than the
// device's presence (ScoresPresent, a stream), which these tests leave
// unset.

#include "audio/audiocontroller.h"
#include "game/globals.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"

#include <functional>
#include <memory>
#include <utility>

namespace CallBackProbe {

class Probe;

class Movie final : public MovieHandle
{
public:
	explicit Movie(Probe * owner) : Owner(owner) {}
	~Movie() override;
	bool AdvanceFrame() override { return false; }
	bool Waiting() override;
	void Pause(int) override {}
	void Stop() override {}
	bool FramesLeft() override { return false; }
	void SetPosition(int, int) override {}
	void SeekToFrame(int) override {}
	void InitSubtitles(SubtitleCallback) override {}
	int Timing() override { return 0; }
	void Blit() override {}

	Probe * Owner;
};

class Probe
{
public:
	explicit Probe(std::function<void()> onIdle) : OnIdle(std::move(onIdle)), Stand(new Movie(this))
	{
		DynamicVectorClass<MovieHandle *> & movies = Game::InGameMovies;
		SavedItems = movies.Items;
		SavedCount = movies.Count;
		SavedCapacity = movies.Capacity;
		SavedAllocated = movies.IsAllocated;
		Lent[0] = Stand;
		movies.Items = Lent;
		movies.Count = 1;
		movies.Capacity = 1;
		movies.IsAllocated = false;
	}

	~Probe()
	{
		DynamicVectorClass<MovieHandle *> & movies = Game::InGameMovies;
		if (Stand != nullptr) {
			Stand->Owner = nullptr;
			delete Stand;
			Stand = nullptr;
			if (movies.Items == Lent) {
				movies.Items = SavedItems;
				movies.Count = SavedCount;
				movies.Capacity = SavedCapacity;
				movies.IsAllocated = SavedAllocated;
			}
		}
	}

	Probe(Probe const &) = delete;
	Probe & operator=(Probe const &) = delete;

	// Whether the code under test deleted the stand-in.
	bool Gone() const { return Stand == nullptr; }

private:
	friend class Movie;

	std::function<void()> OnIdle;
	Movie * Stand;
	MovieHandle * Lent[1] = {};
	MovieHandle ** SavedItems = nullptr;
	int SavedCount = 0;
	int SavedCapacity = 0;
	bool SavedAllocated = false;
};

inline Movie::~Movie()
{
	if (Owner != nullptr) {
		Owner->Stand = nullptr;
	}
}

inline bool Movie::Waiting()
{
	if (Owner != nullptr && Owner->OnIdle) {
		Owner->OnIdle();
	}
	return false;
}

class ClockProbe
{
public:
	explicit ClockProbe(std::function<void()> onIdle)
		: OnIdle(std::move(onIdle)), StandIn(std::make_unique<AudioDeviceTag>())
	{
		StandIn->Channels.InitHead();
		SavedDevice = Audio::Device;
		SavedClock = Game::AudioGetTimeCallback;
		Audio::Device = StandIn.get();
		Game::AudioGetTimeCallback = Clock;
		Current() = this;
	}

	~ClockProbe()
	{
		Current() = nullptr;
		Game::AudioGetTimeCallback = SavedClock;
		Audio::Device = SavedDevice;
	}

	ClockProbe(ClockProbe const &) = delete;
	ClockProbe & operator=(ClockProbe const &) = delete;

private:
	static ClockProbe *& Current()
	{
		static ClockProbe * current = nullptr;
		return current;
	}

	static unsigned long long Clock()
	{
		ClockProbe * const probe = Current();
		if (probe == nullptr) {
			return 0;
		}
		if (Audio::ServiceBusy == 0) {
			return probe->SavedClock != nullptr ? probe->SavedClock() : 0;
		}
		if (probe->OnIdle) {
			probe->OnIdle();
		}
		return Audio::LastService;
	}

	std::function<void()> OnIdle;
	std::unique_ptr<AudioDeviceTag> StandIn;
	AudioDeviceTag * SavedDevice = nullptr;
	unsigned long long (*SavedClock)() = nullptr;
};

} // namespace CallBackProbe
