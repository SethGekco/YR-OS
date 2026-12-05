// The browser page openers (wave 26, w26b13): Open_Battleclans_Page (both
// copies) and Open_Ladder_Page hand their topic to Open_Browser_Dialog,
// which this test stands in for (wol/browserpages.cpp is linked alone).
// Expected values by hand from the disassembly (`mov ecx, topic; jmp`).
// VERIFIES 0x77D8C0
// VERIFIES 0x77D8D0
// VERIFIES 0x77D8E0
#include "wol/waitdialog.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

std::vector<std::string> Topics;

} // namespace

// The stand-in: the topic recorded.
void WOL::Open_Browser_Dialog(char const * topic)
{
	Topics.push_back(topic != nullptr ? topic : "(null)");
}

int main()
{
	WOL::Open_Battleclans_Page();
	WOL::Open_Ladder_Page();
	if (Topics.size() != 2 || Topics[0] != "Battleclans" || Topics[1] != "Ladder") {
		std::printf("FAIL the topics\n");
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
