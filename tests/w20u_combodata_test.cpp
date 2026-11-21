// The combo box search by item data (wave 20b, upper range):
// ComboData::Find (0x776E10), on a combo of five items whose data are
// 7, 3, 9, 3, -5. Found: 3 from 0 at 1, from 2 at 3; -5 at 4. Not found
// (-1): 8; 7 from 1; anything from 5 or more (only the count asked). The
// count asked once, first; the items asked in order from `start`, with
// the combo as the window. Expected values by hand from the disassembly.
// VERIFIES 0x776E10
#include "platform/window.h"
#include "ui/combodata.h"

#include <cstdint>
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

char Combo = 0;
int const Data[5] = {7, 3, 9, 3, -5};

struct Asked
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	bool operator==(Asked const & other) const
	{
		return Window == other.Window && Message == other.Message && WParam == other.WParam;
	}
};

std::vector<Asked> asked;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t)
{
	asked.push_back(Asked{window, message, wParam});
	if (message == 0x146) {
		return 5;
	}
	if (message == 0x150 && wParam < 5) {
		return Data[wParam];
	}
	return -1;
}

int Find(int start, int data)
{
	asked.clear();
	return ComboData::Find(&Combo, start, data);
}

} // namespace

int main()
{
	auto * const saved = Platform::SendMessageHandler;
	Platform::SendMessageHandler = &Send;
	Check("3 from 0: 1", Find(0, 3) == 1);
	Check("3 from 0: the count, then items 0 and 1",
		asked == std::vector<Asked>{{&Combo, 0x146, 0}, {&Combo, 0x150, 0}, {&Combo, 0x150, 1}});
	Check("3 from 2: 3", Find(2, 3) == 3);
	Check("3 from 2: the count, then items 2 and 3",
		asked == std::vector<Asked>{{&Combo, 0x146, 0}, {&Combo, 0x150, 2}, {&Combo, 0x150, 3}});
	Check("-5: 4", Find(0, -5) == 4);
	Check("8: -1, every item asked", Find(0, 8) == -1 && asked.size() == 6);
	Check("7 from 1: -1", Find(1, 7) == -1 && asked.size() == 5);
	Check("from 5: -1, only the count asked", Find(5, 7) == -1
		&& asked == std::vector<Asked>{{&Combo, 0x146, 0}});
	Platform::SendMessageHandler = saved;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
