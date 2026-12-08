// The sound system's start (0x406B10, Audio::Start; wave 22a foundation)
// and the DirectSound driver tables it opens (0x816358, 0x816328: data,
// checked against the bytes the disassembly shows). Without `enable` only
// the level sets and the services; with it, the driver opened (without a
// DirectSound object it fails and there is no device), or, with a driver
// a test points StartDriver at, the device made with 16 channels, the
// audio archive and the sound index (audio.idx and audio.bag written into
// the test's own directory). Expected values by hand from the
// disassembly.
// VERIFIES 0x406B10
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/dsounddriver.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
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

// A level set scribbled over, to see Init run.
void Scribble(AudioLevelsTag & set)
{
	set.Volume.Current = 7;
	set.Volume.Target = 7;
	set.Pan.Current = 9;
}

bool Fresh(AudioLevelsTag const & set)
{
	AudioLevelsTag fresh;
	fresh.Init();
	return set.Volume.Current == fresh.Volume.Current && set.Volume.Target == fresh.Volume.Target
		&& set.Pan.Current == fresh.Pan.Current && set.Pan.Current != 9;
}

void ScribbleAll()
{
	Scribble(Audio::DeviceLevelSet);
	Scribble(Audio::OtherLevelSet);
	Scribble(Audio::PausedLevelSet);
	Scribble(Audio::EffectLevelSet);
	Scribble(Audio::MusicLevelSet);
	Scribble(Audio::SpeechLevelSet);
	Scribble(Audio::SpeechLevelSet2);
	Scribble(Audio::MusicLevelSet2);
}

bool LevelsPointed()
{
	return Audio::MusicLevels == &Audio::MusicLevelSet && Audio::SpeechLevels == &Audio::SpeechLevelSet
		&& Audio::EffectLevels == &Audio::EffectLevelSet && Audio::OtherLevels == &Audio::OtherLevelSet
		&& Audio::MusicLevels2 == &Audio::MusicLevelSet2 && Audio::SpeechLevels2 == &Audio::SpeechLevelSet2
		&& SessionClass::PausedLevels == &Audio::PausedLevelSet && Fresh(Audio::DeviceLevelSet)
		&& Fresh(Audio::OtherLevelSet) && Fresh(Audio::PausedLevelSet) && Fresh(Audio::EffectLevelSet)
		&& Fresh(Audio::MusicLevelSet) && Fresh(Audio::SpeechLevelSet) && Fresh(Audio::SpeechLevelSet2)
		&& Fresh(Audio::MusicLevelSet2);
}

void TestTables()
{
	using namespace DirectSoundDriver;
	AudioDeviceDriverTag const & device = DeviceDriver;
	Check("device driver: name and tag", std::strcmp(device.Name, "Direct Sound Driver V2.0") == 0
		&& device.Tag == 0x6D445541u && device.Flags == 0 && device.State == 0 && device.unknown_04 == 0);
	Check("device driver: entries", device.Open == &Open && device.StartDevice == &StartDevice
		&& device.Close != nullptr && device.StopDevice != nullptr && device.ChannelDriver == &ChannelDriver);
	Check("start driver: DirectSound's", Audio::StartDriver == &DeviceDriver);
	AudioDriverTag const & channel = ChannelDriver;
	Check("channel driver: direct entries", channel.unknown_00 == 0 && channel.Open == &OpenChannel
		&& channel.Close == &CloseChannel && channel.Start == &Start && channel.IsPlaying == &IsChannelPlaying
		&& channel.SetLevels == &SetChannelLevels);
	Check("channel driver: adapters", channel.Stop != nullptr && channel.Pause != nullptr && channel.Resume != nullptr
		&& channel.Again != nullptr && channel.Lock != nullptr && channel.Unlock != nullptr);
	// The adapters reach the converted functions: Lock and Unlock do nothing
	// on the host, Again is not supported, Pause, Resume and Stop of a channel
	// without DirectSound state do nothing (a zeroed channel).
	static AudioChannelTag idle;
	static DirectSoundChannelTag state;
	idle.DriverData = &state;
	channel.Lock(&idle);
	channel.Unlock(&idle);
	channel.Again(&idle);
	channel.Pause(&idle);
	channel.Stop(&idle);
	Check("channel driver: adapters called", idle.Flags == 0 && state.Buffer == nullptr);
	idle.DriverData = nullptr;
}

void TestDisabled()
{
	ScribbleAll();
	Audio::SoundStarted = 5;
	Check("disabled: answers 1", Audio::Start(0) == 1);
	Check("disabled: the level sets", LevelsPointed() && Audio::DeviceLevels == &Audio::DeviceLevelSet);
	Check("disabled: no mixer, no device", Audio::MixerStarted == 0 && Audio::Device == nullptr
		&& Audio::SoundIndex == nullptr && Audio::AudioMix == nullptr);
	Check("disabled: not started", Audio::SoundStarted == 0);
	Audio::ShutDown();
}

void TestNoDirectSound()
{
#ifdef _WIN32
	// The host's stand-in only: Windows makes the real DirectSound (wave
	// 28e).
	return;
#endif
	ScribbleAll();
	Check("no DirectSound: answers 1", Audio::Start(1) == 1);
	// The mixer started, the driver could not open: no node, no device.
	Check("no DirectSound: the mixer", Audio::MixerStarted == 1 && Audio::Drivers.Next == &Audio::Drivers);
	Check("no DirectSound: no device", Audio::Device == nullptr && Audio::AudioMix == nullptr
		&& Audio::SoundIndex == nullptr && Audio::DeviceLevels == &Audio::DeviceLevelSet);
	Check("no DirectSound: not started", Audio::SoundStarted == 0 && LevelsPointed());
	Audio::ShutDown();
	Check("no DirectSound: shut down", Audio::MixerStarted == 0);
}

// A driver of the test's own: it opens with one device slot, starts its
// device with room for 100 channels, and its channels open.
int MostChannels = 100;
int Opens = 0;
int Closes = 0;
int Starts = 0;
int Stops = 0;
int Open(AudioDriverNodeTag * node)
{
	++Opens;
	node->Opened = 1;
	return 0;
}
void Close(AudioDriverNodeTag *)
{
	++Closes;
}
int StartDevice(AudioDeviceTag * device)
{
	++Starts;
	device->unknown_F4 = MostChannels;
	return 0;
}
void StopDevice(AudioDeviceTag *)
{
	++Stops;
}
int ChannelOpen(AudioChannelTag *)
{
	return 0;
}
int ChannelClose(AudioChannelTag *)
{
	return 0;
}
void ChannelVoid(AudioChannelTag *) {}

void WriteFile(char const * name, void const * bytes, std::size_t size)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		if (size != 0) {
			std::fwrite(bytes, 1, size, file);
		}
		std::fclose(file);
	}
}

void TestOwnDriver()
{
	static AudioDriverTag channels;
	channels.Open = ChannelOpen;
	channels.Close = ChannelClose;
	channels.Stop = ChannelVoid;
	channels.Lock = ChannelVoid;
	channels.Unlock = ChannelVoid;
	channels.Pause = ChannelVoid;
	channels.Resume = ChannelVoid;
	static AudioDeviceDriverTag driver;
	driver.Open = Open;
	driver.Close = Close;
	driver.StartDevice = StartDevice;
	driver.StopDevice = StopDevice;
	driver.ChannelDriver = &channels;
	AudioDeviceDriverTag * const saved = Audio::StartDriver;
	Audio::StartDriver = &driver;

	// No index files: the device and the archive, then no index; not
	// started (the device is kept).
	ScribbleAll();
	Check("no index: answers 1", Audio::Start(1) == 1);
	Check("no index: driver opened, device started", Opens == 1 && Starts == 1 && Audio::Device != nullptr);
	if (Audio::Device != nullptr) {
		AudioDeviceTag const & device = *Audio::Device;
		Check("no index: 16 channels", device.ChannelCount == 16);
		Check("no index: the format", device.Format.Data == 4 && device.Format.Format == 0
			&& device.Format.SampleRate == 22050 && device.Format.NumChannels == 2
			&& device.Format.BytesPerSample == 2 && device.Format.ByteRate == 22050 * 4);
		Check("no index: device levels", Audio::DeviceLevels == &Audio::Device->Levels);
		Check("no index: made at -1 (index 0)", device.CreatedIndex == 0);
	}
	Check("no index: the archive", Audio::AudioMix != nullptr && Audio::SoundIndex == nullptr);
	Check("no index: not started", Audio::SoundStarted == 0 && LevelsPointed());
	Audio::ShutDown();
	Check("no index: shut down", Audio::Device == nullptr && Audio::AudioMix == nullptr && Stops == 1
		&& Closes == 1);

	// Fewer than 16 channels: no archive, no index.
	MostChannels = 10;
	Check("ten channels: answers 1", Audio::Start(1) == 1);
	Check("ten channels: the device kept", Audio::Device != nullptr && Audio::Device->ChannelCount == 10);
	Check("ten channels: no archive", Audio::AudioMix == nullptr && Audio::SoundIndex == nullptr
		&& Audio::DeviceLevels == &Audio::DeviceLevelSet && Audio::SoundStarted == 0);
	Audio::ShutDown();
	MostChannels = 100;

	// audio.idx (no samples) and audio.bag: everything there, started.
	int const header[3] = {0, 2, 0};
	WriteFile("audio.idx", header, sizeof header);
	WriteFile("audio.bag", nullptr, 0);
	Check("started: answers 1", Audio::Start(1) == 1);
	Check("started: the index", Audio::SoundIndex != nullptr && Audio::AudioMix != nullptr
		&& AudioIDXData::Instance == Audio::SoundIndex);
	Check("started: SoundStarted", Audio::SoundStarted == 1);
	Audio::ShutDown();
	std::remove("audio.idx");
	std::remove("audio.bag");

	// AUDIOMD.MIX exists: that one is opened (its name kept by the
	// archive).
	WriteFile("AUDIOMD.MIX", nullptr, 0);
	Audio::Start(1);
	Check("AUDIOMD.MIX: opened", Audio::AudioMix != nullptr);
	Audio::ShutDown();
	std::remove("AUDIOMD.MIX");

	Audio::StartDriver = saved;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	mkdir("w22a_soundstart.d", 0755);
	if (chdir("w22a_soundstart.d") != 0) {
		std::printf("FAIL cannot enter w22a_soundstart.d\n");
		return 1;
	}
	Check("SoundAllowed starts 1", Audio::SoundAllowed == 1);
	TestTables();
	TestDisabled();
	TestNoDirectSound();
	TestOwnDriver();
	if (chdir("..") == 0) {
		rmdir("w22a_soundstart.d");
	}
	if (failures == 0) {
		std::printf("w22a soundstart: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
