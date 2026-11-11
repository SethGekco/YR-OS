#pragma once

struct AudioChannelTag;

// A sound streamed from a file: the music and the spoken announcements
// (YRpp Audio.h, class AudioStream; the one the announcer speaks through is
// AudioStream::Instance, the theme player holds its own at ThemeClass
// +0x2C). YRpp declares only PlayWAV; the fields the converted functions
// touch are declared here with their original offsets, named by what the
// code does with them (?).
class AudioStream
{
public:
	// (?) Halts the stream's channel (AudioChannelTag::Halt) unless the
	// stream is busy (the count at +0x88) or has no channel. The
	// executable does it inside the mixer's critical section (0x87E7F8),
	// which this single-threaded model leaves out. Named by behavior.
	void Halt();

	// (?) One more pause: the first one pauses the channel
	// (AudioChannelTag::Pause; nothing without a channel) and turns flag 1
	// into flag 2. Named by behavior.
	void Pause();

	// (?) One pause less (never below none): the last one turns flag 2
	// back into flag 1 and resumes the channel (AudioChannelTag::Resume;
	// nothing without a channel). Named by behavior.
	void Resume();

	// (?) Flag 1: the stream is playing (PlayWAV sets it, a pause turns
	// it into flag 2). Answers 0 or 1. Named by behavior.
	unsigned IsPlaying() const;

	// (?) Lets the channel's level fade to 0 (VolumeStruct::Fade on the
	// channel's Volume). The channel is not checked for null. Named by
	// behavior.
	void FadeOut();

	// (?) Whether a playing stream's level is still on its way (the
	// channel's Volume has not reached its target). 0 or 1; the channel is
	// read only when flag 1 is set. Named by behavior.
	int IsFading() const;

	// (?) Stores `value` in the channel's words at +0x94 and +0x9C (the
	// value arrives in EDX). Named by behavior.
	void SetChannel94(int value);
	void SetChannel9C(int value);

	// (?) Copies up to 0x50 characters of `name` into Name (strncpy: the
	// rest is zero-filled) and ends the buffer's last byte with NUL. Named
	// by behavior.
	void SetName(char const * name);

	// (?) The 64-bit number at +0x20. Named by behavior.
	long long GetValue20() const;

	// The announcer's stream (YRpp AudioStream::Instance, the pointer at
	// 0xB1D4D8).
	static AudioStream * Instance;

	unsigned Flags = 0;                  // +0x0C  (?) 1: playing, 2: paused while playing
	AudioChannelTag * Channel = nullptr; // +0x14  (?) the mixer channel it plays through
	long long unknown_20 = 0;            // +0x20
	int PauseCount = 0;                  // +0x80  (?)
	int Busy = 0;                        // +0x88  (?) Halt does nothing while it is not 0
	char Name[0x50] = {};                // +0xA4  (?) SetName's copy
};
