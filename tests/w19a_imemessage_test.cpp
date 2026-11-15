// VERIFIES 0x778030 (OwnerDraw::ServiceIMEMessage)
//
// The input method's window messages (wave 19a, foundation pass): the
// three composition messages read the composition again (watched through
// the IMM handler's GCS_COMPSTR asks) and set or clear IMEComposing (the
// start also empties IMEResultString's first unit); those and five more
// IME messages go to DefWindowProcA (recorded by the platform layer),
// whose answer becomes IMEResult, and answer true; anything else answers
// false and touches nothing. Expected values by hand from the disassembly
// (its jump table 0x778104 / 0x77810C for 0x282 to 0x291).
#include "game/globals.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "platform/window.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int compositionAsks = 0;
char const * composition = "abc";

long Composition(void * context, unsigned index, void * buffer, unsigned length)
{
	(void)context;
	if (index == 8) { // GCS_COMPSTR
		++compositionAsks;
		std::size_t const size = std::strlen(composition);
		if (buffer != nullptr && size <= length) {
			std::memcpy(buffer, composition, size);
		}
		return static_cast<long>(size);
	}
	if (index == 0x80) { // GCS_CURSORPOS
		return 1;
	}
	return 0;
}

bool Recorded(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	auto & defaults = Platform_DefaultMessages();
	if (defaults.size() != 1) {
		return false;
	}
	Platform::Message const & recorded = defaults[0];
	return recorded.Window == window && recorded.Id == message && recorded.WParam == wParam && recorded.LParam == lParam;
}

} // namespace

int main()
{
	using namespace OwnerDraw;
	int contextObject = 0;
	int windowObject = 0;
	void * const window = &windowObject;
	Unsorted::hIMC = &contextObject;
	Platform::ImeCompositionHandler = Composition;

	// Start: read again, the result's first unit emptied (only it), composing.
	Platform_DefaultMessages().clear();
	IMEResultString[0] = u'x';
	IMEResultString[1] = u'y';
	IMEComposing = 0;
	IMEResult = 77;
	compositionAsks = 0;
	bool handled = ServiceIMEMessage(window, 0x10D, 0x12, 0x34);
	Check(handled, "start: true");
	Check(compositionAsks == 1 && IMECompositionString[0] == u'a' && IMECompositionStringLength == 3,
		"start: the composition read again");
	Check(IMEResultString[0] == 0 && IMEResultString[1] == u'y', "start: the result's first unit emptied");
	Check(IMEComposing == 1, "start: composing");
	Check(Recorded(window, 0x10D, 0x12, 0x34), "start: to DefWindowProc as given");
	Check(IMEResult == 0, "start: its answer kept");

	// Composition: read again, the flag left.
	Platform_DefaultMessages().clear();
	composition = "de";
	IMEResult = 77;
	compositionAsks = 0;
	handled = ServiceIMEMessage(window, 0x10F, 1, 2);
	Check(handled && compositionAsks == 1 && IMECompositionString[0] == u'd' && IMECompositionStringLength == 2,
		"composition: read again");
	Check(IMEComposing == 1 && IMEResultString[1] == u'y', "composition: the flag and the result left");
	Check(Recorded(window, 0x10F, 1, 2) && IMEResult == 0, "composition: to DefWindowProc");

	// End: read again, not composing.
	Platform_DefaultMessages().clear();
	IMEResultString[0] = u'z';
	compositionAsks = 0;
	handled = ServiceIMEMessage(window, 0x10E, 3, 4);
	Check(handled && compositionAsks == 1 && IMEComposing == 0, "end: read again, not composing");
	Check(IMEResultString[0] == u'z', "end: the result left");
	Check(Recorded(window, 0x10E, 3, 4), "end: to DefWindowProc");

	// The other IME messages: only DefWindowProc.
	unsigned const passed[] = {0x281, 0x282, 0x285, 0x290, 0x291};
	for (unsigned message : passed) {
		char what[64];
		Platform_DefaultMessages().clear();
		IMEResult = 77;
		IMEComposing = 5;
		compositionAsks = 0;
		handled = ServiceIMEMessage(window, message, 9, -9);
		std::snprintf(what, sizeof(what), "0x%X: true, to DefWindowProc only", message);
		Check(handled && compositionAsks == 0 && IMEComposing == 5 && Recorded(window, message, 9, -9) && IMEResult == 0,
			what);
	}

	// Everything else: false, nothing done.
	unsigned const ignored[] = {0x10C, 0x110, 0x280, 0x283, 0x284, 0x286, 0x288, 0x28F, 0x292, 0x100, 0, 0xFFFFFFFFu};
	for (unsigned message : ignored) {
		char what[64];
		Platform_DefaultMessages().clear();
		IMEResult = 77;
		IMEComposing = 5;
		compositionAsks = 0;
		handled = ServiceIMEMessage(window, message, 9, -9);
		std::snprintf(what, sizeof(what), "0x%X: false, nothing done", message);
		Check(!handled && compositionAsks == 0 && IMEComposing == 5 && Platform_DefaultMessages().empty()
				&& IMEResult == 77,
			what);
	}

	Platform::ImeCompositionHandler = nullptr;
	Unsorted::hIMC = nullptr;
	if (failures == 0) {
		std::printf("w19a_imemessage: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
