// VERIFIES 0x5BF450 (Game::StopInGameMovies (?))
// VERIFIES 0x5BF500 (Game::PauseInGameMovie (?))
// VERIFIES 0x5BF530 (Game::ResumeAudioAfterMovie (?))
// VERIFIES 0x5BF580 (Game::HoldAudioForMovie (?))
//
// Wave 14b, middle range: the radar's movies and the audio held while one
// plays. Expected values by hand from the disassembly. One stream on a
// device of the w10y_stream_test kind shows what the stream group calls
// did (held, paused, faded); the announcer has no stream, its pause count
// shows its calls.
#include "fakes.h"

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "movie/movie.h"
#include "session/sessionclass.h"

#include <cstdio>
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

unsigned long long now = 0;

unsigned long long Clock()
{
	return now;
}

std::string calls;

void DriverStop(AudioChannelTag * channel)
{
	calls += 'S';
	channel->Flags &= ~5u;
}
void DriverLock(AudioChannelTag *) {}
void DriverUnlock(AudioChannelTag *) {}
int DriverStart(AudioChannelTag *) { return 0; }
void DriverPause(AudioChannelTag *) { calls += 'P'; }
void DriverResume(AudioChannelTag *) { calls += 'R'; }

AudioDriverTag driver;
AudioDeviceTag device;
AudioChannelTag channel;

AudioLevelsTag paused;
AudioLevelsTag speech;

int Target(AudioLevelsTag const & levels)
{
	return levels.Volume.Target >> 16;
}

AudioStream * SetUp()
{
	driver.Stop = DriverStop;
	driver.Lock = DriverLock;
	driver.Unlock = DriverUnlock;
	driver.Start = DriverStart;
	driver.Pause = DriverPause;
	driver.Resume = DriverResume;
	device.Channels.InitHead();
	device.Levels.Init();
	channel.Driver = &driver;
	channel.Device = &device;
	channel.Group = 1;
	channel.ChunkTime = 250;
	channel.AheadTime = 100;
	channel.Levels.Init();
	device.Channels.AddTail(&channel);
	AudioStream::List.InitHead();
	Audio::StreamInterval = 1000;
	AudioStream * const stream = AudioStream::Create(&device, 3000);
	if (stream != nullptr) {
		stream->Flags = 1; // playing
		channel.Flags = 9;
	}
	AudioStream::ListReady = 1;
	paused.Init();
	speech.Init();
	SessionClass::PausedLevels = &paused;
	Audio::SpeechLevels2 = &speech;
	VoxClass::Stream = nullptr;
	VoxClass::PauseCount = 0;
	return stream;
}

void TestAudio(AudioStream * stream)
{
	Game::AudioHeldForMovie = false;
	Game::ResumeAudioAfterMovie();
	Check("resume: nothing when not held", VoxClass::PauseCount == 0 && stream->Busy == 0 && calls.empty()
		&& Target(paused) == 0x4000);

	Game::HoldAudioForMovie();
	Check("hold: the flag", Game::AudioHeldForMovie);
	Check("hold: the announcer paused", VoxClass::PauseCount == 1);
	Check("hold: the stream held and paused", stream->Busy == 1 && stream->PauseCount == 1 && calls == "P");
	Check("hold: the two level sets to half", Target(paused) == 0x2000 && Target(speech) == 0x2000);
	Game::HoldAudioForMovie();
	Check("hold: twice is once", VoxClass::PauseCount == 1 && stream->Busy == 1 && stream->PauseCount == 1);

	// The channel's volume moved away, to see the streams fade in.
	channel.Levels.Volume.Fade(0);
	Game::ResumeAudioAfterMovie();
	Check("resume: the flag cleared", !Game::AudioHeldForMovie);
	Check("resume: the stream let go, resumed and faded in", stream->Busy == 0 && stream->PauseCount == 0
		&& calls == "PR" && Target(channel.Levels) == 0x4000);
	Check("resume: the two level sets back to full", Target(paused) == 0x4000 && Target(speech) == 0x4000);
	Check("resume: the announcer resumed", VoxClass::PauseCount == 0);

	// Without the level sets (not made yet) the rest still happens.
	SessionClass::PausedLevels = nullptr;
	Audio::SpeechLevels2 = nullptr;
	Game::HoldAudioForMovie();
	Game::ResumeAudioAfterMovie();
	Check("without level sets: the rest", !Game::AudioHeldForMovie && VoxClass::PauseCount == 0 && stream->Busy == 0);
	SessionClass::PausedLevels = &paused;
	Audio::SpeechLevels2 = &speech;
	calls.clear();
}

int deleted = 0;

struct CountedMovie : FakeMovieHandle
{
	~CountedMovie() override { ++deleted; }
};

void TestMovies(AudioStream * stream)
{
	DynamicVectorClass<MovieHandle *> & movies = Game::InGameMovies;
	Check("movies: the list is the one at 0xB45B58", &movies == &InitialValues::g_b45b58);

	Game::PauseInGameMovie(1);
	Check("pause: nothing without a movie", movies.Count == 0);

	CountedMovie * const first = new CountedMovie;
	CountedMovie * const second = new CountedMovie;
	movies.AddItem(first);
	movies.AddItem(nullptr);
	movies.AddItem(second);
	Game::PauseInGameMovie(1);
	Check("pause: the first movie", first->LastPause == 1 && second->LastPause == 0);
	Game::PauseInGameMovie(0);
	Check("pause: and on again", first->LastPause == 0);

	Game::HoldAudioForMovie();
	Game::StopInGameMovies();
	Check("stop: every movie deleted", deleted == 2);
	Check("stop: the list emptied and its block freed", movies.Count == 0 && movies.Items == nullptr
		&& movies.Capacity == 0 && !movies.IsAllocated);
	Check("stop: the audio let go", !Game::AudioHeldForMovie && stream->Busy == 0 && VoxClass::PauseCount == 0
		&& Target(paused) == 0x4000);
	Game::StopInGameMovies();
	Check("stop: twice, nothing more", deleted == 2 && movies.Count == 0);

	// A list on storage it does not own keeps the block (Clear in line).
	MovieHandle * storage[2] = {new CountedMovie, nullptr};
	movies.Items = storage;
	movies.Capacity = 2;
	movies.Count = 1;
	movies.IsAllocated = false;
	Game::StopInGameMovies();
	Check("stop: a block not its own stays", deleted == 3 && movies.Count == 0 && movies.Items == storage
		&& movies.Capacity == 0);
	movies.Items = nullptr;
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = &Clock;
	AudioStream * const stream = SetUp();
	Check("a stream", stream != nullptr);
	if (stream != nullptr) {
		TestAudio(stream);
		TestMovies(stream);
		stream->Destroy();
	}
	AudioStream::ListReady = 0;
	SessionClass::PausedLevels = nullptr;
	Audio::SpeechLevels2 = nullptr;
	Game::AudioGetTimeCallback = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
