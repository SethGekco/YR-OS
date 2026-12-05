// The browser page openers of "News" and "Manage" (wave 26, w26b14): each
// hands its topic to Open_Browser_Dialog, which this test stands in for
// (wol/browserpages.cpp is linked alone). Expected values by hand from
// the disassembly (`mov ecx, topic; jmp 0x773E90`).
// VERIFIES 0x77D8F0
// VERIFIES 0x77D900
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
	WOL::Open_News_Page();
	WOL::Open_Manage_Page();
	if (Topics.size() != 2 || Topics[0] != "News" || Topics[1] != "Manage") {
		std::printf("FAIL the topics\n");
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
