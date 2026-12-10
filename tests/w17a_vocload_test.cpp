// VocClass::LoadTracked (wave 17a, foundation pass): the tracked sounds
// back from a saved game. Sounds are off (VoicesEnabled false), so PlayAt
// answers at once and the tracking is what is seen. Expected values by
// hand from the disassembly.
//
// VERIFIES 0x751710
#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/vocclass.h"
#include "platform/com.h"

#include <cstdio>
#include <cstring>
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

// Reads the words in order: the 4-byte read answers 0, a 16-byte one
// S_FALSE (1), so the answer shows which read was last; read number
// `FailAt` (from 1) and every one after it fail.
struct Tape : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long *) override
	{
		++Reads;
		if (Reads >= FailAt) {
			return static_cast<long>(0x8003001Eu);
		}
		std::memcpy(buffer, Words.data() + Position, count);
		Position += count / 4;
		return count == 4 ? 0 : 1;
	}
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long, unsigned long *) override { return 0; }
	std::vector<int> Words;
	std::size_t Position = 0;
	int FailAt = 1 << 30;
	int Reads = 0;
};

int Tracked()
{
	int count = 0;
	for (AudioListNode * node = AudioListNode::First(&VocClass::TrackedList); node != nullptr; node = AudioListNode::Next_(node)) {
		++count;
	}
	return count;
}

VocTrackedSound * FirstTracked()
{
	return static_cast<VocTrackedSound *>(AudioListNode::First(&VocClass::TrackedList));
}

void TestLoadTracked()
{
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	AudioEventTag::List.InitHead(); // Audio::StopEffects empties it
	VocClass::TrackedList.InitHead();
	VocClass::VoicesEnabled = false;
	AudioPoolTag * const savedPool = VocClass::TrackedPool;
	VocClass::TrackedPool = AudioPoolTag::Create(16, sizeof(VocTrackedSound));
	int const savedCount = VocClass::Array.Count;
	VocClass * const hum = new VocClass("W17AHum");
	VocClass * const zap = new VocClass("W17AZap");
	int const humIndex = VocClass::IndexOf(hum);
	int const zapIndex = VocClass::IndexOf(zap);
	Check("two sounds", humIndex >= 0 && zapIndex == humIndex + 1 && hum->EventClass != nullptr
		&& zap->EventClass != nullptr);
	hum->EventClass->Control = AudioEventClassTag::ControlLoop; // loops forever (Loop 0)
	hum->EventClass->Loop = 0;
	zap->EventClass->Control = 0;

	// A sound tracked before the load: stopped and returned first.
	VocClass::TrackedCount = 0;
	VocClass::TrackedPeak = 0;
	VocClass::PlayAtPos(zapIndex, CoordStruct{5, 6, 7}, 9);
	Check("before: one tracked", Tracked() == 1 && VocClass::TrackedCount == 1);

	// The looping sound, the one that does not loop, an empty record, an
	// index past the array, a negative one, the looping sound again.
	Tape tape;
	tape.Words = {6, humIndex, 100, 200, 300, zapIndex, 1, 2, 3, -1, 4, 5, 6, VocClass::Array.Count, 7, 8, 9, -5, 1, 1,
		1, humIndex, -10, -20, -30};
	long const answer = VocClass::LoadTracked(&tape);
	Check("load: the last read's answer", answer == 1 && tape.Reads == 7);
	Check("load: the old sound gone, the looping ones tracked", Tracked() == 2 && VocClass::TrackedCount == 2
		&& VocClass::TrackedPeak == 2);
	VocTrackedSound const * const first = FirstTracked();
	VocTrackedSound const * const second =
		first != nullptr ? static_cast<VocTrackedSound const *>(AudioListNode::Next_(const_cast<VocTrackedSound *>(first)))
						 : nullptr;
	Check("load: the first at its place, flags 0, not paused", first != nullptr && first->Coords.X == 100
		&& first->Coords.Y == 200 && first->Coords.Z == 300 && first->Flags == 0 && first->PauseCount == 0);
	Check("load: the second", second != nullptr && second->Coords.X == -10 && second->Coords.Z == -30);

	// No records: the count read's answer; the tracked sounds stopped.
	{
		Tape none;
		none.Words = {0};
		Check("load, none: 0", VocClass::LoadTracked(&none) == 0 && Tracked() == 0 && VocClass::TrackedCount == 0);
	}
	// A failed count read: its answer, the sounds stopped all the same.
	VocClass::PlayAtPos(zapIndex, CoordStruct{5, 6, 7}, 9);
	{
		Tape failing;
		failing.Words = {1, humIndex, 1, 2, 3};
		failing.FailAt = 1;
		Check("load, a failed count", static_cast<unsigned>(VocClass::LoadTracked(&failing)) == 0x8003001Eu
			&& Tracked() == 0);
	}
	// A failed record: its answer; the records before it tracked.
	{
		Tape failing;
		failing.Words = {2, humIndex, 1, 2, 3, humIndex, 4, 5, 6};
		failing.FailAt = 3;
		Check("load, a failed record", static_cast<unsigned>(VocClass::LoadTracked(&failing)) == 0x8003001Eu
			&& Tracked() == 1 && FirstTracked()->Coords.X == 1);
	}
	// A negative count: nothing read after it.
	{
		Tape negative;
		negative.Words = {-3};
		Check("load, a negative count", VocClass::LoadTracked(&negative) == 0 && negative.Reads == 1 && Tracked() == 0);
	}

	VocClass::StopAllTracked();
	AudioPoolTag::Destroy(VocClass::TrackedPool);
	VocClass::TrackedPool = savedPool;
	VocClass::TrackedList.InitHead();
	VocClass::Array.Count = savedCount;
	delete zap;
	delete hum;
	AudioController::SystemStarted = savedStarted;
}

} // namespace

int main()
{
	TestLoadTracked();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w17a_vocload: all passed\n");
	return 0;
}
