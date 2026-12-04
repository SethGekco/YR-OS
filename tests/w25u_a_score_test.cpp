// The campaign score dialog's procedure and its two helpers, in the
// ledger since wave 25b (converted in wave 24a, pinned there by
// tests/w24a_scoredialog_test.cpp without VERIFIES lines): Show_Time
// 0x6C8F10 (seconds as hours:minutes:seconds), Show_Number 0x6C8FA0, and
// Dialog_Procedure 0x6C8FF0's WM_COMMAND (0x423 sets the dialog's answer
// and ends the sound) and an unhandled message. Expected values by hand
// from the disassembly; the dialog staged by W23dStage (GetDlgItem answers
// 0x10000 + id; SendMessageA calls recorded with the texts they carry).
// VERIFIES 0x6C8F10
// VERIFIES 0x6C8FA0
// VERIFIES 0x6C8FF0
#include "w23d_stage.h"

#include "audio/audiocontroller.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "score/scoreclass.h"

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

using W23dStage::Item;

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::u16string Text;
};

std::vector<Sent> Calls;
int WindowLongAsked = 0;

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Sent sent{window, message, wParam, {}};
	if (message == 0x4B2 && lParam != 0) {
		sent.Text = reinterpret_cast<char16_t const *>(lParam);
	}
	Calls.push_back(sent);
	return 0;
}

std::intptr_t On_Window_Long(void * window, int index)
{
	++WindowLongAsked;
	int const at = W23dStage::Index_Of(window);
	return at >= 0 && index == 8 ? W23dStage::Values[at] : 0;
}

bool Text_Sent(std::size_t i, int id, char16_t const * text)
{
	return i < Calls.size() && Calls[i].Window == Item(id) && Calls[i].Message == 0x4B2 && Calls[i].WParam == 0
		&& Calls[i].Text == text;
}

} // namespace

int main()
{
	W23dStage::Install();
	Platform::SendMessageHandler = &On_Send;
	Platform::WindowLongHandler = &On_Window_Long;
	void * const dialog = &W23dStage::Windows[0];

	// The helpers: 0x4B2 with the text to the control.
	ScoreClass::Show_Time(dialog, 0x6F9, 3600 + 61);
	ScoreClass::Show_Time(dialog, 0x6FA, 59);
	ScoreClass::Show_Time(dialog, 0x6FB, -125);
	ScoreClass::Show_Number(dialog, 0x6FC, 1234567);
	ScoreClass::Show_Number(dialog, 0x6FD, 0);
	Check("time: an hour, a minute, a second", Text_Sent(0, 0x6F9, u"01:01:01"));
	Check("time: seconds only", Text_Sent(1, 0x6FA, u"00:00:59"));
	Check("time: negative parts as they come", Text_Sent(2, 0x6FB, u"00:-2:-5"));
	Check("number: as it is", Text_Sent(3, 0x6FC, u"1234567"));
	Check("number: zero", Text_Sent(4, 0x6FD, u"0") && Calls.size() == 5);

	// The procedure: WM_COMMAND from 0x423 sets the answer (the dialog's
	// value, DWL_USER) to 1 and ends the sound (End forgets the type).
	int answer = 0;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	auto * const marker = reinterpret_cast<AudioEventClassTag *>(&answer);
	ScoreClass::Sound.EventType = marker;
	Calls.clear();
	WindowLongAsked = 0;
	Check("0x423: 0", ScoreClass::Dialog_Procedure(dialog, 0x111, 0x423, reinterpret_cast<std::intptr_t>(Item(0x423))) == 0);
	Check("0x423: the answer 1, the sound ended", answer == 1 && ScoreClass::Sound.EventType == nullptr
		&& Calls.empty() && WindowLongAsked == 1);
	answer = 0;
	ScoreClass::Sound.EventType = marker;
	ScoreClass::Dialog_Procedure(dialog, 0x111, 0x50423, reinterpret_cast<std::intptr_t>(Item(0x423)));
	Check("0x423 with a notification: the low word decides", answer == 1 && ScoreClass::Sound.EventType == nullptr);
	answer = 0;
	ScoreClass::Sound.EventType = marker;
	ScoreClass::Dialog_Procedure(dialog, 0x111, 0x425, reinterpret_cast<std::intptr_t>(Item(0x425)));
	Check("another control: nothing", answer == 0 && ScoreClass::Sound.EventType == marker && Calls.empty());
	ScoreClass::Sound.EventType = nullptr;
	WindowLongAsked = 0;
	Check("a message not handled: 0, nothing", ScoreClass::Dialog_Procedure(dialog, 0x113, 1, 0) == 0
		&& Calls.empty() && WindowLongAsked == 1);

	Platform::SendMessageHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	W23dStage::Remove();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_score: all checks passed\n");
	return 0;
}
