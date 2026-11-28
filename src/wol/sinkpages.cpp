// The chat sink's page answers (wave 24w, fork S): slot 28 OnPaged and
// slot 44 OnPagedUnicode, and the pager name their reply line is given
// (wol/sinkpages.h).

#include "wol/sinkpages.h"

#include "audio/vocclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "pending/seams_wol.h"
#include "platform/mouse.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/wol.h"
#include "session/wolaway.h"
#include "ui/gadgetclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "wol/chatfilter.h"
#include "wol/eventsinks.h"
#include "wol/sinkcommon.h"
#include "wol/sinkusers.h"

#include <cstdint>
#include <cstring>

namespace {

using WOL::Sink::W;

// The pages' lines: "(name) text" (0x84B020), in white (the word at
// 0x7EEF40).
WideChar const * PageFormat()
{
	return W(u"(%hs) %s");
}

constexpr int PageColor = 0xFFFFFF; // 0x7EEF40

// The page reply dialog (0x11E) and the controls the slots ask it for:
// the chat output 0x53F, the other chat output 0x5B5, the reply line
// 0x718.
constexpr int PageDialog = 0x11E;

char const * Dialog(int id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// (?) Whether talk from `user` is shown at all, as eventsinks.cpp's copy:
// not without a user; a flagged user's (flags bit 0) always; else with the
// dialog of value 0xC2 or 0xC9 up (FindDialog, 0x775940); else by
// DisplayLatin, or for text that cannot be narrowed
// (WideWstring::IsNarrowable, 0x7B7D90) DisplayAsian. Inline in both
// slots. Named by behavior.
bool Talk_Shown(WOL::TUser const * user, WideWstring const & text)
{
	if (user == nullptr) {
		return false;
	}
	if ((user->flags & 1) != 0) {
		return true;
	}
	if (UI::FindDialog(0xC2) != nullptr || UI::FindDialog(0xC9) != nullptr) {
		return true;
	}
	return (text.IsNarrowable() ? WOL::DisplayLatin : WOL::DisplayAsian) != 0; // 0xB779C0, 0xB779DC
}

// A chat line's time on the message list: the rules' MessageDelay minutes
// in frames (x 900, 0x7E27F8), chopped (_ftol 0x7C5F00).
int Message_Time()
{
	return FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // 0x8871E0, +0x14C0
}

// A line on the message list: no name, colour 0, the gadgets' colour
// scheme `scheme`, style 0x16 (0x5D3BA0 on 0xA8BC60).
void List_Message(WideChar const * text, int scheme)
{
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x16, Message_Time(), false);
}

// The page told outside a game frame, the same in both slots: the dialog
// stack walked down from the top dialog (0x775B10, 0x7759B0); the first
// with a chat output (control 0x53F) gets the line
// (NetShare::Print_To_Chat_Output, 0x5E2700) and ends the walk; one with
// only control 0x5B5 has the line sent there (Print_To_Chat_Output_5B5,
// 0x5E2790) and the walk goes on. When none has 0x53F the mouse is
// released (ReleaseCapture 0x7E13F8), the dialog frame drawn (0x52FEC0)
// and the page reply dialog 0x11E opened (0x622650, its procedure
// 0x79DB50); `checked` (OnPaged's) tests it was made before it is focused
// (SetFocus 0x7E13CC), given the line and shown (ShowWindow 0x7E1498),
// OnPagedUnicode does all three on what came back. Either way the dialog's
// reply line (control 0x718) is then sent message 0x4B4 with the pager
// name of its chat output (Selected_Pager_Name, 0x79DA90).
void Tell_Page(char const * name, WideChar const * text, bool checked)
{
	void * dialog = UI::GetTopDialog(); // 0x775B10
	while (dialog != nullptr) {
		if (Platform::Get_Dialog_Item(dialog, 0x53F) != nullptr) { // GetDlgItem 0x7E14A8
			NetShare::Print_To_Chat_Output(PageColor, PageFormat(), name, text); // 0x5E2700
			break;
		}
		if (Platform::Get_Dialog_Item(dialog, 0x5B5) != nullptr) {
			NetShare::Print_To_Chat_Output_5B5(PageColor, PageFormat(), name, text); // 0x5E2790
		}
		dialog = UI::GetDialogBelow(dialog); // 0x7759B0
	}
	if (dialog == nullptr) {
		Platform::Mouse_ReleaseCapture(); // ReleaseCapture 0x7E13F8
		Draw_Dialog_Frame(nullptr, true);  // 0x52FEC0
		dialog = UI::BeginDialog(Dialog(PageDialog), &Seam::Page_Reply_Proc, 0); // 0x622650; 0x79DB50
		if (!checked || dialog != nullptr) {
			Platform::Set_Focus(dialog); // 0x7E13CC
			NetShare::Print_To_Chat_Output(PageColor, PageFormat(), name, text); // 0x5E2700
			Platform::Show_Window(dialog, 1); // 0x7E1498
		}
	}
	Wstring const pager = WOL::Selected_Pager_Name(Platform::Get_Dialog_Item(dialog, 0x53F)); // 0x79DA90
	void * const reply = Platform::Get_Dialog_Item(dialog, 0x718);
	Platform::Send_Message(reply, 0x4B4, 0, reinterpret_cast<std::intptr_t>(pager.PeekBuffer())); // 0x7B5440; 0x7E14A4
}

// The end of both slots: the away message paged back to `user` while away
// (IsAway 0xB77E40: the chat object's slot +0xEC with AwayMessage,
// 0xB76230) and the rules' IncomingMessage sound played (0x750920).
void Answer_Page(WOL::TUser * user)
{
	if (WOL::IsAway) {
		WOL::Chat->RequestPrivateUnicodeMessage(user, WOL::AwayMessage.PeekBuffer()); // 0xAC116C, +0xEC; 0x7B7100
	}
	VocClass::PlayGlobal(RulesClass::Instance->IncomingMessage, 0x2000, 1.0f, nullptr); // 0x8871E0, +0x6AC; 0x750920
}

} // namespace

// gamemd 0x79DA90 WOL::Selected_Pager_Name(HWND) (?)
Wstring WOL::Selected_Pager_Name(void * list)
{
	int index = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL; 0x7E14A4
	if (index == -1) {
		index = 0;
	}
	while (index < static_cast<int>(Platform::Send_Message(list, 0x18B, 0, 0))) { // LB_GETCOUNT
		WideWstring line;
		OwnerDraw::Get_List_Item_Wide_Text(list, index, &line); // 0x623F60
		if (line.GetChar(0) == u'(' && line.ResizeToChar(u')')) { // 0x7B7180; 0x7B7980
			line.RemoveCharacter(u'('); // 0x7B6E20
			Wstring name;
			name.FromWide(line); // 0x7B7F90 (on the result object)
			return name;
		}
		++index;
	}
	return Wstring(InitialValues::g_b76e24); // 0x7B4690
}

// gamemd 0x7A9200 CChatEventSink::OnPaged(HRESULT, TUser *, LPSTR)
long WOL::CChatEventSink::OnPaged(int res, TUser * User, char * message)
{
	if (res < 0) {
		return 0;
	}
	// The wide copy is built in a stack slot without a constructor there
	// (FromNarrow, 0x7B7ED0, over a narrow copy, 0x7B4630 / 0x7B46F0);
	// constructed empty here.
	WideWstring wide;
	wide.FromNarrow(Wstring(message));
	if (!Talk_Shown(User, wide) || !Shows_Talk_From(User)) { // 0x77D4C0
		return 0;
	}
	std::strcpy(LastPagerName, User->name); // 0xB77E30; +0x24
	if (ChatMuted) { // 0xB77DC1
		// In a game frame: the line and TXT_HOW_TO_REPLY on the message
		// list, the sidebar redrawn, the line to control 0x5B5's chat
		// output, PagedTimer started with 300 ticks.
		WideChar text[256];
		// Modelling: swprintf (0x7CA564) is unbounded there.
		Sink::Format(text, 256, PageFormat(), User->name, wide.PeekBuffer()); // 0x7B7100
		int const scheme = GadgetClass::GetColorScheme(); // 0x4E12D0
		List_Message(text, scheme);
		List_Message(Wonline_Text("TXT_HOW_TO_REPLY", 0x1F82), scheme); // 0x84B00C; 0x734E60
		MapClass::Instance.RedrawSidebar(0); // 0x87F7E8; 0x4F42F0
		NetShare::Print_To_Chat_Output_5B5(PageColor, PageFormat(), User->name, wide.PeekBuffer()); // 0x5E2790
		// Modelling: the timer is copied from a stack temporary whose clock
		// word is never set; that word carries no data (runtime/timer.h)
		// and is left as it is.
		PagedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0xB76478; 0x6C8C40
		PagedTimer.TimeLeft = 300; // 0xB76480
	} else {
		Tell_Page(User->name, wide.PeekBuffer(), true);
	}
	Answer_Page(User);
	return 0;
}

// gamemd 0x7A9550 CChatEventSink::OnPagedUnicode(HRESULT, TUser *, wchar_t *)
long WOL::CChatEventSink::OnPagedUnicode(int res, TUser * User, WideChar * message)
{
	if (res < 0) {
		return 0;
	}
	bool shown = false;
	{
		WideWstring const copy(message); // 0x7B66D0 / 0x7B6760
		shown = Talk_Shown(User, copy);
	}
	if (!shown || !Shows_Talk_From(User)) { // 0x77D4C0
		return 0;
	}
	if (ChatMuted) { // 0xB77DC1
		// In a game frame: the line on the message list, the sidebar
		// redrawn, the line to control 0x5B5's chat output (no reply hint,
		// no pager name, no timer).
		WideChar text[256];
		// Modelling: swprintf (0x7CA564) is unbounded there.
		Sink::Format(text, 256, PageFormat(), User->name, message);
		int const scheme = GadgetClass::GetColorScheme(); // 0x4E12D0
		List_Message(text, scheme);
		MapClass::Instance.RedrawSidebar(0); // 0x87F7E8; 0x4F42F0
		NetShare::Print_To_Chat_Output_5B5(PageColor, PageFormat(), User->name, message); // 0x5E2790
	} else {
		Tell_Page(User->name, message, false);
	}
	Answer_Page(User);
	return 0;
}
