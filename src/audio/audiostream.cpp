#include "audio/audiostream.h"

#include "audio/audiocontroller.h"

#include <cstring>

AudioStream * AudioStream::Instance = nullptr; // 0xB1D4D8

// gamemd 0x407F40 AudioStream::Halt() (?)
void AudioStream::Halt()
{
	if (Busy == 0 && Channel != nullptr) {
		// EnterCriticalSection(0x87E7F8) .. LeaveCriticalSection around
		// the call in the executable.
		Channel->Halt();
	}
}

// gamemd 0x408070 AudioStream::IsPlaying() const (?)
unsigned AudioStream::IsPlaying() const
{
	return Flags & 1;
}

// gamemd 0x4080C0 AudioStream::FadeOut() (?)
void AudioStream::FadeOut()
{
	Channel->Volume.Fade(0);
}

// gamemd 0x4080D0 AudioStream::IsFading() const (?)
int AudioStream::IsFading() const
{
	if ((Flags & 1) != 0 && Channel->Volume.Current != Channel->Volume.Target) {
		return 1;
	}
	return 0;
}

// gamemd 0x407B40 AudioStream::SetChannel94(int) (?)
void AudioStream::SetChannel94(int value)
{
	Channel->unknown_94 = value;
}

// gamemd 0x407B50 AudioStream::SetChannel9C(int) (?)
void AudioStream::SetChannel9C(int value)
{
	Channel->unknown_9C = value;
}

// gamemd 0x408080 AudioStream::SetName(char const *) (?)
void AudioStream::SetName(char const * name)
{
	std::strncpy(Name, name, 0x50);
	Name[0x4F] = '\0';
}

// gamemd 0x408140 AudioStream::GetValue20() const (?)
long long AudioStream::GetValue20() const
{
	return unknown_20;
}

// gamemd 0x407FB0 AudioStream::Pause() (?)
void AudioStream::Pause()
{
	if (PauseCount == 0 && Channel != nullptr) {
		// (Inside the mixer's critical section, 0x87E7F8.)
		Channel->Pause();
		if ((Flags & 1) != 0) {
			Flags = (Flags & ~1u) | 2;
		}
	}
	++PauseCount;
}

// gamemd 0x408000 AudioStream::Resume() (?)
void AudioStream::Resume()
{
	if (PauseCount == 0) {
		return;
	}
	--PauseCount;
	if (PauseCount < 0) {
		PauseCount = 0;
	}
	if (PauseCount == 0 && Channel != nullptr) {
		// (Inside the mixer's critical section, 0x87E7F8.)
		if ((Flags & 2) != 0) {
			Flags = (Flags & ~2u) | 1;
		}
		Channel->Resume();
	}
}
