// Library Delta 3: the mission failure box's Load Game button (Phobos
// 0.3, docs/LIBRARIES.md "Delta 3"). In a campaign the game asks
// TXT_TO_REPLAY with Yes and No when the mission is lost (Do_Lose); in
// the series a third button, the game's own GUI:LoadGame text, opens the
// load dialog (LoadOptionsClass, as the in-game options' Load does), and
// a game loaded from it is played on. Backing out of the load dialog asks
// again. 0.3.0.1 changed the buttons' order without saying to what: here
// Yes and No keep their places (Escape, IDCANCEL, still answers No) and
// Load Game is the third.

#include "library/delta3.h"

#include "text/stringtable.h"
#include "ui/loadoptionsclass.h"
#include "ui/wwmessagebox.h"

namespace Library {
namespace Delta3 {

namespace {

// A game loaded from the box (Retry_Loaded asks once).
bool loaded = false;

int Ask_Box(WWMessageBox & box, WideChar const * ask, WideChar const * yes, WideChar const * no,
	WideChar const * load)
{
	return box.Process(ask, yes, no, load, false); // 0x5D3490
}

bool Load_Dialog()
{
	LoadOptionsClass options; // 0x558740
	return options.LoadDialog(); // 0x5587F0
}

} // namespace

// The box and the load dialog, swapped by tests.
int (*Retry_Box)(WWMessageBox &, WideChar const *, WideChar const *, WideChar const *, WideChar const *) = &Ask_Box;
bool (*Retry_Load)() = &Load_Dialog;

int Retry_Answer(WWMessageBox & box, WideChar const * ask, WideChar const * yes, WideChar const * no)
{
	loaded = false;
	if (!In_Series()) {
		return Retry_Box(box, ask, yes, no, nullptr);
	}
	WideChar const * const load = StringTable::LoadString("GUI:LoadGame", nullptr, __FILE__, __LINE__);
	for (;;) {
		int const answer = Retry_Box(box, ask, yes, no, load);
		if (answer != 2) {
			return answer;
		}
		if (Retry_Load()) {
			loaded = true;
			return 1;
		}
	}
}

bool Retry_Loaded()
{
	bool const was = loaded;
	loaded = false;
	return was;
}

} // namespace Delta3
} // namespace Library
