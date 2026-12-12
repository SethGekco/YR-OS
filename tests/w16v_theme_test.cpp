// The music player's methods of wave 16v (theme/themeclass.h): IsPlaying,
// FadeOut, SetVolume, AI, Play, Clear, Init with ThemeControl::ReadINI,
// Save and Load, and AudioStream::WaitForFade. The stream is a plain
// AudioStream on a channel whose driver counts its calls; the disc check
// (0x4790A0, converted in wave 16b) goes to CDDriveManagerClass::
// GetCDNumber for drive Q: through the volume label shim and a marker
// file Q:\YR1.dsk in the working directory. Expected values by hand
// from the pseudocode and the disassembly.
// VERIFIES 0x720FD0
// VERIFIES 0x720E80
// VERIFIES 0x721290
// VERIFIES 0x7209D0
// VERIFIES 0x720BB0
// VERIFIES 0x720770
// VERIFIES 0x720480
// VERIFIES 0x720590
// VERIFIES 0x721010
// VERIFIES 0x721040
// VERIFIES 0x4080F0
#include "w19l_callbackprobe.h"

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "file/cdfileclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "pending/seams_media.h"
#include "platform/cd.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "theme/themeclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Locks = 0;
int Stops = 0;
void CountLock(AudioChannelTag *) { ++Locks; }
void CountUnlock(AudioChannelTag *) {}
void CountStop(AudioChannelTag *) { ++Stops; }

AudioDriverTag Driver;

void SetUpChannel(AudioChannelTag & channel)
{
	Driver.Lock = CountLock;
	Driver.Unlock = CountUnlock;
	Driver.Stop = CountStop;
	channel.Driver = &Driver;
}

// The switches the player looks at, saved and set to "music may play".
struct Switches
{
	bool Scores = ThemeClass::ScoresPresent;
	bool Off = ThemeClass::MusicOff;
	AudioDeviceTag * Device = Audio::Device;
	bool NoCD = Seam::Media_NoCD;
	int Init = Unsorted::ScenarioInit;
	static inline int Storage = 0;

	Switches()
	{
		ThemeClass::ScoresPresent = true;
		ThemeClass::MusicOff = false;
		Audio::Device = reinterpret_cast<AudioDeviceTag *>(&Storage);
		Seam::Media_NoCD = true;
		Unsorted::ScenarioInit = 0;
	}
	~Switches()
	{
		ThemeClass::ScoresPresent = Scores;
		ThemeClass::MusicOff = Off;
		Audio::Device = Device;
		Seam::Media_NoCD = NoCD;
		Unsorted::ScenarioInit = Init;
	}
};

void TestSmall()
{
	ThemeClass theme{};
	theme.SetVolume(0x200);
	Check("volume: held to 0xFF", theme.Volume == 0xFF);
	theme.SetVolume(0xFE);
	Check("volume: 0xFE kept", theme.Volume == 0xFE);
	theme.SetVolume(-5);
	Check("volume: no lower bound", theme.Volume == -5);

	theme.FadeOut();
	Check("fade out: without a stream only the flag", theme.IsFading);
	Check("is playing: false without a stream", !theme.IsPlaying());

	AudioChannelTag channel;
	SetUpChannel(channel);
	AudioStream stream;
	stream.Channel = &channel;
	theme.Stream = &stream;
	theme.IsFading = false;
	channel.Levels.Volume.Current = 0x40000000;
	channel.Levels.Volume.Target = 0x40000000;
	theme.FadeOut();
	Check("fade out: the stream's level fades to 0", theme.IsFading && channel.Levels.Volume.Target == 0);

	stream.Flags = 0;
	Stops = 0;
	Locks = 0;
	// A silent stream counts as done fading (IsFading answers 0 without
	// flag 1), so the fade asked for halts it.
	Check("is playing: a silent stream is halted", !theme.IsPlaying() && Locks == 1 && Stops == 0);
	stream.Flags = 1;
	Check("is playing: flag 1 while fading", theme.IsPlaying() && Locks == 1);
	// The fade reached its target: the stream is halted first (the driver
	// is asked to stop a channel with flag 1); no halt callback clears the
	// stream's flag here, so it still counts as playing.
	channel.Flags = 1;
	channel.Levels.Volume.Current = 0;
	Check("is playing: a finished fade halts the stream", theme.IsPlaying() && Locks == 2 && Stops == 1);
	theme.IsFading = false;
	Check("is playing: no halt without a fade asked for", theme.IsPlaying() && Locks == 2);
}

// The disc check: how often the drive's label was asked and what disc
// it shows. 2 answers the label "YR1" (the marker file is there); -1
// answers "not ready", which with the timeout of 0 is -1 at once (asked
// once: a longer timeout would ask again).
int CDCalls = 0;
int CDAnswer = 2;

bool CDLabel(char const * root, char * label, unsigned size, unsigned * lastError)
{
	++CDCalls;
	if (std::strcmp(root, "Q:\\") != 0) {
		*lastError = 3;
		return false;
	}
	if (CDAnswer == 2) {
		std::snprintf(label, size, "YR1");
		return true;
	}
	*lastError = 0x15; // ERROR_NOT_READY
	return false;
}

void TestPlay()
{
	Switches switches;
	char const * const marker = "Q:\\YR1.dsk"; // a plain file name on POSIX, a drive on Windows
	std::FILE * const made = std::fopen(marker, "wb");
#ifdef _WIN32
	// The marker needs a writable Q:, which the Wine prefix has not: the
	// cases with the disc in are skipped.
	bool const marked = made != nullptr;
	if (!marked) {
		std::printf("note: no drive Q: to put %s on; the cases with the disc are skipped\n", marker);
	}
#else
	bool const marked = true;
	Check("play: the disc marker", made != nullptr);
#endif
	if (made != nullptr) {
		std::fclose(made);
	}
	int const savedDrive = CDFileClass::CurrentDrive;
	CDFileClass::CurrentDrive = 16; // Q:
	Platform::VolumeLabelHandler = &CDLabel;

	static ThemeControl first{};
	static ThemeControl second{};
	std::strcpy(first.Sound, "W16VONE");
	std::strcpy(second.Sound, "W16VTWO");
	first.Repeat = false;
	second.Repeat = true;
	ThemeControl * items[2] = {&first, &second};

	AudioChannelTag channel;
	SetUpChannel(channel);
	AudioStream stream;
	stream.Channel = &channel;

	ThemeClass theme{};
	theme.Themes_Items = items;
	theme.Themes_Count = 2;
	theme.Volume = 0xFF;
	theme.CurrentTheme = 7;
	theme.LastTheme = 7;
	theme.QueuedTheme = 7;

	// The three switches: CurrentTheme comes back, nothing changes.
	ThemeClass::ScoresPresent = false;
	Check("play: nothing without music files", theme.Play(0) == 7 && theme.LastTheme == 7);
	ThemeClass::ScoresPresent = true;
	ThemeClass::MusicOff = true;
	Check("play: nothing with the music off", theme.Play(0) == 7 && theme.QueuedTheme == 7);
	ThemeClass::MusicOff = false;
	Audio::Device = nullptr;
	Check("play: nothing without a device", theme.Play(0) == 7);
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&Switches::Storage);

	// The stream already plays the theme asked for.
	theme.Stream = &stream;
	stream.Flags = 1;
	Check("play: the theme that plays is left alone", theme.Play(7) == 7 && theme.QueuedTheme == 7);

	// -1: the music stops (Stop(false) halts the stream) and nothing more.
	// The fade asked for is still on its way, so the check halts nothing.
	Locks = 0;
	theme.IsFading = true;
	channel.Levels.Volume.Current = 1;
	Check("play -1: stopped", theme.Play(-1) == -1 && theme.LastTheme == -1 && theme.QueuedTheme == -1
		&& !theme.IsFading && Locks == 1);
	channel.Levels.Volume.Current = 0;
	// -3 likewise (nothing plays now, so no halt).
	Check("play -3: nothing queued", theme.Play(-3) == -1 && theme.QueuedTheme == -1 && Locks == 1);
	// -2 is only queued.
	stream.Flags = 0;
	Check("play -2: queued", theme.Play(-2) == -1 && theme.QueuedTheme == -2 && theme.LastTheme == -1);
	// No volume: queued as well.
	theme.Volume = 0;
	Check("play: without volume only queued", theme.Play(1) == -1 && theme.QueuedTheme == 1 && theme.LastTheme == -1);
	theme.Volume = 0xFF;

	// Theme 0 plays: the file name formatted, the stream asked (the file
	// is not there, so the stream only halts its channel), current and
	// last theme 0; theme 0 does not repeat, so the queue is left.
	theme.QueuedTheme = -1;
	CDCalls = 0;
	Locks = 0;
	Check("play 0: current", theme.Play(0) == 0 && theme.CurrentTheme == 0 && theme.LastTheme == 0);
	Check("play 0: the file name", std::strcmp(ThemeClass::FilenameBuffer, "W16VONE.WAV") == 0);
	Check("play 0: the stream was asked (its channel halted)", Locks == 1);
	Check("play 0: no disc check without CDs", CDCalls == 0);
	Check("play 0: not queued again", theme.QueuedTheme == -1);

	// Theme 1 repeats: queued again. The disc check is asked (timeout 0).
	Seam::Media_NoCD = false;
	CDAnswer = 2;
	if (marked) {
		Check("play 1: current", theme.Play(1) == 1 && CDCalls == 1);
		Check("play 1: a repeating theme is queued again", theme.QueuedTheme == 1);
		Check("play 1: the file name", std::strcmp(ThemeClass::FilenameBuffer, "W16VTWO.WAV") == 0);
		// IsScoreRepeat repeats theme 0 too.
		theme.IsScoreRepeat = true;
		Check("play 0 with IsScoreRepeat: queued again", theme.Play(0) == 0 && theme.QueuedTheme == 0);
		theme.IsScoreRepeat = false;

		// An index past the list: the empty name (the buffer is not touched),
		// and (FIX ThemeRepeatPastList; the executable reads its Repeat out
		// of bounds) it does not repeat.
		if constexpr (Fixes::Enabled) {
			theme.QueuedTheme = -1;
			std::strcpy(ThemeClass::FilenameBuffer, "kept");
			Check("play 5: current", theme.Play(5) == 5 && theme.LastTheme == 5 && theme.QueuedTheme == -1);
			Check("play 5: the buffer is not formatted", std::strcmp(ThemeClass::FilenameBuffer, "kept") == 0);
		}
	}

	// No disc: nothing plays; with nothing queued the index is queued on
	// the global player (Queue: only the number, Instance has no stream).
	int const savedQueued = ThemeClass::Instance.QueuedTheme;
	int const savedLast = ThemeClass::Instance.LastTheme;
	ThemeClass::Instance.LastTheme = -1;
	ThemeClass::Instance.QueuedTheme = 9;
	CDAnswer = -1;
	theme.QueuedTheme = -1;
	CDCalls = 0;
	Check("play without the disc: none plays", theme.Play(0) == -1 && theme.LastTheme == 0 && CDCalls == 1);
	Check("play without the disc: queued on Instance", ThemeClass::Instance.QueuedTheme == 0 && theme.QueuedTheme == -1);
	// Something queued already: Instance is left alone.
	ThemeClass::Instance.QueuedTheme = 9;
	theme.QueuedTheme = 1;
	theme.Play(0);
	Check("play without the disc: a queue is kept", ThemeClass::Instance.QueuedTheme == 9 && theme.QueuedTheme == 1);
	// Without a stream the disc is still asked, nothing is queued on
	// Instance; a repeating theme is queued on the player itself.
	theme.Stream = nullptr;
	theme.QueuedTheme = -1;
	CDCalls = 0;
	CDAnswer = 2;
	Check("play without a stream: none plays", theme.Play(1) == -1 && CDCalls == 1 && theme.QueuedTheme == 1
		&& ThemeClass::Instance.QueuedTheme == 9);
	ThemeClass::Instance.QueuedTheme = savedQueued;
	ThemeClass::Instance.LastTheme = savedLast;
	Platform::VolumeLabelHandler = nullptr;
	CDFileClass::CurrentDrive = savedDrive;
	std::remove(marker);
}

void TestAI()
{
	Switches switches;
	static ThemeControl only{};
	std::strcpy(only.Sound, "W16VAI");
	ThemeControl * items[1] = {&only};
	ThemeClass theme{};
	theme.Themes_Items = items;
	theme.Themes_Count = 1;
	theme.Volume = 0;
	theme.QueuedTheme = 0;
	theme.CurrentTheme = -1;
	theme.LastTheme = -1;

	theme.AI();
	Check("ai: nothing without volume", theme.QueuedTheme == 0 && theme.CurrentTheme == -1);
	theme.Volume = 0x80;
	ThemeClass::MusicOff = true;
	theme.AI();
	Check("ai: nothing with the music off", theme.QueuedTheme == 0);
	ThemeClass::MusicOff = false;
	Unsorted::ScenarioInit = 1;
	theme.AI();
	Check("ai: nothing while a scenario is set up", theme.QueuedTheme == 0);
	Unsorted::ScenarioInit = 0;

	// A playing stream is left alone.
	AudioChannelTag channel;
	SetUpChannel(channel);
	AudioStream stream;
	stream.Channel = &channel;
	stream.Flags = 1;
	theme.Stream = &stream;
	theme.AI();
	Check("ai: a playing stream", theme.QueuedTheme == 0 && theme.CurrentTheme == -1);

	// Silent: the queued theme plays and the queue becomes -2.
	stream.Flags = 0;
	theme.AI();
	Check("ai: the queued theme plays", theme.CurrentTheme == 0 && theme.LastTheme == 0 && theme.QueuedTheme == -2);
	Check("ai: its file", std::strcmp(ThemeClass::FilenameBuffer, "W16VAI.WAV") == 0);
	// -2: GetRandomIndex of the last theme (IsScoreRepeat: the last theme
	// itself), then it plays; it repeats, so Play queues it, and the queue
	// becomes -2 all the same.
	theme.IsScoreRepeat = true;
	theme.CurrentTheme = -1;
	theme.AI();
	Check("ai: -2 picks the next theme", theme.CurrentTheme == 0 && theme.QueuedTheme == -2);
	// -1 and -3 are not played.
	for (int queued : {-1, -3}) {
		theme.QueuedTheme = queued;
		theme.CurrentTheme = 4;
		theme.AI();
		Check("ai: -1 and -3 wait", theme.QueuedTheme == queued && theme.CurrentTheme == 4);
	}
}

unsigned long long Clock = 0;
unsigned long long TestClock() { return Clock; }
int CallBacks = 0;
AudioChannelTag * WaitChannel = nullptr;

void TestClearAndWait()
{
	// WaitForFade: the game is serviced until the level arrives...
	AudioChannelTag channel;
	SetUpChannel(channel);
	AudioStream stream;
	stream.Channel = &channel;
	stream.Flags = 1;
	channel.Levels.Volume.Current = 5;
	channel.Levels.Volume.Target = 0;
	channel.Levels.Volume.Duration = 100;
	auto * const savedClock = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = TestClock;
	WaitChannel = &channel;
	CallBacks = 0;
	Clock = 1000;
	{
		CallBackProbe::Probe callback{[]() {
			++CallBacks;
			Clock += 10;
			if (CallBacks == 3) {
				WaitChannel->Levels.Volume.Current = 0;
			}
		}};
		stream.WaitForFade();
		Check("wait: until the level arrives", CallBacks == 3);
	}
	// ... or the level's Duration has passed (1000 + 100: ten rounds).
	channel.Levels.Volume.Current = 5;
	CallBacks = 0;
	Clock = 1000;
	{
		CallBackProbe::Probe callback{[]() {
			++CallBacks;
			Clock += 10;
		}};
		stream.WaitForFade();
		Check("wait: at most the level's duration", CallBacks == 10 && Clock == 1100);
		// A stream that does not play does not wait.
		stream.Flags = 0;
		CallBacks = 0;
		stream.WaitForFade();
		Check("wait: not for a silent stream", CallBacks == 0);
		// A 64-bit deadline: the high word decides first.
		stream.Flags = 1;
		Clock = 0xFFFFFFF0ull;
		channel.Levels.Volume.Duration = 0x20;
		stream.WaitForFade();
		Check("wait: the deadline past 32 bits", CallBacks == 4 && Clock == 0x100000018ull);
	}
	Game::AudioGetTimeCallback = savedClock;

	// Clear: every theme deleted (the storage kept), then the stream faded,
	// waited for, halted and destroyed.
	ThemeControl ** storage = new ThemeControl *[3];
	storage[0] = new ThemeControl{};
	storage[1] = new ThemeControl{};
	storage[2] = new ThemeControl{};
	ThemeClass theme{};
	theme.Themes_Items = storage;
	theme.Themes_Count = 3;
	theme.Clear();
	Check("clear: the list is empty, its storage kept", theme.Themes_Count == 0 && theme.Themes_Items == storage);
	delete[] storage;

	AudioStream * const owned = new AudioStream;
	owned->InitNode();
	owned->Channel = &channel;
	owned->Flags = 0;
	channel.Levels.Volume.Target = 0x10000;
	channel.Flags = 1;
	Stops = 0;
	theme.Stream = owned;
	theme.Clear();
	// Halted twice: by Clear and by Destroy.
	Check("clear: the stream faded, halted and destroyed", theme.Stream == nullptr && channel.Levels.Volume.Target == 0
		&& Stops == 2);
}

void TestINI()
{
	CCINIClass ini;
	ini.WriteString("Themes", "1", "W16VA");
	ini.WriteString("Themes", "2", "w16vb");
	ini.WriteString("Themes", "3", "w16va");
	ini.WriteString("W16VA", "Sound", "$#$W16VSND");
	ini.WriteString("W16VA", "Scenario", "4");
	ini.WriteString("W16VA", "Normal", "no");
	ini.WriteString("W16VA", "Repeat", "yes");

	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = nullptr;
	ThemeClass theme{};
	theme.Init(ini);
	Check("init: two themes (the third entry names the first)", theme.Themes_Count == 2);
	Check("init: the list grew by its increment", theme.Themes_Capacity == 10 && theme.Themes_IsAllocated);
	Check("init: no stream without a device", theme.Stream == nullptr);
	if (theme.Themes_Count == 2) {
		ThemeControl const & a = *theme.Themes_Items[0];
		ThemeControl const & b = *theme.Themes_Items[1];
		Check("init: the IDs", std::strcmp(a.ID, "W16VA") == 0 && std::strcmp(b.ID, "w16vb") == 0);
		Check("read: Sound without its $ and #", std::strcmp(a.Sound, "W16VSND") == 0);
		Check("read: Scenario, Normal, Repeat, Side", a.Scenario == 4 && !a.Normal && a.Repeat && a.Side == -1);
		Check("read: no section, the defaults", b.Sound[0] == 0 && b.Normal && !b.Repeat && b.Side == -1
			&& b.Scenario == 0 && b.UIName[0] == 0 && !b.Exists);
	}
	// ReadINI answers whether the section is there.
	Check("read: the section is there", theme.Themes_Items[0]->ReadINI(ini));
	Check("read: no section", !theme.Themes_Items[1]->ReadINI(ini));

	// A full list that may not grow (storage not its own): the new theme
	// is not taken.
	ThemeClass full{};
	ThemeControl kept{};
	std::strcpy(kept.ID, "OTHER");
	ThemeControl * one[1] = {&kept};
	full.Themes_Items = one;
	full.Themes_Count = 1;
	full.Themes_Capacity = 1;
	full.Init(ini);
	Check("init: a full list keeps its themes", full.Themes_Count == 1 && full.Themes_Items == one);

	// Clear empties the list and keeps its storage; the destructor (the
	// exit routine's work) frees it.
	theme.Clear();
	Audio::Device = savedDevice;
}

// A stream over a byte vector.
struct FakeStream : IStream
{
	std::vector<unsigned char> Bytes;
	std::size_t At = 0;
	int Writes = 0;
	int FailWrite = 0; // 1-based write to fail
	int FailRead = 0;
	int Reads = 0;

	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long *) override
	{
		++Reads;
		if (Reads == FailRead || At + count > Bytes.size()) {
			return static_cast<long>(static_cast<int>(0x80030005u));
		}
		std::memcpy(buffer, Bytes.data() + At, count);
		At += count;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
	{
		++Writes;
		if (Writes == FailWrite) {
			return static_cast<long>(static_cast<int>(0x80030005u));
		}
		auto const * bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		return 1;
	}
};

void TestSaveLoad()
{
	ThemeClass theme{};
	theme.CurrentTheme = 3;
	theme.LastTheme = 0x01020304;
	theme.QueuedTheme = -2;
	FakeStream out;
	Check("save: the last write's answer", theme.Save(&out) == 1 && out.Bytes.size() == 8);
	Check("save: last, then queued", out.Bytes[0] == 4 && out.Bytes[3] == 1 && out.Bytes[4] == 0xFE && out.Bytes[7] == 0xFF);
	FakeStream failing;
	failing.FailWrite = 1;
	Check("save: a failed first write ends it", theme.Save(&failing) < 0 && failing.Writes == 1);

	Switches switches;
	bool const savedMusic = GameOptionsClass::Instance.InGameMusic;
	ThemeClass const saved = ThemeClass::Instance;
	ThemeClass::Instance = ThemeClass{};
	ThemeClass::Instance.CurrentTheme = -1;
	ThemeClass::Instance.LastTheme = -1;
	ThemeClass::Instance.QueuedTheme = -1;
	ThemeClass::Instance.Volume = 0xFF;

	FakeStream in;
	int const words[2] = {-2, 6};
	in.Bytes.resize(8);
	std::memcpy(in.Bytes.data(), words, 8);
	GameOptionsClass::Instance.InGameMusic = false;
	Check("load: read, nothing played without in-game music", ThemeClass::Load(&in) == 0
		&& ThemeClass::Instance.QueuedTheme == -1 && in.Reads == 2);
	in.At = 0;
	in.Reads = 0;
	GameOptionsClass::Instance.InGameMusic = true;
	// Play(-2) queues -2, then Queue(6) queues 6.
	Check("load: played and queued", ThemeClass::Load(&in) == 0 && ThemeClass::Instance.QueuedTheme == 6);
	in.At = 0;
	in.Reads = 0;
	in.FailRead = 2;
	ThemeClass::Instance.QueuedTheme = 1;
	Check("load: a failed read ends it", ThemeClass::Load(&in) < 0 && ThemeClass::Instance.QueuedTheme == 1);

	ThemeClass::Instance = saved;
	GameOptionsClass::Instance.InGameMusic = savedMusic;
}

} // namespace

int main()
{
	TestSmall();
	TestPlay();
	TestAI();
	TestClearAndWait();
	TestINI();
	TestSaveLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
