// The announcer's playing side: its two streams, PlayNext / PlayIndex /
// Play, the [DialogList] reader and the saved-game markers; and the tracked
// sounds' part of a saved game (wave 10a, audio).
// VERIFIES 0x752290 (VoxClass::Init)
// VERIFIES 0x752340 (VoxClass::Shutdown)
// VERIFIES 0x752AD0 (VoxClass::InitTauntStream)
// VERIFIES 0x752B40 (VoxClass::ShutdownTauntStream)
// VERIFIES 0x752B70 (VoxClass::PlayTaunt)
// VERIFIES 0x7531A0 (VoxClass::DeleteAll)
// VERIFIES 0x752760 (VoxClass::PlayNext)
// VERIFIES 0x752480 (VoxClass::PlayIndex)
// VERIFIES 0x752700 (VoxClass::Play)
// VERIFIES 0x7529E0 (VoxClass::IsBusy)
// VERIFIES 0x753000 (VoxClass::ReadDialogList)
// VERIFIES 0x7533B0 (VoxClass::Save)
// VERIFIES 0x7533F0 (VoxClass::Load)
// VERIFIES 0x752AB0 (VoxClass::SetVolumeLevel)
// VERIFIES 0x751620 (VocClass::SaveTracked)
//
// Expected values by hand from the disassembly. The test writes and
// removes small .WAV files in its working directory (the announcements
// whose Allied file name is "w10yeva1" can be played, the others cannot;
// the taunt files are named with the executable's backslash, which is an
// ordinary character of a file name here).
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "platform/com.h"
#include "runtime/straw.h"
#include "theme/themeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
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

unsigned long long now = 0;

unsigned long long Clock()
{
	return now;
}

int stops = 0;
int starts = 0;

void DriverStop(AudioChannelTag * channel)
{
	++stops;
	channel->Flags &= ~5u; // what the device does
}
void DriverLock(AudioChannelTag *) {}
void DriverUnlock(AudioChannelTag *) {}
int DriverStart(AudioChannelTag *)
{
	++starts;
	return 0;
}
void DriverPause(AudioChannelTag *) {}
void DriverResume(AudioChannelTag *) {}

AudioDriverTag driver;
AudioDeviceTag device;
AudioChannelTag channels[2];
AudioLevelsTag speech;
AudioLevelsTag speech2;

void SetUp()
{
	driver.Stop = DriverStop;
	driver.Lock = DriverLock;
	driver.Unlock = DriverUnlock;
	driver.Start = DriverStart;
	driver.Pause = DriverPause;
	driver.Resume = DriverResume;
	device.Channels.InitHead();
	device.Levels.Init();
	for (AudioChannelTag & channel : channels) {
		channel.Driver = &driver;
		channel.Device = &device;
		channel.Group = 1;
		channel.ChunkTime = 250;
		channel.AheadTime = 100;
		channel.Levels.Init();
		device.Channels.AddTail(&channel);
	}
	AudioStream::List.InitHead();
	Audio::StreamInterval = 1000;
	Audio::Device = &device;
	Audio::SpeechLevels = &speech;
	Audio::SpeechLevels2 = &speech2;
}

void Put16(std::vector<unsigned char> & bytes, unsigned value)
{
	bytes.push_back(static_cast<unsigned char>(value));
	bytes.push_back(static_cast<unsigned char>(value >> 8));
}

void Put32(std::vector<unsigned char> & bytes, unsigned value)
{
	Put16(bytes, value & 0xFFFF);
	Put16(bytes, value >> 16);
}

// An 8-bit mono PCM file at 1000 samples a second with 600 data bytes.
bool WriteWav(char const * name)
{
	std::vector<unsigned char> bytes;
	bytes.insert(bytes.end(), {'R', 'I', 'F', 'F'});
	Put32(bytes, 0);
	bytes.insert(bytes.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
	Put32(bytes, 16);
	Put16(bytes, 1);
	Put16(bytes, 1);
	Put32(bytes, 1000);
	Put32(bytes, 1000);
	Put16(bytes, 1);
	Put16(bytes, 8);
	bytes.insert(bytes.end(), {'d', 'a', 't', 'a'});
	Put32(bytes, 600);
	bytes.insert(bytes.end(), 600, 0x80);
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		return false;
	}
	std::size_t const written = std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
	return written == bytes.size();
}

bool IsHead(AudioListNode const & head)
{
	return head.Next == &head && head.Prev == &head && head.Key == reinterpret_cast<std::uintptr_t>(&head);
}

bool AllEmpty()
{
	if (VoxClass::QueuedInterrupts.Count() != 0 || VoxClass::Criticals.Count() != 0 || VoxClass::Reserved != nullptr) {
		return false;
	}
	for (AudioListNode & queue : VoxClass::PriorityQueues) {
		if (queue.Count() != 0) {
			return false;
		}
	}
	return true;
}

// Ends what the stream plays, as the device would, and lets the delay
// pass.
void EndSpeech()
{
	VoxClass::Stream->Halt();
	now += 501;
}

constexpr int Standard = static_cast<int>(VoxType::Standard);
constexpr int Queue = static_cast<int>(VoxType::Queue);
constexpr int Interrupt = static_cast<int>(VoxType::Interrupt);
constexpr int QueuedInterrupt = static_cast<int>(VoxType::QueuedInterrupt);

void TestStreams()
{
	AudioChannelTag & first = channels[0];
	AudioChannelTag & second = channels[1];

	// Init without a device: the queues are set up, no stream.
	Audio::Device = nullptr;
	VoxClass::DisableCount = 3;
	VoxClass::PauseCount = 2;
	VoxClass::QueuesReady = 0;
	Check("Init: no device, no stream", !VoxClass::Init() && VoxClass::Stream == nullptr);
	Check("Init: the counts start over, the queues are ready", VoxClass::DisableCount == 0 && VoxClass::PauseCount == 0
		&& VoxClass::QueuesReady == 1 && VoxClass::Reserved == nullptr && IsHead(VoxClass::QueuedInterrupts)
		&& IsHead(VoxClass::Criticals) && IsHead(VoxClass::PriorityQueues[0]) && IsHead(VoxClass::PriorityQueues[3]));
	Audio::Device = &device;

	Check("Init: with a device", VoxClass::Init() && VoxClass::Stream != nullptr);
	AudioStream * const stream = VoxClass::Stream;
	if (stream == nullptr) {
		return;
	}
	Check("Init: the announcer's stream", std::strcmp(stream->Name, "EVA Stream") == 0 && stream->Channel == &first
		&& stream->BufferTime == 7000 && first.Group == 0x1000);
	Check("Init: the two speech level sets", first.unknown_94 == reinterpret_cast<std::intptr_t>(&speech)
		&& first.unknown_9C == reinterpret_cast<std::intptr_t>(&speech2));
	// Again: the stream is kept, named and given its levels again.
	stream->Name[0] = 'x';
	first.unknown_94 = 0;
	VoxClass::DisableCount = 1;
	Check("Init: an existing stream is kept", VoxClass::Init() && VoxClass::Stream == stream && stream->Name[0] == 'E'
		&& first.unknown_94 == reinterpret_cast<std::intptr_t>(&speech) && VoxClass::DisableCount == 0
		&& AudioStream::List.Count() == 1);

	// The taunt stream. Quirk: the announcer's stream gets the level
	// sets again, the taunt stream none.
	first.unknown_94 = 0;
	first.unknown_9C = 0;
	VoxClass::TauntsOff = 5;
	Check("InitTauntStream: made", VoxClass::InitTauntStream() && AudioStream::Instance != nullptr);
	AudioStream * const taunts = AudioStream::Instance;
	if (taunts == nullptr) {
		return;
	}
	Check("InitTauntStream: the taunt stream", std::strcmp(taunts->Name, "Taunt Stream") == 0 && taunts->Channel == &second
		&& taunts->BufferTime == 7000 && VoxClass::TauntsOff == 0);
	Check("InitTauntStream: the levels go to the announcer's stream", first.unknown_94 == reinterpret_cast<std::intptr_t>(&speech)
		&& first.unknown_9C == reinterpret_cast<std::intptr_t>(&speech2) && second.unknown_94 == 0 && second.unknown_9C == 0);
	taunts->Name[0] = 'x';
	Check("InitTauntStream: an existing stream is kept", VoxClass::InitTauntStream() && AudioStream::Instance == taunts
		&& taunts->Name[0] == 'T' && AudioStream::List.Count() == 2);

	// Shutdown of each.
	second.Flags = 9;
	stops = 0;
	VoxClass::ShutdownTauntStream();
	Check("ShutdownTauntStream: halted, destroyed, forgotten", AudioStream::Instance == nullptr && stops == 1 && second.Group == 1
		&& second.Flags == 0 && second.Event == nullptr && AudioStream::List.Count() == 1);
	VoxClass::ShutdownTauntStream();
	Check("ShutdownTauntStream: nothing without one", stops == 1);
	// Without a device and a stream nothing is made, and taunts stay off.
	Audio::Device = nullptr;
	VoxClass::TauntsOff = 5;
	Check("InitTauntStream: no device", !VoxClass::InitTauntStream() && AudioStream::Instance == nullptr && VoxClass::TauntsOff == 5);
	Audio::Device = &device;

	VoxClass * const vox = new VoxClass("EVA_Shut");
	VoxClass::Enqueue(vox, Queue, 2);
	first.Flags = 9;
	stops = 0;
	VoxClass::Shutdown();
	Check("Shutdown: the queues are cleared", AllEmpty() && vox->State == VoxClass::Idle);
	Check("Shutdown: the stream is halted, destroyed, forgotten", VoxClass::Stream == nullptr && stops == 1 && first.Group == 1
		&& first.Flags == 0 && AudioStream::List.Count() == 0);
	VoxClass::Shutdown();
	Check("Shutdown: nothing without a stream", stops == 1);
	// The taunt stream without an announcer's stream: nothing to give the
	// level sets to.
	Check("InitTauntStream: no announcer's stream", VoxClass::InitTauntStream() && AudioStream::Instance != nullptr
		&& AudioStream::Instance->Channel == &first && first.unknown_94 == 0);
	VoxClass::ShutdownTauntStream();
	delete vox;
}

void TestPlaying()
{
	char const * const fileName = "w10yeva1.WAV";
	Check("the test file is written", WriteWav(fileName));

	VoxClass * const a = new VoxClass("EVA_A"); // Standard, Normal
	VoxClass * const b = new VoxClass("EVA_B"); // no file
	VoxClass * const c = new VoxClass("EVA_C"); // Queue, Important
	VoxClass * const d = new VoxClass("EVA_D");
	VoxClass * const e = new VoxClass("EVA_E");
	for (VoxClass * vox : {a, c, d, e}) {
		std::strcpy(vox->Allied, "w10yeva1");
	}
	std::strcpy(b->Allied, "w10yeva2");
	c->Type = VoxType::Queue;
	c->Priority = VoxPriority::Important;
	VoxClass::EVAIndex = 0;
	bool const savedMusicOff = ThemeClass::MusicOff;
	ThemeClass::MusicOff = false;

	// Without a stream nothing is asked for and nothing is busy.
	VoxClass::Stream = nullptr;
	VoxClass::QueuesReady = 1;
	for (AudioListNode & queue : VoxClass::PriorityQueues) {
		queue.InitHead();
	}
	VoxClass::Criticals.InitHead();
	VoxClass::QueuedInterrupts.InitHead();
	VoxClass::PlayIndex(0);
	VoxClass::Play("EVA_A");
	Check("PlayIndex / Play: nothing without a stream", AllEmpty() && a->State == VoxClass::Idle);
	VoxClass::Enqueue(a, Queue, 1);
	VoxClass::PlayNext();
	Check("PlayNext / IsBusy: nothing without a stream", !VoxClass::IsBusy() && VoxClass::PriorityQueues[1].Count() == 1);
	VoxClass::ClearQueues();

	Check("the announcer starts", VoxClass::Init());
	AudioStream * const stream = VoxClass::Stream;
	if (stream == nullptr) {
		return;
	}
	now = 10000;
	VoxClass::Delay = 0;
	VoxClass::Current = nullptr;
	Check("IsBusy: an idle announcer", !VoxClass::IsBusy());

	// What keeps PlayNext from starting anything.
	VoxClass::Enqueue(a, Queue, 1);
	ThemeClass::MusicOff = true;
	VoxClass::PlayNext();
	Check("PlayNext: the switch at 0xA8ED64", VoxClass::Current == nullptr && VoxClass::PriorityQueues[1].Count() == 1);
	ThemeClass::MusicOff = false;
	Audio::Device = nullptr;
	VoxClass::PlayNext();
	Check("PlayNext: no sound device", VoxClass::Current == nullptr && VoxClass::PriorityQueues[1].Count() == 1);
	Audio::Device = &device;
	stream->Flags = 1;
	VoxClass::PlayNext();
	Check("PlayNext: the stream is playing", VoxClass::Current == nullptr && VoxClass::PriorityQueues[1].Count() == 1);
	stream->Flags = 0;
	stream->unknown_20 = 9000;
	VoxClass::Delay = 1000;
	VoxClass::PlayNext();
	Check("PlayNext: the delay has only just passed", VoxClass::Current == nullptr && VoxClass::PriorityQueues[1].Count() == 1);
	VoxClass::PauseCount = 1;
	now = 10001;
	VoxClass::PlayNext();
	Check("PlayNext: paused", VoxClass::Current == nullptr && VoxClass::PriorityQueues[1].Count() == 1);
	Check("IsBusy: a request waits", VoxClass::IsBusy());
	VoxClass::PauseCount = 0;

	// The order: queued interrupts, criticals, the reserved request,
	// then the priority queues from Critical down. `a` waits at Normal.
	VoxClass::Enqueue(c, Queue, 3);
	VoxClass::Enqueue(b, Standard, 1);        // the reserved request
	VoxClass::Enqueue(d, Standard, 3);        // critical
	VoxClass::Enqueue(e, QueuedInterrupt, 0);
	VoxQueueNode * const reserved = VoxClass::Reserved;
	Check("the requests wait", reserved != nullptr && reserved->Vox == b && VoxClass::Criticals.Count() == 1
		&& VoxClass::QueuedInterrupts.Count() == 1 && VoxClass::PriorityQueues[3].Count() == 1);
	starts = 0;
	VoxClass::PlayNext();
	Check("PlayNext: a queued interrupt first", VoxClass::Current == e && e->State == VoxClass::Playing
		&& VoxClass::CurrentType == QueuedInterrupt && VoxClass::CurrentPriority == 0 && VoxClass::Delay == 500 && starts == 1
		&& VoxClass::QueuedInterrupts.Count() == 0);
	Check("PlayNext: the stream plays the file", stream->IsPlaying() == 1 && stream->DataSize == 600 && stream->File != nullptr);
	// Quirk: the reserved request is freed, its announcement stays
	// Waiting.
	Check("PlayNext: a queued interrupt frees the reserved request", VoxClass::Reserved == nullptr && b->State == VoxClass::Waiting);
	b->State = VoxClass::Idle;
	VoxClass::PlayNext();
	Check("PlayNext: nothing while the stream plays", VoxClass::Current == e && starts == 1 && VoxClass::Criticals.Count() == 1);
	Check("IsBusy: the stream plays", VoxClass::IsBusy());

	EndSpeech();
	VoxClass::Enqueue(b, Standard, 1); // refused: a critical request waits
	Check("Enqueue: no reserved request while a critical one waits", VoxClass::Reserved == nullptr && b->State == VoxClass::Idle);
	VoxClass::PlayNext();
	Check("PlayNext: then a critical request", VoxClass::Current == d && d->State == VoxClass::Playing && e->State == VoxClass::Idle
		&& VoxClass::CurrentType == Standard && VoxClass::CurrentPriority == 3 && starts == 2 && VoxClass::Criticals.Count() == 0);

	// The reserved request next; its file does not exist, so it is
	// dropped and nothing is current.
	EndSpeech();
	VoxClass::Enqueue(b, Standard, 1);
	Check("Enqueue: the reserved request", VoxClass::Reserved != nullptr && b->State == VoxClass::Waiting);
	VoxClass::PlayNext();
	Check("PlayNext: then the reserved request, whose file is missing", VoxClass::Reserved == nullptr && b->State == VoxClass::Idle
		&& VoxClass::Current == nullptr && d->State == VoxClass::Idle && starts == 2 && stream->IsPlaying() == 0);
	Check("PlayNext: the other requests still wait", VoxClass::PriorityQueues[3].Count() == 1
		&& VoxClass::PriorityQueues[1].Count() == 1);
	// The stream did not start, so its clock and the delay stand: the
	// next call goes on at once.
	VoxClass::PlayNext();
	Check("PlayNext: then the highest priority queue", VoxClass::Current == c && VoxClass::CurrentType == Queue
		&& VoxClass::CurrentPriority == 3 && starts == 3 && VoxClass::PriorityQueues[3].Count() == 0);
	EndSpeech();
	VoxClass::PlayNext();
	Check("PlayNext: then the lower ones", VoxClass::Current == a && VoxClass::CurrentPriority == 1 && c->State == VoxClass::Idle
		&& starts == 4 && AllEmpty());
	EndSpeech();
	VoxClass::PlayNext();
	Check("PlayNext: nothing left, nothing current", VoxClass::Current == nullptr && a->State == VoxClass::Idle && starts == 4);
	Check("IsBusy: all said", !VoxClass::IsBusy());

	// PlayIndex.
	now += 1000;
	VoxClass::PlayIndex(-1);
	VoxClass::PlayIndex(VoxClass::Array.Count);
	Check("PlayIndex: an index outside the array", AllEmpty() && VoxClass::Current == nullptr);
	VoxClass::DisableCount = 1;
	VoxClass::PlayIndex(0);
	Check("PlayIndex: disabled", AllEmpty() && VoxClass::Current == nullptr);
	VoxClass::DisableCount = 0;
	// The announcement's own type and priority: Standard at Normal is
	// the reserved request, which PlayNext starts at once.
	VoxClass::PlayIndex(0);
	Check("PlayIndex: the announcement's own type and priority", VoxClass::Current == a && VoxClass::CurrentType == Standard
		&& VoxClass::CurrentPriority == 1 && VoxClass::Reserved == nullptr && starts == 5);
	VoxClass::PlayIndex(0);
	Check("PlayIndex: nothing for the announcement being spoken", AllEmpty() && starts == 5);
	// c is a Queue announcement at Important; it waits while a speaks.
	VoxClass::PlayIndex(2);
	Check("PlayIndex: queued behind the speaker", VoxClass::PriorityQueues[2].Count() == 1 && c->State == VoxClass::Waiting
		&& VoxClass::Current == a);
	VoxClass::PlayIndex(2);
	Check("PlayIndex: not queued twice with the same type", VoxClass::PriorityQueues[2].Count() == 1);
	VoxClass::PlayIndex(2, QueuedInterrupt, -1);
	Check("PlayIndex: queued again with another type", VoxClass::PriorityQueues[2].Count() == 1
		&& VoxClass::QueuedInterrupts.Count() == 1);
	VoxClass::PlayIndex(3, Queue, 0);
	Check("PlayIndex: a type and a priority given", VoxClass::PriorityQueues[0].Count() == 1 && d->State == VoxClass::Waiting);

	// An Interrupt while something is spoken: the speaker is stopped and
	// every queue cleared; the interrupt itself waits (at Critical here)
	// until the clock moves on, because the delay is 0 and the stream
	// stopped just now.
	stops = 0;
	VoxClass::PlayIndex(4, Interrupt, 3);
	Check("PlayIndex: an interrupt stops the speaker", VoxClass::Current == nullptr && a->State == VoxClass::Idle && stops == 1
		&& stream->IsPlaying() == 0 && VoxClass::Delay == 0);
	Check("PlayIndex: an interrupt clears the queues", VoxClass::PriorityQueues[2].Count() == 0
		&& VoxClass::PriorityQueues[0].Count() == 0 && VoxClass::QueuedInterrupts.Count() == 0 && c->State == VoxClass::Idle
		&& d->State == VoxClass::Idle);
	Check("PlayIndex: the interrupt waits its turn", VoxClass::Criticals.Count() == 1 && e->State == VoxClass::Waiting
		&& starts == 5);
	now += 1;
	VoxClass::PlayNext();
	Check("PlayNext: the interrupt speaks", VoxClass::Current == e && VoxClass::CurrentType == Interrupt
		&& VoxClass::CurrentPriority == 3 && starts == 6);
	// An Interrupt with nothing being spoken stops nothing.
	EndSpeech();
	VoxClass::PlayNext();
	Check("the announcer is silent again", VoxClass::Current == nullptr);
	VoxClass::Enqueue(c, Queue, 2);
	stops = 0;
	now += 1000;
	VoxClass::PlayIndex(3, Interrupt, 1);
	Check("PlayIndex: an interrupt with nothing spoken", stops == 0 && VoxClass::PriorityQueues[2].Count() == 1
		&& VoxClass::Current == d && VoxClass::CurrentType == Interrupt && VoxClass::CurrentPriority == 1 && starts == 7);

	// Play.
	EndSpeech();
	VoxClass::PlayNext(); // c, which waited
	Check("PlayNext: the queued one", VoxClass::Current == c && starts == 8);
	VoxClass::Play(nullptr);
	VoxClass::Play("EVA_None");
	Check("Play: no name, an unknown name", AllEmpty());
	VoxClass::Play("eva_a", Queue, 0);
	Check("Play: by name, without case", VoxClass::PriorityQueues[0].Count() == 1 && a->State == VoxClass::Waiting);
	VoxClass::Play("EVA_D");
	Check("Play: the announcement's own type and priority", VoxClass::Reserved != nullptr && VoxClass::Reserved->Vox == d
		&& VoxClass::Reserved->Type == Standard && VoxClass::Reserved->Priority == 1);

	// IsBusy asks PlayNext first: the reserved request starts.
	EndSpeech();
	Check("IsBusy: starts the next request", VoxClass::IsBusy() && VoxClass::Current == d && starts == 9);
	VoxClass::Stop(true);
	Check("the announcer is stopped", VoxClass::Current == nullptr && AllEmpty());
	now += 1000;
	// Each kind of waiting request counts (paused, so none starts).
	VoxClass::PauseCount = 1;
	Check("IsBusy: nothing waits", !VoxClass::IsBusy());
	VoxClass::Enqueue(a, Queue, 0);
	Check("IsBusy: a priority queue", VoxClass::IsBusy());
	VoxClass::ClearQueues();
	VoxClass::Enqueue(a, Standard, 3);
	Check("IsBusy: the critical queue", VoxClass::IsBusy());
	VoxClass::ClearQueues();
	VoxClass::Enqueue(a, QueuedInterrupt, 0);
	Check("IsBusy: the queued interrupts", VoxClass::IsBusy());
	VoxClass::ClearQueues();
	VoxClass::Enqueue(a, Standard, 0);
	Check("IsBusy: the reserved request", VoxClass::IsBusy());
	VoxClass::ClearQueues();
	VoxClass::PauseCount = 0;

	// The saved game: two markers out; in, the speaker is stopped, the
	// queues cleared and "IxoV" records queued.
	struct Tape : IStream
	{
		std::vector<unsigned char> Bytes;
		std::size_t Position = 0;
		int FailWriteAt = -1;
		int Writes = 0;
		long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long *) override
		{
			if (Position + count > Bytes.size()) {
				return static_cast<long>(static_cast<int>(0x8003001Eu));
			}
			std::memcpy(buffer, Bytes.data() + Position, count);
			Position += count;
			return 0;
		}
		long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
		{
			if (Writes++ == FailWriteAt) {
				return static_cast<long>(static_cast<int>(0x80030070u));
			}
			unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
			Bytes.insert(Bytes.end(), bytes, bytes + count);
			return 0;
		}
		void Word(unsigned value)
		{
			for (int i = 0; i < 4; ++i) {
				Bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
			}
		}
	};
	{
		Tape tape;
		Check("Save: answers the last write", VoxClass::Save(&tape) == 0);
		Check("Save: the two markers", tape.Bytes.size() == 8 && std::memcmp(tape.Bytes.data(), "SxoVExoV", 8) == 0);
		Tape broken;
		broken.FailWriteAt = 0;
		Check("Save: a failed first write ends it", static_cast<unsigned>(VoxClass::Save(&broken)) == 0x80030070u
			&& broken.Writes == 1 && broken.Bytes.empty());
		Tape half;
		half.FailWriteAt = 1;
		Check("Save: a failed second write", static_cast<unsigned>(VoxClass::Save(&half)) == 0x80030070u && half.Bytes.size() == 4);

		// Load what Save wrote: stopped and cleared, nothing queued.
		VoxClass::PlayIndex(0);
		VoxClass::Enqueue(c, Queue, 2);
		stops = 0;
		Check("Load: what Save wrote", VoxClass::Load(&tape) == 0 && tape.Position == 8);
		Check("Load: the speaker is stopped, the queues cleared", VoxClass::Current == nullptr && stops == 1 && AllEmpty()
			&& a->State == VoxClass::Idle && c->State == VoxClass::Idle);
	}
	{
		// Two records, one with an index outside the array, then the end.
		Tape tape;
		tape.Word(0x566F7853);
		tape.Word(0x566F7849);
		tape.Word(2);
		tape.Word(1);
		tape.Word(3);
		tape.Word(0x566F7849);
		tape.Word(77);
		tape.Word(1);
		tape.Word(3);
		tape.Word(0x566F7849);
		tape.Word(0);
		tape.Word(3);
		tape.Word(0);
		tape.Word(0x566F7845);
		Check("Load: records", VoxClass::Load(&tape) == 0 && tape.Position == tape.Bytes.size());
		Check("Load: each record is queued with its type and priority", VoxClass::PriorityQueues[3].Count() == 1
			&& static_cast<VoxQueueNode *>(VoxClass::PriorityQueues[3].GetFirst())->Vox == c
			&& VoxClass::QueuedInterrupts.Count() == 1
			&& static_cast<VoxQueueNode *>(VoxClass::QueuedInterrupts.GetFirst())->Vox == a && c->State == VoxClass::Waiting);
		VoxClass::ClearQueues();

		// The wrong first marker: the read's own answer, nothing more
		// read.
		Tape wrong;
		wrong.Word(0x11111111);
		wrong.Word(0x566F7845);
		Check("Load: not the announcer's marker", VoxClass::Load(&wrong) == 0 && wrong.Position == 4);
		// An unknown marker where a record or the end should be.
		Tape unknown;
		unknown.Word(0x566F7853);
		unknown.Word(0x22222222);
		Check("Load: an unknown marker", static_cast<unsigned>(VoxClass::Load(&unknown)) == 0x80004005u && unknown.Position == 8);
		// The stream ends early.
		Tape empty;
		Check("Load: nothing to read", static_cast<unsigned>(VoxClass::Load(&empty)) == 0x8003001Eu);
		Tape cut;
		cut.Word(0x566F7853);
		cut.Word(0x566F7849);
		cut.Word(2);
		Check("Load: a record cut short", static_cast<unsigned>(VoxClass::Load(&cut)) == 0x8003001Eu && AllEmpty());
		Tape open;
		open.Word(0x566F7853);
		open.Word(0x566F7849);
		open.Word(2);
		open.Word(1);
		open.Word(1);
		Check("Load: no end marker", static_cast<unsigned>(VoxClass::Load(&open)) == 0x8003001Eu
			&& VoxClass::PriorityQueues[1].Count() == 1);
		VoxClass::ClearQueues();
		// Without a stream the records are read but not queued.
		AudioStream * const kept = VoxClass::Stream;
		VoxClass::Stream = nullptr;
		Tape again;
		again.Word(0x566F7853);
		again.Word(0x566F7849);
		again.Word(2);
		again.Word(1);
		again.Word(1);
		again.Word(0x566F7845);
		Check("Load: no stream, nothing queued", VoxClass::Load(&again) == 0 && again.Position == again.Bytes.size() && AllEmpty());
		VoxClass::Stream = kept;
	}

	// SetVolumeLevel.
	Check("VolumeLevel: starts at 255", VoxClass::VolumeLevel == 255);
	VoxClass::SetVolumeLevel(100);
	Check("SetVolumeLevel: stored", VoxClass::VolumeLevel == 100);
	VoxClass::SetVolumeLevel(254);
	Check("SetVolumeLevel: 254", VoxClass::VolumeLevel == 254);
	VoxClass::SetVolumeLevel(255);
	Check("SetVolumeLevel: 255", VoxClass::VolumeLevel == 255);
	VoxClass::SetVolumeLevel(1000);
	Check("SetVolumeLevel: held at 255", VoxClass::VolumeLevel == 255);
	VoxClass::SetVolumeLevel(-5);
	Check("SetVolumeLevel: a negative level is stored", VoxClass::VolumeLevel == -5);
	VoxClass::SetVolumeLevel(255);

	VoxClass::Shutdown();
	VoxClass::QueuesReady = 0;
	ThemeClass::MusicOff = savedMusicOff;
	delete a;
	delete b;
	delete c;
	delete d;
	delete e;
	Check("the announcements are gone", VoxClass::Array.Count == 0);
	std::remove(fileName);
}

void TestTauntsAndDeleteAll()
{
	char const * const american = "taunts\\tauam03.wav";
	char const * const yuri = "taunts\\tauyu08.wav";
#ifdef _WIN32
	// "taunts\" names a directory on Windows (one file's name on POSIX).
	mkdir("taunts", 0755);
#endif
	Check("the taunt files are written", WriteWav(american) && WriteWav(yuri));

	AudioStream::Instance = nullptr;
	VoxClass::TauntsOff = 0;
	Check("PlayTaunt: no taunt stream", !VoxClass::PlayTaunt(0x03));
	Check("the taunt stream starts", VoxClass::InitTauntStream() && AudioStream::Instance != nullptr);
	AudioStream * const taunts = AudioStream::Instance;
	if (taunts == nullptr) {
		return;
	}
	starts = 0;
	VoxClass::TauntsOff = 1;
	Check("PlayTaunt: taunts are off", !VoxClass::PlayTaunt(0x03) && starts == 0);
	VoxClass::TauntsOff = 0;
	Check("PlayTaunt: the number must be 1 to 8", !VoxClass::PlayTaunt(0x00) && !VoxClass::PlayTaunt(0x09)
		&& !VoxClass::PlayTaunt(0x0F) && starts == 0);
	Check("PlayTaunt: the country must be 0 to 9", !VoxClass::PlayTaunt(0xA3) && !VoxClass::PlayTaunt(0xF3) && starts == 0);
	Check("PlayTaunt: country 0, taunt 3", VoxClass::PlayTaunt(0x03) && starts == 1 && taunts->IsPlaying() == 1
		&& taunts->DataSize == 600);
	Check("PlayTaunt: a file that is not there", !VoxClass::PlayTaunt(0x04) && starts == 1 && taunts->IsPlaying() == 0);
	Check("PlayTaunt: country 9, taunt 8", VoxClass::PlayTaunt(0x98) && starts == 2);
	Check("PlayTaunt: only the low eight bits count", VoxClass::PlayTaunt(0x7703) && starts == 3);
	// Library Alpha 2 (RockPatch 1.05): countries 10 to 15 take
	// tauCCXX.wav.
	char const * const newCountry = "taunts\\tau1203.wav";
	Check("the new country's taunt is written", WriteWav(newCountry));
	Check("PlayTaunt: country 12 without the library", !VoxClass::PlayTaunt(0xC3) && starts == 3);
	Library::Select(Library::Id::Alpha2);
	Check("alpha2 PlayTaunt: country 12, taunt 3", VoxClass::PlayTaunt(0xC3) && starts == 4);
	Check("alpha2 PlayTaunt: country 13, no file", !VoxClass::PlayTaunt(0xD3) && starts == 4);
	Check("alpha2 PlayTaunt: country 9 as before", VoxClass::PlayTaunt(0x98) && starts == 5);
	Library::Select(Library::Id::Alpha1);
	Check("alpha1 PlayTaunt: country 12", !VoxClass::PlayTaunt(0xC3) && starts == 5);
	Library::Clear();
	std::remove(newCountry);
	VoxClass::ShutdownTauntStream();
	std::remove(american);
	std::remove(yuri);
#ifdef _WIN32
	rmdir("taunts");
#endif

	// DeleteAll.
	Check("the announcer starts", VoxClass::Init());
	VoxClass * const first = new VoxClass("EVA_One");
	VoxClass * const second = new VoxClass("EVA_Two");
	new VoxClass("EVA_Three");
	VoxClass::Current = second;
	second->State = VoxClass::Playing;
	VoxClass::Enqueue(first, Queue, 1);
	VoxClass::Stream->Channel->Flags |= 1;
	stops = 0;
	// A null entry at the front stops the deleting (the executable never
	// comes back from it); the speaker is stopped and the queues cleared
	// before that.
	VoxClass::Array.Items[0] = nullptr;
	VoxClass::DeleteAll();
	Check("DeleteAll: the speaker is stopped, the queues cleared", VoxClass::Current == nullptr && stops == 1 && AllEmpty()
		&& second->State == VoxClass::Idle && first->State == VoxClass::Idle);
	Check("DeleteAll: a null first entry ends it", VoxClass::Array.Count == 3);
	VoxClass::Array.Items[0] = first;
	VoxClass::DeleteAll();
	Check("DeleteAll: every announcement is deleted", VoxClass::Array.Count == 0);
	VoxClass::DeleteAll();
	Check("DeleteAll: nothing to delete", VoxClass::Array.Count == 0);
	VoxClass::Shutdown();
	VoxClass::QueuesReady = 0;
}

class TextStraw : public Straw
{
public:
	explicit TextStraw(std::string text) : Text(std::move(text)) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Text.size()) - Position;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Position = 0;
};

void TestDialogList()
{
	VoxClass * const known = new VoxClass("EVA_Known");
	known->Volume = 0.25f;
	{
		INIClass ini;
		TextStraw straw("[Other]\nA=B\n");
		Check("an INI without the list loads", ini.Load(straw, false));
		VoxClass::ReadDialogList(&ini);
		Check("ReadDialogList: no section, nothing", VoxClass::Array.Count == 1 && known->Volume == 0.25f);
	}
	{
		INIClass ini;
		TextStraw straw(
			"[DialogList]\n"
			"1=EVA_New\n"
			"2=eva_known\n"
			"3=\n"
			"4=EVA_Bare\n"
			"[EVA_New]\n"
			"Type=QUEUE\n"
			"Priority=CRITICAL\n"
			"Allied=anew\n"
			"[EVA_Known]\n"
			"Volume=0.5\n"
			"Russian=rknown\n");
		Check("the eva text loads", ini.Load(straw, false));
		VoxClass::ReadDialogList(&ini);
		Check("ReadDialogList: two new announcements, in the list's order", VoxClass::Array.Count == 3
			&& VoxClass::Array.Items[0] == known && std::strcmp(VoxClass::Array.Items[1]->Name, "EVA_New") == 0
			&& std::strcmp(VoxClass::Array.Items[2]->Name, "EVA_Bare") == 0);
		VoxClass const * const made = VoxClass::Array.Items[1];
		Check("ReadDialogList: a new announcement reads its section", made->Type == VoxType::Queue
			&& made->Priority == VoxPriority::Critical && std::strcmp(made->Allied, "anew") == 0 && made->State == VoxClass::Idle);
		Check("ReadDialogList: an existing one is found without case and read again", known->Volume == 0.5f
			&& std::strcmp(known->Russian, "rknown") == 0);
		VoxClass const * const bare = VoxClass::Array.Items[2];
		Check("ReadDialogList: one without a section keeps the defaults", bare->Volume == 1.0f && bare->Type == VoxType::Standard
			&& bare->Priority == VoxPriority::Normal && bare->Allied[0] == '\0');
		// Again: nothing new.
		VoxClass::ReadDialogList(&ini);
		Check("ReadDialogList: a second reading makes nothing new", VoxClass::Array.Count == 3);
	}
	while (VoxClass::Array.Count > 0) {
		delete VoxClass::Array.Items[VoxClass::Array.Count - 1];
	}
}

void TestSaveTracked()
{
	struct Tape : IStream
	{
		std::vector<int> Words;
		int FailAt = -1;
		int Writes = 0;
		long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return 0; }
		long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
		{
			if (Writes++ == FailAt) {
				return static_cast<long>(static_cast<int>(0x80030070u));
			}
			for (unsigned long i = 0; i < count / 4; ++i) {
				int word = 0;
				std::memcpy(&word, static_cast<char const *>(buffer) + i * 4, 4);
				Words.push_back(word);
			}
			return count == 4 ? 1 : 2; // told apart below
		}
	};

	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	int const savedCount = VocClass::Array.Count;
	VocClass * const boom = new VocClass("W10YBoom");
	VocClass * const zap = new VocClass("W10YZap");
	int const boomIndex = VocClass::IndexOf(boom);
	int const zapIndex = VocClass::IndexOf(zap);
	Check("two sounds exist", boomIndex >= 0 && zapIndex == boomIndex + 1 && boom->EventClass != nullptr);

	{
		Tape tape;
		Check("SaveTracked: no tracked sounds", VocClass::SaveTracked(&tape) == 1 && tape.Words.size() == 1 && tape.Words[0] == 0);
	}

	static VocTrackedSound first;
	static VocTrackedSound second;
	static VocTrackedSound third;
	static AudioEventClassTag stray; // a description no sound of the array has
	std::strcpy(stray.Name, "W10YStray");
	first.Controller.EventType = zap->EventClass;
	first.Coords = CoordStruct{100, 200, 300};
	second.Controller.EventType = nullptr;
	second.Coords = CoordStruct{-1, -2, -3};
	third.Controller.EventType = &stray;
	third.Coords = CoordStruct{7, 8, 9};
	VocClass::TrackedList.AddTail(&first);
	VocClass::TrackedList.AddTail(&second);
	VocClass::TrackedList.AddTail(&third);
	{
		Tape tape;
		Check("SaveTracked: the last write's answer", VocClass::SaveTracked(&tape) == 2 && tape.Writes == 4);
		std::vector<int> const expected = {3, zapIndex, 100, 200, 300, -1, -1, -2, -3, -1, 7, 8, 9};
		Check("SaveTracked: the count, then index and place of each", tape.Words == expected);
	}
	first.Controller.EventType = boom->EventClass;
	{
		Tape tape;
		VocClass::SaveTracked(&tape);
		Check("SaveTracked: the sound's index is found by name", tape.Words.size() == 13 && tape.Words[1] == boomIndex);
	}
	{
		Tape tape;
		tape.FailAt = 0;
		Check("SaveTracked: a failed count ends it", static_cast<unsigned>(VocClass::SaveTracked(&tape)) == 0x80030070u
			&& tape.Writes == 1);
		Tape later;
		later.FailAt = 2;
		Check("SaveTracked: a failed record ends it", static_cast<unsigned>(VocClass::SaveTracked(&later)) == 0x80030070u
			&& later.Writes == 3 && later.Words.size() == 5);
	}

	first.Controller.EventType = nullptr;
	third.Controller.EventType = nullptr;
	VocClass::TrackedList.InitHead();
	// The two sounds leave the array again (their descriptions stay in the
	// sound system's list, which this test set up itself).
	VocClass::Array.Count = savedCount;
	delete zap;
	delete boom;
	AudioController::SystemStarted = savedStarted;
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = &Clock;
	SetUp();
	TestStreams();
	TestPlaying();
	TestTauntsAndDeleteAll();
	TestDialogList();
	TestSaveTracked();
	Game::AudioGetTimeCallback = nullptr;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
