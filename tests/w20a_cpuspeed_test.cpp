// The processor's speed as the game measures it (wave 20a, platform/cpu.h):
// CPU::Speed 0x5CAFC0 on a scripted performance counter and time stamp
// counter (platform/perfcounter.h, Platform::Processor): each counter read
// moves the counter on by a step, each time stamp read is the next value
// of a list. Expected values by hand from the disassembly: a round reads
// the counter once, then until 50 counts passed, then until 1,000 passed
// (the low halves, wrapping); its microseconds are the counts * 100,000
// over a tenth of the frequency; its ticks a microsecond rounded to
// nearest; at least 3 rounds and at most 20, until the last three are
// within 3 of their average; the answer from the sums, the tenths rounded
// by the hundredths and the whole by the tenths, each up at 6.
// VERIFIES 0x5CAFC0
#include "platform/cpu.h"
#include "runtime/fixes.h"
#include "platform/perfcounter.h"

#include <cstdio>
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

// The counter.
long long Frequency = 10000000; // 10 MHz
bool HasCounter = true;
int FrequencyReads = 0;
long long Count = 0;
long long Step = 1000;
int CountReads = 0;

bool Read_Frequency(long long * frequency)
{
	++FrequencyReads;
	*frequency = HasCounter ? Frequency : 0;
	return HasCounter;
}

bool Read_Counter(long long * count)
{
	++CountReads;
	Count += Step;
	*count = Count;
	return true;
}

// The time stamps: round r's two reads are Stamps[2r], Stamps[2r + 1];
// the ticks of a round are given, the stamps made from them.
std::vector<unsigned long long> Stamps;
std::size_t StampReads = 0;

unsigned long long Read_Stamp()
{
	unsigned long long const value = StampReads < Stamps.size() ? Stamps[StampReads] : 0;
	++StampReads;
	return value;
}

void Rounds(std::vector<unsigned> const & ticks)
{
	Stamps.clear();
	unsigned long long at = 0x123456789ull; // the high half is not used
	for (unsigned const t : ticks) {
		Stamps.push_back(at);
		at += t;
		Stamps.push_back(at);
		at += 777; // between rounds: not counted
	}
	StampReads = 0;
}

void Start(long long frequency, long long count, long long step)
{
	HasCounter = true;
	Frequency = frequency;
	FrequencyReads = 0;
	Count = count;
	Step = step;
	CountReads = 0;
}

} // namespace

int main()
{
	Platform::ProcessorShim const saved = Platform::Processor;
	Platform::Processor.TimeStamp = Read_Stamp;
	Platform::QueryPerformanceFrequencyHandler = Read_Frequency;
	Platform::QueryPerformanceCounterHandler = Read_Counter;

	// No counter: 0 at once.
	Start(10000000, 0, 1000);
	HasCounter = false;
	Rounds({});
	Check("no performance counter: 0, the counter never read", CPU::Speed() == 0 && FrequencyReads == 1
		&& CountReads == 0 && StampReads == 0);

	// Three rounds alike: 1,000 counts of 10 MHz = 100 microseconds, 240,000
	// ticks: 2,400.
	Start(10000000, 0, 1000);
	Rounds({240000, 240000, 240000});
	Check("three rounds alike: 2400", CPU::Speed() == 2400);
	Check("three rounds of three counter reads (the 50-count wait reads at least once) and two stamps",
		CountReads == 9 && StampReads == 6 && FrequencyReads == 1);

	// A slow-moving counter: 10 counts a read. The 50-count wait takes 5
	// reads, the 1,000-count one 100.
	Start(10000000, 0, 10);
	Rounds({240000, 240000, 240000});
	Check("10 counts a read: 1 + 5 + 100 reads a round, 2400", CPU::Speed() == 2400 && CountReads == 3 * 106);

	// The low halves wrap inside a round: the same answer.
	Start(10000000, 0x100000000ll - 1500, 1000);
	Rounds({240000, 240000, 240000});
	Check("the counter's low half wrapping: 2400", CPU::Speed() == 2400 && CountReads == 9);

	// Rounds that never agree: 2,400 and 4,800 by turns; twenty rounds,
	// then the average of the sums: 7,200,000 ticks over 2,000
	// microseconds: 3600.
	{
		std::vector<unsigned> ticks;
		for (int i = 0; i < 25; ++i) {
			ticks.push_back(i % 2 == 0 ? 240000u : 480000u);
		}
		Start(10000000, 0, 1000);
		Rounds(ticks);
		Check("rounds that never agree: twenty rounds, 3600", CPU::Speed() == 3600 && CountReads == 60
			&& StampReads == 40);
	}

	// Three that agree after a disagreeing start: 4,800, then 2,400 three
	// times: (2,400, 2,400, 4,800) is off (3 * 2,400 - 9,600), so four
	// rounds; the sums 1,200,000 ticks over 400: 3000.
	Start(10000000, 0, 1000);
	Rounds({480000, 240000, 240000, 240000});
	Check("agreeing from the second round: four rounds, 3000", CPU::Speed() == 3000 && CountReads == 12);
	// Agreement is |3 * round - sum| at most 3: 2,400, 2,401, 2,399 (sum
	// 7,200; 3 each way) agree; 2,400, 2,402, 2,398 (6) do not.
	Start(10000000, 0, 1000);
	Rounds({240000, 240100, 239900});
	Check("within 1 of the average: three rounds", CPU::Speed() == 2400 && CountReads == 9);
	Start(10000000, 0, 1000);
	Rounds({240000, 240200, 239800, 240000, 240000, 240000});
	Check("2 off the average: rounds until the 2,402 and the 2,398 have left the last three (six)",
		CPU::Speed() == 2400 && CountReads == 18);
	// 2,400, 2,400, 2,410: 3 * 2,410 - 7,210 = 20, then the 2,410 stays in
	// the last three (each 2,400 is 10 off) for rounds 4 and 5; round 6
	// (2,400 three times) ends it.
	Start(10000000, 0, 1000);
	Rounds({240000, 240000, 241000, 240000, 240000, 240000});
	// The sums: 1,441,000 ticks over 600 microseconds, 2,401.67: 2402.
	Check("off by more than 3: rounds until three agree (six), 2402", CPU::Speed() == 2402 && CountReads == 18
		&& StampReads == 12);

	// The rounding: ticks T a round, 100 microseconds, three rounds: the
	// tenths are T / 10 rounded by T's last digit, the answer T / 100
	// rounded by those tenths; up at 6, down at 5.
	struct Case
	{
		unsigned Ticks;
		int Answer;
	};
	Case const cases[] = {
		{240055, 2400}, // 2400.55: tenths 24005 (5 down), 2400 (5 down)
		{240056, 2401}, // 24005 + 1 = 24006: up
		{240046, 2400}, // 24004 + 1 = 24005: then down
		{240596, 2406}, // 24059 + 1 = 24060: 10 over 2405 * 10: up
		{240546, 2405}, // 24054 + 1 = 24055: 5, down
	};
	for (Case const & one : cases) {
		Start(10000000, 0, 1000);
		Rounds({one.Ticks, one.Ticks, one.Ticks});
		int const got = CPU::Speed();
		if (got != one.Answer) {
			std::printf("  %u ticks: %d, not %d\n", one.Ticks, got, one.Answer);
		}
		Check("rounding of the sums", got == one.Answer);
	}

	if constexpr (Fixes::Enabled) {
		// FIX CpuSpeedLowFrequency: a frequency under 10 divides by zero
		// in the executable; 0, after the first round's counter reads.
		Start(9, 0, 1000);
		Rounds({240000});
		Check("FIX: a frequency under 10 answers 0", CPU::Speed() == 0 && CountReads == 3 && StampReads == 2);
		// FIX CpuSpeedZeroMicros: no microsecond in a round (1,000 counts
		// of a fast counter, 100,000,000 over a tenth of 2^31) divides by
		// zero too.
		Start(0x80000000ll, 0, 1000);
		Rounds({240000});
		Check("FIX: 0 microseconds answers 0", CPU::Speed() == 0 && CountReads == 3);
	}

	Platform::Processor = saved;
	Platform::QueryPerformanceFrequencyHandler = nullptr;
	Platform::QueryPerformanceCounterHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w20a_cpuspeed: all passed\n");
	return 0;
}
