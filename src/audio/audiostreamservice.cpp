// The stream service (wave 20a): its thread started and stopped
// (0x407550, 0x407780), the thread itself (0x407680, from the
// disassembly), and the sound system's shutdown (0x406D40).

#include "platform/systemcall.h"
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "runtime/debuglog.h"

AudioStream::ServiceBlock AudioStream::ServiceState; // 0x87E770
void * AudioStream::ServiceThread = nullptr;         // 0x87E7F0
unsigned AudioStream::ServiceThreadID = 0;           // 0x87E7F4
int AudioStream::ServiceRunning = 0;                 // 0x87E820

// gamemd 0x407550 AudioStream::StartService() (?)
int AudioStream::StartService()
{
	List.InitHead(); // 0x87E810; 0x4072C0
	// InitializeCriticalSection (0x7E11F4) of 0x87E7F8: left out, one
	// thread here.
	ServiceState.StopRequest = 0; // 0x87E770
	ServiceState.Stopped = 0;     // 0x87E778
	ServiceState.Started = 0;     // 0x87E788
	ServiceState.Interval = 1000; // 0x87E780 (its high word 0x87E784 0)
	ServiceState.Rounds = 0;      // 0x87E774
	ServiceState.Timing.Init();   // 0x87E790; 0x403820
	ServiceState.Timing.Set_Interval(ServiceState.Interval);       // 0x403870
	ServiceState.Timing.Set_Threshold(ServiceState.Interval * 4);  // __allmul; 0x4038A0
	ServiceState.Timing.Set_Peak_Limit(ServiceState.Interval * 4); // 0x4038C0
	ServiceThread = Platform::Thread_Create(0x1000, Service_Thread, &ServiceState, 0, &ServiceThreadID); // 0x7E11F8
	if (ServiceThread == nullptr) {
		return 0;
	}
	if (Platform::Thread_SetPriority(ServiceThread, 2) == 0) { // 0x7E11FC
		// GetLastError (0x7E1200) and FormatMessageA (0x7E1204) into 1,024
		// bytes for "Unable to change the priority of ..." (0x81628C); the
		// line goes to the debug log, compiled out (0x4068E0). The system's
		// message text is not reproduced.
		Debug::Log("Unable to change the priority of the Streamer Thread - %s\n", ""); // 0x81628C
	}
	ServiceRunning = 1; // 0x87E820
	ListReady = 1;      // 0x87E81C
	return 1;
}

// gamemd 0x407680 AudioStream::Service_Thread(void *) (?)
unsigned OPENYR_CALLBACK AudioStream::Service_Thread(void * parameter)
{
	ServiceBlock * const block = static_cast<ServiceBlock *>(parameter);
	block->Started = 1; // +0x18
	block->Stopped = 0; // +0x08
	if (block->StopRequest != 0) {
		block->Stopped = 1; // the 1 still in EAX
		return 0;
	}
	do {
		block->Timing.Update(Game::AudioGetTime()); // 0x4093B0, 0x403920
		// EnterCriticalSection (0x7E11E8) of 0x87E7F8: left out.
		AudioListNode * entry = AudioListNode::First(&List); // 0x87E810; 0x4073C0
		while (entry != nullptr) {
			AudioStream * const stream = static_cast<AudioStream *>(entry);
			if ((stream->Flags & 4) != 0) { // +0x0C
				// The section is entered once more around the read.
				int moved = 0;
				Unsorted::IsReadingAudioFile = true; // 0xB04BEC
				int const result = stream->In->Transfer(stream->File, stream->DataLeft, &moved); // +0x34, +0x7C, +0x9C; 0x408F80
				Unsorted::IsReadingAudioFile = false;
				stream->DataLeft -= moved;
				if (stream->DataLeft <= 0 || result == 2 || result == 0) {
					stream->Flags &= ~4u;
				}
			}
			entry = AudioListNode::Next_(entry); // 0x4073E0
		}
		// LeaveCriticalSection (0x7E11EC): left out.
		Platform::Sleep_For(static_cast<unsigned>(block->Interval)); // 0x7E11F0, the low word
		++block->Rounds; // +0x04
	} while (block->StopRequest == 0);
	block->Stopped = 1;
	return 0;
}

// gamemd 0x407780 AudioStream::StopService() (?)
void AudioStream::StopService()
{
	if (ListReady == 0) { // 0x87E81C
		return;
	}
	if (ServiceRunning != 0) { // 0x87E820
		ServiceState.StopRequest = 1; // 0x87E770
		while (ServiceState.Stopped == 0) { // 0x87E778, read anew each time round
			Platform::Sleep_For(0); // 0x7E11F0
		}
		Platform::Thread_Wait(ServiceThread, 5000); // 0x7E11DC
		Platform::Thread_Close(ServiceThread);      // 0x7E11E0
		ServiceRunning = 0;
	}
	AudioListNode * entry = AudioListNode::First(&List); // 0x87E810
	while (entry != nullptr) {
		AudioStream * const stream = static_cast<AudioStream *>(entry);
		if (stream->Busy == 0 && stream->Channel != nullptr) { // +0x88, +0x14
			// Inside the critical section in the executable.
			stream->Channel->Halt(); // 0x4025B0
		}
		stream->Destroy(); // 0x407A90, which takes it out of List
		entry = AudioListNode::First(&List);
	}
	// DeleteCriticalSection (0x7E11E4) of 0x87E7F8: left out.
	ListReady = 0;
}

// gamemd 0x406D40 Audio::ShutDown() (?)
void Audio::ShutDown()
{
	if (Device != nullptr) { // 0x87E728
		Device->HaltChannels(1); // 0x403730, the group in EDX
	}
	AudioEventTag::DestroyAll();          // 0x404E70
	AudioStream::HaltAll();               // 0x4081A0
	VoxClass::Shutdown();                 // 0x752340
	VoxClass::ShutdownTauntStream();      // 0x752B40
	StopSoundSystem();                    // 0x403FA0
	AudioStream::StopService();           // 0x407780
	if (SoundIndex != nullptr) { // 0x87E724
		delete SoundIndex; // 0x401580 (which frees the object itself)
		SoundIndex = nullptr;
	}
	if (AudioMix != nullptr) { // 0x87E734
		delete AudioMix; // slot 0 with 1
		AudioMix = nullptr;
	}
	if (ThemeMix != nullptr) { // 0x87E738
		delete ThemeMix; // slot 0 with 1
		ThemeMix = nullptr;
	}
	if (Device != nullptr) {
		Device->Close(); // 0x4033C0, which frees the device
		Device = nullptr;
	}
	StopMixer(); // 0x402990, a tail jump
}
