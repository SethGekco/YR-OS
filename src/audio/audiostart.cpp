// The sound system's start (wave 22a foundation): Audio::Start (0x406B10),
// the eight level sets it makes, and the DirectSound driver tables it opens
// (0x816358, 0x816328) as data.

#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/audiostream.h"
#include "audio/dsounddriver.h"
#include "audio/voxclass.h"
#include "file/ccfileclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "session/sessionclass.h"

#include <new>

int Audio::SoundAllowed = 1; // 0x840A70
int Audio::SoundStarted = 0; // 0x87E72C

AudioLevelsTag Audio::DeviceLevelSet;  // 0x87E2C0
AudioLevelsTag Audio::OtherLevelSet;   // 0x87E340
AudioLevelsTag Audio::PausedLevelSet;  // 0x87E3C0
AudioLevelsTag Audio::EffectLevelSet;  // 0x87E450
AudioLevelsTag Audio::MusicLevelSet;   // 0x87E4E0
AudioLevelsTag Audio::SpeechLevelSet;  // 0x87E578
AudioLevelsTag Audio::SpeechLevelSet2; // 0x87E5F8
AudioLevelsTag Audio::MusicLevelSet2;  // 0x87E6A0

namespace {

// Adapters: the tables' entries where their shape differs from the
// converted function's. The executable's entries are the functions
// themselves (cdecl or thiscall; an unused argument or answer costs
// nothing there).
void CloseDriverNode(AudioDriverNodeTag *)
{
	DirectSoundDriver::Close(); // 0x409FF0
}

void StopTheDevice(AudioDeviceTag *)
{
	DirectSoundDriver::StopDevice(); // 0x40A210
}

void StopTheChannel(AudioChannelTag * channel)
{
	DirectSoundDriver::StopChannel(channel); // 0x40A610
}

void PauseTheChannel(AudioChannelTag * channel)
{
	DirectSoundDriver::PauseChannel(channel); // 0x40A650
}

void ResumeTheChannel(AudioChannelTag * channel)
{
	DirectSoundDriver::ResumeChannel(channel); // 0x40A670
}

void ChannelAgain(AudioChannelTag * channel)
{
	DirectSoundDriver::Again(channel); // 0x40A770
}

void LockTheChannel(AudioChannelTag * channel)
{
	DirectSoundDriver::Lock(channel); // 0x40A780
}

void UnlockTheChannel(AudioChannelTag * channel)
{
	DirectSoundDriver::Unlock(channel); // 0x40A790
}

AudioDriverTag MakeChannelDriver()
{
	AudioDriverTag driver;
	driver.unknown_00 = 0;                                  // +0x00
	driver.Open = &DirectSoundDriver::OpenChannel;           // +0x04 0x40A260
	driver.Close = &DirectSoundDriver::CloseChannel;         // +0x08 0x40A2D0
	driver.Start = &DirectSoundDriver::Start;                // +0x0C 0x40A340
	driver.Stop = &StopTheChannel;                           // +0x10 0x40A610
	driver.Pause = &PauseTheChannel;                         // +0x14 0x40A650
	driver.Resume = &ResumeTheChannel;                       // +0x18 0x40A670
	driver.IsPlaying = &DirectSoundDriver::IsChannelPlaying; // +0x1C 0x40A6A0
	driver.SetLevels = &DirectSoundDriver::SetChannelLevels; // +0x20 0x40A6D0
	driver.Again = &ChannelAgain;                            // +0x24 0x40A770
	driver.Lock = &LockTheChannel;                           // +0x28 0x40A780
	driver.Unlock = &UnlockTheChannel;                       // +0x2C 0x40A790
	return driver;
}

AudioDeviceDriverTag MakeDeviceDriver()
{
	AudioDeviceDriverTag driver;
	driver.Name = "Direct Sound Driver V2.0";                // +0x00 0x8166BC
	driver.unknown_04 = 0;                                   // +0x04
	driver.Flags = 0;                                        // +0x08
	driver.State = 0;                                        // +0x0C
	driver.Tag = 0x6D445541;                                 // +0x10 "AUDm"
	driver.Open = &DirectSoundDriver::Open;                  // +0x14 0x409470
	driver.Close = &CloseDriverNode;                         // +0x18 0x409FF0
	driver.StartDevice = &DirectSoundDriver::StartDevice;    // +0x1C 0x40A090
	driver.StopDevice = &StopTheDevice;                      // +0x20 0x40A210
	driver.ChannelDriver = &DirectSoundDriver::ChannelDriver; // +0x24 0x816328
	return driver;
}

} // namespace

AudioDriverTag DirectSoundDriver::ChannelDriver = MakeChannelDriver();      // 0x816328
AudioDeviceDriverTag DirectSoundDriver::DeviceDriver = MakeDeviceDriver();  // 0x816358
AudioDeviceDriverTag * Audio::StartDriver = &DirectSoundDriver::DeviceDriver; // 0x816514

// gamemd 0x406B10 Audio::Start(int) (?)
int Audio::Start(int enable)
{
	StartClock(); // 0x409360
	DeviceLevelSet.Init(); // 0x401000, each set in ECX
	DeviceLevels = &DeviceLevelSet; // 0x87E73C
	MusicLevelSet.Init();
	MusicLevels = &MusicLevelSet; // 0x87E744
	SpeechLevelSet.Init();
	SpeechLevels = &SpeechLevelSet; // 0x87E740
	EffectLevelSet.Init();
	EffectLevels = &EffectLevelSet; // 0x87E748
	OtherLevelSet.Init();
	OtherLevels = &OtherLevelSet; // 0x87E74C
	MusicLevelSet2.Init();
	MusicLevels2 = &MusicLevelSet2; // 0x87E754
	SpeechLevelSet2.Init();
	SpeechLevels2 = &SpeechLevelSet2; // 0x87E750
	PausedLevelSet.Init();
	SessionClass::PausedLevels = &PausedLevelSet; // 0x87E758

	if (enable != 0) {
		StartMixer();            // 0x402940
		OpenDriver(StartDriver); // 0x402AF0, the driver in ECX (0x816514); the node is not kept
		AudioSampleData format;
		format.Clear();          // 0x4085A0
		format.Data = 4;         // +0x00
		format.Format = 0;       // +0x04  PCM
		format.SampleRate = 0x5622; // +0x08  22,050
		format.NumChannels = 2;  // +0x0C
		format.BytesPerSample = 2; // +0x10
		format.UpdateByteRate(); // 0x4085B0
		Device = AudioDeviceTag::Create(-1, &format); // 0x402C70; 0x87E728
		if (Device == nullptr || Device->AddNewChannels(16) != 16) { // 0x403530, the count in EDX
			enable = 0;
		} else {
			DeviceLevels = &Device->Levels; // +0x68
			bool exists = false;
			{
				CCFileClass file("AUDIOMD.MIX"); // 0x4739F0; 0x816280
				exists = file.Exists(false);      // slot 5
			} // ~CCFileClass: 0x43AE50, 0x431B80
			// operator new (0x7C8E17) of 0x28 bytes; null leaves AudioMix
			// null.
			AudioMix = new (std::nothrow) MixFileClass(exists ? "AUDIOMD.MIX" : "AUDIO.MIX",
				&MixFileClass::ArchiveKey); // 0x5B3C20; 0x816274; 0x886980; 0x87E734
			SoundIndex = AudioIDXData::Create("audio", nullptr); // 0x4011C0; 0x81626C; 0x87E724
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 loose audio files (0.1): the game
				// directory's WAV files.
				Library::Gamma1::Add_Loose_Samples(SoundIndex);
			}
			if (SoundIndex == nullptr) {
				enable = 0;
			}
		}
	}
	AudioStream::StartService(); // 0x407550
	if (StartSoundSystem(Device, SoundIndex) == 0) { // 0x403ED0, the device in ECX, the index in EDX
		enable = 0;
	}
	VoxClass::Init();            // 0x752290
	VoxClass::InitTauntStream(); // 0x752AD0
	SoundStarted = enable;       // 0x87E72C
	return 1;
}

// gamemd 0x406DE0 Audio::OpenDevice() (?)
int Audio::OpenDevice()
{
	OpenDriver(StartDriver); // 0x402AF0, the driver in ECX (0x816514); the node is not kept
	AudioSampleData format;
	format.Clear();             // 0x4085A0
	format.SampleRate = 0x5622; // +0x08  22,050
	format.Format = 0;          // +0x04  PCM
	format.NumChannels = 2;     // +0x0C
	format.BytesPerSample = 2;  // +0x10
	format.Data = 4;            // +0x00
	format.UpdateByteRate();    // 0x4085B0
	Device = AudioDeviceTag::Create(-1, &format); // 0x402C70; 0x87E728
	if (Device != nullptr && Device->AddNewChannels(16) == 16) { // 0x403530, the count in EDX
		return 1;
	}
	return 0;
}

// gamemd 0x406E60 Audio::CloseDevice() (?)
void Audio::CloseDevice()
{
	if (Device != nullptr) { // 0x87E728
		Device->Close(); // 0x4033C0
		Device = nullptr;
	}
}
