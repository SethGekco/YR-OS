// Wave 21b (middle range): NetShare::SelectMapByData (ui/netshare), the
// map list's selection by item data.
//
// Expected values by hand from the disassembly. The dialog's list is a
// stand-in: GetDlgItem answers 0x10000 + the id for the test's dialog,
// SendMessage answers LB_GETCOUNT and LB_GETITEMDATA from a table and
// records every message.
// VERIFIES 0x5E70D0
#include "platform/window.h"
#include "ui/netshare.h"

#include <cstdint>
#include <cstdio>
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

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
std::vector<std::intptr_t> Items;
std::vector<std::string> Log;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog != Dialog) {
			return nullptr;
		}
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
									   std::intptr_t) -> std::intptr_t {
		int const id = static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
		Log.push_back(std::to_string(id) + " " + std::to_string(message) + " " + std::to_string(wParam));
		if (message == 0x18B) {
			return static_cast<std::intptr_t>(Items.size());
		}
		if (message == 0x199) {
			return wParam < Items.size() ? Items[wParam] : -1;
		}
		return 0;
	};
}

} // namespace

int main()
{
	Install();

	// Data 0: -1, nothing asked.
	Items = {7, 0, 9};
	Log.clear();
	Check("zero: -1, untouched", NetShare::SelectMapByData(Dialog, 0) == -1 && Log.empty());

	// Found: every item asked, the last match (index 3) selected and put
	// at the top.
	Items = {7, 9, 4, 9, 5};
	Log.clear();
	Check("found: the last match", NetShare::SelectMapByData(Dialog, 9) == 3);
	std::vector<std::string> const expected = {"1363 395 0", "1363 409 0", "1363 409 1", "1363 409 2", "1363 409 3",
		"1363 409 4", "1363 390 3", "1363 407 3"};
	Check("found: the messages", Log == expected);

	// Not found: item 0.
	Log.clear();
	Check("missing: item 0", NetShare::SelectMapByData(Dialog, 8) == 0 && Log.size() == 8 && Log[6] == "1363 390 0"
		&& Log[7] == "1363 407 0");

	// An empty list: item 0 all the same.
	Items.clear();
	Log.clear();
	Check("empty: item 0", NetShare::SelectMapByData(Dialog, 8) == 0 && Log.size() == 3 && Log[1] == "1363 390 0");

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
