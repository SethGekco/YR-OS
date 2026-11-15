// The sound events' start and shutdown (wave 18, lower range).

#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "runtime/debuglog.h"

#include <algorithm>

AudioLevelsTag AudioEventTag::SharedLevels; // 0x87E1B8

// gamemd 0x403ED0 Audio::StartSoundSystem(AudioDeviceTag *, AudioIDXData *) (?)
int Audio::StartSoundSystem(AudioDeviceTag * device, AudioIDXData * index)
{
	// The device arrives in ECX, the index in EDX.
	AudioEventTag::List.InitHead();      // 0x87E180; 0x4072C0
	AudioEventClassTag::List.InitHead(); // 0x87E250
	AudioIDXData::Instance = index;      // 0x87E294
	AudioEventTag::EventDevice = device; // 0x87E29C
	AudioEventTag::SharedLevels.Init();  // 0x87E1B8; 0x401000
	AudioEventTag::Peak = 0;             // 0x87E290
	AudioEventTag::Count = 0;            // 0x87E28C
	AudioController::SystemStarted = 1;  // 0x87E2A0
	AudioEventTag::Enabled = 1;          // 0x816108
	if (AudioIDXData::Instance != nullptr) {
		AudioSampleCacheTag::Instance = AudioSampleCacheTag::Create(AudioIDXData::Instance, 0x100000, 200, 0x2000); // 0x87E298
		// 300 blocks of 0x280 bytes; here no smaller than the host's event.
		unsigned const block = static_cast<unsigned>(std::max<std::size_t>(0x280, sizeof(AudioEventTag)));
		AudioEventTag::Pool = AudioPoolTag::Create(300, block); // 0x87E2A8; 0x4074D0
		Debug::Log("event mempool size = %d\n", 0x2EE00); // the executable's constant, 300 x 0x280
	}
	if (AudioSampleCacheTag::Instance != nullptr && AudioIDXData::Instance != nullptr
		&& AudioEventTag::EventDevice != nullptr && AudioEventTag::Pool != nullptr) {
		AudioEventTag::Ready = 1; // 0x87E2A4
		return 1;
	}
	return 0;
}

// gamemd 0x403FA0 Audio::StopSoundSystem() (?)
void Audio::StopSoundSystem()
{
	// The executable has AudioEventTag::DestroyAll here in line, then a
	// pass that takes the stopped events (flag 1) out of the ring and gives
	// their blocks back as AudioEventTag::Create does: the ring is empty
	// by then, so it does nothing.
	AudioEventTag::DestroyAll();
	for (AudioListNode * node = AudioListNode::First(&AudioEventClassTag::List); node != nullptr;
		node = AudioListNode::First(&AudioEventClassTag::List)) { // 0x4073C0
		node->Remove(); // 0x407450
		delete static_cast<AudioEventClassTag *>(node); // 0x7C8B3D
	}
	if (AudioSampleCacheTag::Instance != nullptr) { // 0x87E298
		AudioSampleCacheTag::Instance->Destroy(); // 0x401B00
		AudioSampleCacheTag::Instance = nullptr;
	}
	if (AudioEventTag::Pool != nullptr) { // 0x87E2A8
		AudioPoolTag::Destroy(AudioEventTag::Pool); // 0x407510
		AudioEventTag::Pool = nullptr;
	}
	AudioEventTag::Ready = 0;           // 0x87E2A4
	AudioController::SystemStarted = 0; // 0x87E2A0
}
