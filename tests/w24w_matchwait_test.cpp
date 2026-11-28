// The tour match's wait dialog procedure (wave 24w): opened on the w23d
// stage (dialog 0x11F); WM_ERASEBKGND and WM_PAINT answer 1 and the paint
// validates the window (no preview, no progress window); the cancel button
// 0x5C0 sets EventAbort and closes the dialog with 0x5C0; another command
// and another message answer 0 and leave the dialog up; WM_DESTROY with no
// preview answers 0. Expected values by hand from the disassembly.
// VERIFIES 0x7A2600
#include "ipx/modemlobby.h"
#include "mapseed/mapseedclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"
#include "w23d_stage.h"
#include "wol/matchwait.h"

#include <cstdint>
#include <cstdio>
#include <utility>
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

char EventMarks[18];
std::vector<int> Sets;
std::vector<std::pair<void *, void const *>> Validated;

} // namespace

int main()
{
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(static_cast<int>(static_cast<char *>(event) - EventMarks));
		return true;
	};
	W23dStage::Install();
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		Validated.emplace_back(window, rect);
		return 1;
	};
	ModemLobby::Preview = nullptr;
	MapSeedClass::Instance.Preview = nullptr;
	SessionClass::Instance.Config.ScenarioIndex = -1;

	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x11F)),
		&WOL::Match_Wait_Proc, 0);
	Check("opened", dialog != nullptr && UI::FindDialog(0x11F) == dialog);

	Check("WM_ERASEBKGND 1", WOL::Match_Wait_Proc(dialog, 0x14, 0, 0) == 1);
	Check("WM_PAINT 1", WOL::Match_Wait_Proc(dialog, 0xF, 0, 0) == 1);
	Check("WM_PAINT: validated", Validated.size() == 1 && Validated[0].first == dialog && Validated[0].second == nullptr);
	Check("WM_DESTROY without a preview 0", WOL::Match_Wait_Proc(dialog, 0x2, 0, 0) == 0);
	Check("another message 0", WOL::Match_Wait_Proc(dialog, 0x200, 0, 0) == 0);
	Check("another command 0, nothing set", WOL::Match_Wait_Proc(dialog, 0x111, 0x5C1, 0) == 0 && Sets.empty()
		&& UI::FindDialog(0x11F) == dialog);
	Check("cancel 0", WOL::Match_Wait_Proc(dialog, 0x111, 0x5C0, 0) == 0);
	Check("cancel: EventAbort set", Sets == std::vector<int>{WOL::EventAbort});
	Check("cancel: closed with 0x5C0", UI::FindDialog(0x11F) == nullptr && UI::DialogResult == 0x5C0);

	Platform::ValidateRectHandler = nullptr;
	W23dStage::Remove();
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	SessionClass::Instance.Config.ScenarioIndex = 0;
	if (failures == 0) {
		std::printf("w24w_matchwait: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
