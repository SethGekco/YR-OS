// The sound events' start and shutdown (wave 18, lower range).
//
// Expected values by hand from the disassembly: the start's rings, words,
// cache (0x100000 bytes of 0x2000-byte fragments, 0x1C bytes of header
// each: 127; 200 samples) and event pool (300 blocks), counted by taking
// blocks until none is left; the shutdown's emptied rings and cleared
// pointers.
// VERIFIES 0x403ED0
// VERIFIES 0x403FA0
#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"

#include <cstdio>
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

int Drain(AudioPoolTag * pool)
{
	std::vector<void *> taken;
	for (void * block = pool->Take(); block != nullptr; block = pool->Take()) {
		taken.push_back(block);
	}
	for (void * block : taken) {
		pool->Give(block);
	}
	return static_cast<int>(taken.size());
}

AudioIDXData index;
AudioDeviceTag device;

void TestStart()
{
	AudioEventTag::Count = 7;
	AudioEventTag::Peak = 9;
	AudioEventTag::Enabled = 0;
	AudioEventTag::Ready = 0;
	AudioEventTag::SharedLevels.Pan.Current = 5;
	AudioController::SystemStarted = 0;
	Check("start: 1", Audio::StartSoundSystem(&device, &index) == 1);
	Check("start: the rings empty heads", AudioEventTag::List.Next == &AudioEventTag::List
		&& AudioEventClassTag::List.Next == &AudioEventClassTag::List);
	Check("start: the index and device", AudioIDXData::Instance == &index && AudioEventTag::EventDevice == &device);
	Check("start: the shared levels started", AudioEventTag::SharedLevels.Pan.Current == (0x2000 << 16)
		&& AudioEventTag::SharedLevels.Volume.Current == (0x4000 << 16));
	Check("start: the words", AudioEventTag::Count == 0 && AudioEventTag::Peak == 0 && AudioEventTag::Enabled == 1
		&& AudioController::SystemStarted == 1 && AudioEventTag::Ready == 1);
	AudioSampleCacheTag * const cache = AudioSampleCacheTag::Instance;
	Check("start: the cache", cache != nullptr && cache->Owner == &index && cache->FragmentSize == 0x2000);
	if (cache != nullptr) {
		Check("start: 127 fragments", Drain(cache->FragmentPool) == 127);
		Check("start: 200 samples", Drain(cache->SamplePool) == 200);
	}
	Check("start: 300 events", AudioEventTag::Pool != nullptr && Drain(AudioEventTag::Pool) == 300);
}

void TestStop()
{
	// Two events from the pool, one from the heap (flag 0x80), two types.
	AudioEventClassTag * const typeA = new AudioEventClassTag{};
	AudioEventClassTag * const typeB = new AudioEventClassTag{};
	AudioEventClassTag::List.AddTail(typeA);
	AudioEventClassTag::List.AddTail(typeB);
	typeA->SamplesOK = 1;
	AudioEventTag * const a = AudioEventTag::Create(typeA);
	AudioEventTag * const b = AudioEventTag::Create(typeA);
	Check("stop: set up", a != nullptr && b != nullptr && AudioEventTag::Count == 2);
	AudioEventTag * const heap = new (::operator new(sizeof(AudioEventTag))) AudioEventTag{};
	heap->InitNode();
	heap->Flags = 0x80;
	AudioEventTag::List.AddTail(heap);
	++AudioEventTag::Count;
	b->Flags |= 1; // stopped already
	Audio::StopSoundSystem();
	Check("stop: the events gone", AudioEventTag::List.Next == &AudioEventTag::List && AudioEventTag::Count == 0);
	// The events' blocks went back to the pool, which is gone: not read.
	Check("stop: the types gone", AudioEventClassTag::List.Next == &AudioEventClassTag::List);
	Check("stop: the cache and pool gone", AudioSampleCacheTag::Instance == nullptr && AudioEventTag::Pool == nullptr);
	Check("stop: neither ready nor started", AudioEventTag::Ready == 0 && AudioController::SystemStarted == 0);
	// The index and device stay.
	Check("stop: the index and device kept", AudioIDXData::Instance == &index && AudioEventTag::EventDevice == &device);
	// A second shutdown: nothing to do.
	Audio::StopSoundSystem();
	Check("stop again", AudioEventTag::Count == 0 && AudioController::SystemStarted == 0);
}

void TestStartWithout()
{
	// No index: no cache, no pool; 0.
	Check("no index: 0", Audio::StartSoundSystem(&device, nullptr) == 0);
	Check("no index: nothing made", AudioSampleCacheTag::Instance == nullptr && AudioEventTag::Pool == nullptr
		&& AudioEventTag::Ready == 0 && AudioController::SystemStarted == 1);
	Audio::StopSoundSystem();
	// No device: the cache and pool are made all the same; 0, not ready.
	Check("no device: 0", Audio::StartSoundSystem(nullptr, &index) == 0);
	Check("no device: made, not ready", AudioSampleCacheTag::Instance != nullptr && AudioEventTag::Pool != nullptr
		&& AudioEventTag::Ready == 0);
	Audio::StopSoundSystem();
	AudioIDXData::Instance = nullptr;
	AudioEventTag::EventDevice = nullptr;
}

} // namespace

int main()
{
	TestStart();
	TestStop();
	TestStartWithout();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_soundsystem: all passed\n");
	return 0;
}
