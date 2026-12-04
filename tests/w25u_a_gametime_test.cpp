// The results queue's code no call in the executable reaches (wave 25b,
// the code between the functions): Keep_Results 0x6C6B80 (an entry added
// at the end, the block grown when full), the queue's Grow 0x6C8900 and
// the used-word count 0x6C87D0; the system clock's second copy 0x6C8C50.
// Expected values by hand from the pseudocode.
// VERIFIES 0x6C6B80
// VERIFIES 0x6C6C60
// VERIFIES 0x6C8900
// VERIFIES 0x6C87D0
// VERIFIES 0x6C8C50
#include "game/gametime.h"
#include "platform/time.h"
#include "runtime/systemtimer.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Empty_Queue()
{
	::operator delete(Game::KeptResultsQueue.Items);
	Game::KeptResultsQueue = Game::KeptResultsList{};
}

void TestKeep()
{
	Empty_Queue();
	Game::KeptResultsList & queue = Game::KeptResultsQueue;
	char const abc[3] = {'a', 'b', 'c'};
	Game::Keep_Results(abc, 0);
	Game::Keep_Results(nullptr, 3);
	Game::Keep_Results(abc, -1);
	static unsigned char big[0x8001];
	Game::Keep_Results(big, 0x8001);
	Check("keep: refused sizes and no data leave the queue", queue.Count == 0 && queue.Items == nullptr);

	Game::Keep_Results(abc, 3);
	Check("keep: the first entry grows the block to 10", queue.Count == 1 && queue.Capacity == 10
		&& queue.Items != nullptr);
	Check("keep: Tries 0, the size and the bytes", queue.Items[0].Tries == 0 && queue.Items[0].Size == 3
		&& std::memcmp(queue.Items[0].Data, abc, 3) == 0);
	for (int i = 1; i < 10; ++i) {
		unsigned char const byte = static_cast<unsigned char>(i);
		Game::Keep_Results(&byte, 1);
	}
	Check("keep: ten fill the block", queue.Count == 10 && queue.Capacity == 10 && queue.Items[9].Data[0] == 9);
	big[0] = 0x5A;
	big[0x7FFF] = 0xA5;
	Game::Keep_Results(big, 0x8000);
	Check("keep: the eleventh doubles the block", queue.Count == 11 && queue.Capacity == 20);
	Check("keep: the old entries copied over", queue.Items[0].Size == 3 && queue.Items[0].Data[2] == 'c'
		&& queue.Items[5].Data[0] == 5 && queue.Items[9].Size == 1);
	Check("keep: the largest size kept whole", queue.Items[10].Size == 0x8000 && queue.Items[10].Data[0] == 0x5A
		&& queue.Items[10].Data[0x7FFF] == 0xA5);
	Empty_Queue();
}

void TestGrow()
{
	Empty_Queue();
	Game::KeptResultsList & queue = Game::KeptResultsQueue;
	Check("grow: empty and no block, Count 0 = Capacity 0: grows to 10", queue.Grow() && queue.Capacity == 10
		&& queue.Items != nullptr && queue.Count == 0);
	Check("grow: room left, nothing", !queue.Grow() && queue.Capacity == 10);
	unsigned char const seven = 7;
	for (int i = 0; i < 10; ++i) {
		Game::Keep_Results(&seven, 1);
	}
	queue.Items[3].Tries = 4;
	Game::KeptResults * const before = queue.Items;
	Check("grow: full, twice Count", queue.Grow() && queue.Capacity == 20 && queue.Count == 10
		&& queue.Items != before);
	Check("grow: the elements copied", queue.Items[3].Tries == 4 && queue.Items[9].Size == 1
		&& queue.Items[9].Data[0] == 7);
	Check("grow: the new part zeroed", queue.Items[10].Tries == 0 && queue.Items[10].Size == 0
		&& queue.Items[19].Data[0] == 0);
	Empty_Queue();
}

void TestUsedCount()
{
	int const words[6] = {0, 5, 0, -1, 0, 0};
	Check("used: past the last non-zero word", Game::Used_Count(words, 6) == 4);
	Check("used: only the first words asked", Game::Used_Count(words, 3) == 2);
	Check("used: all zero", Game::Used_Count(words, 1) == 0);
	Check("used: no count", Game::Used_Count(words, 0) == 0 && Game::Used_Count(words, -3) == 0);
	int const last[3] = {0, 0, 9};
	Check("used: the last word", Game::Used_Count(last, 3) == 3);
}

unsigned Clock()
{
	return 0x12345;
}

void TestSystemTimer()
{
	TimeGetTimeHandler = &Clock;
	// 0x6C8C50 is a second copy of 0x6C8C40: the clock in 16 ms steps.
	Check("system timer: timeGetTime >> 4", SystemTimer::GetTime() == 0x1234);
	TimeGetTimeHandler = nullptr;
}

} // namespace

int main()
{
	TestKeep();
	TestGrow();
	TestUsedCount();
	TestSystemTimer();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_gametime: all checks passed\n");
	return 0;
}
