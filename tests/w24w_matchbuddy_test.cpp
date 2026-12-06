// The match buddy dialog's procedure (wave 24w; 0x7A29E0, outside the
// ledger, so no VERIFIES) and the setter it calls (0x779A40, marked in
// wave 26), on the w23d stage (dialog 0x122). WM_INITDIALOG keeps the
// control; WM_ERASEBKGND and WM_PAINT answer 1, the paint validating the
// window last; 0x497 puts the question (WOL:AddBuddyQuery with the opponent's
// name through %hs) to control 0x71B as 0x4B2; another command 0. No (2)
// with "do not ask again" (0x6F9) checked: AddMatchBuddies written "no",
// the control ended with 2, nobody asked. Yes (1), unchecked: written
// "yes"; the player himself as the opponent: nothing asked, no ladder
// queries, ended with 1; a new opponent: asked as a buddy (RequestBuddyAdd
// with the name), kept in Buddies and LadderQueries, looked for at once
// (RequestFind, BuddyFindName, BuddyFinds emptied), one ladder query
// (LadderQueries emptied); a second one within 5 seconds of the find:
// asked and kept, left in BuddyFinds, no find; one already a buddy:
// nothing asked, no ladder query. Expected values by hand from the
// disassembly (/tmp/w24w_P_7a29e0.s, /tmp/w24w_P_779a40.s).
// VERIFIES 0x779A40
#include "w24u_b_standins.h"
#include "w24u_paint_standins.h"
#include "file/rawfileclass.h"
#include "game/initialvalues.h"
#include "platform/window.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"
#include "w19n_fakechat.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/dialogcontrols.h"
#include "wol/flowcommon.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/wolmain.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <sys/stat.h>
#include <unistd.h>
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

struct BuddyChat : W19nFakeChat
{
	std::vector<std::string> Added;
	long OPENYR_SYSTEM_CALL RequestBuddyAdd(WOL::TUser * user) override
	{
		Added.emplace_back(user->name);
		return 0;
	}
};

int Checked = 0;
std::u16string Question;
std::vector<std::pair<void *, void const *>> Validated;

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x6F9) && message == 0xF0) { // BM_GETCHECK
		return Checked;
	}
	if (window == W23dStage::Item(0x71B) && message == 0x4B2) {
		Question = reinterpret_cast<char16_t const *>(lParam);
	}
	return 0;
}

std::intptr_t Init(void * dialog, OwnerDraw::DialogControl & control)
{
	// UI::BeginDialog's init block: the control's pointer at +4.
	unsigned char block[4 + sizeof(void *)] = {};
	OwnerDraw::DialogControl * const pointer = &control;
	std::memcpy(block + 4, &pointer, sizeof pointer);
	return WOL::Match_Buddy_Proc(dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(block));
}

void Write_Profile(char const * text)
{
	RawFileClass file("wolinfoMD.ini");
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

bool Same(WOL::List<Wstring> const & list, std::vector<std::string> const & names)
{
	if (list.Count != static_cast<int>(names.size())) {
		return false;
	}
	for (int i = 0; i < list.Count; ++i) {
		if (names[i] != list.Items[i].PeekBuffer()) {
			return false;
		}
	}
	return true;
}

void Reset_Lists()
{
	WOL::Buddies.Clear();
	WOL::BuddyFinds.Clear();
	WOL::LadderQueries.Clear();
	WOL::BuddyFindName.ReleaseBuffer();
	WOL::LastFindTime = 0;
}

} // namespace

int main()
{
	mkdir("w24w_matchbuddy.d", 0755);
	if (chdir("w24w_matchbuddy.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	W23dStage::Install();
	W23dStage::Answer = &On_Send;
	// The paint's screen and picture, which the game always has (FIX
	// PaintNoScreen, FIX PaintNoPicture).
	W24uPaint::StandIns paint;
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		Validated.emplace_back(window, rect);
		return 1;
	};
	W20wStrings::Scope strings({{"WOL:AddBuddyQuery", u"Add %hs?"}});
	BuddyChat chat;
	WOL::IChat * const savedChat = WOL::Chat;
	WOL::Chat = &chat;
	W21w::NetUtil netUtil;
	InitialValues::g_b73e40 = Wstring("me");
	InitialValues::g_b76ac4 = Wstring("rival");
	Reset_Lists();
	Write_Profile("[Ask]\n");

	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x122)),
		&WOL::Match_Buddy_Proc, 0);
	Check("opened", dialog != nullptr);

	{
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		Check("WM_INITDIALOG: the control kept",
			Platform::Get_Window_Long(dialog, 8) == reinterpret_cast<std::intptr_t>(&control));
		Check("WM_ERASEBKGND 1", WOL::Match_Buddy_Proc(dialog, 0x14, 0, 0) == 1);
		Validated.clear();
		Check("WM_PAINT 1", WOL::Match_Buddy_Proc(dialog, 0xF, 0, 0) == 1);
		// The owner-draw paint validates too; the procedure's own is last.
		Check("WM_PAINT: the dialog validated last", !Validated.empty() && Validated.back().first == dialog
			&& Validated.back().second == nullptr);
		Check("0x497 0", WOL::Match_Buddy_Proc(dialog, 0x497, 0, 0) == 0);
		Check("0x497: the question to 0x71B", Question == u"Add rival?");
		Check("another command 0", WOL::Match_Buddy_Proc(dialog, 0x111, 0x5C0, 0) == 0 && !control.IsDone());
		Check("another message 0", WOL::Match_Buddy_Proc(dialog, 0x200, 0, 0) == 0);

		Checked = 1;
		Check("No 0", WOL::Match_Buddy_Proc(dialog, 0x111, 2, 0) == 0);
		Check("No: ended with 2", control.IsDone() && control.GetResult() == 2);
		Check("No, checked: not asked again", !WOL::Ask_Add_Match_Buddies());
		Check("No: nobody asked", chat.Added.empty() && netUtil.LadderLists.empty());
	}
	{
		Checked = 0;
		InitialValues::g_b76ac4 = Wstring("ME");
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		Check("Yes, the player himself 0", WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0) == 0);
		Check("Yes, unchecked: asked again", WOL::Ask_Add_Match_Buddies());
		Check("Yes, the player himself: ended with 1", control.IsDone() && control.GetResult() == 1);
		Check("Yes, the player himself: nothing asked", chat.Added.empty() && chat.Finds.empty()
			&& WOL::Buddies.Count == 0 && netUtil.LadderLists.empty());
	}
	{
		InitialValues::g_b76ac4 = Wstring("rival");
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		Check("Yes, a new opponent 0", WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0) == 0);
		Check("Yes: ended with 1", control.IsDone() && control.GetResult() == 1);
		Check("Yes: asked as a buddy", chat.Added == std::vector<std::string>{"rival"});
		Check("Yes: a buddy", Same(WOL::Buddies, {"rival"}));
		Check("Yes: looked for at once", chat.Finds == std::vector<std::string>{"rival"}
			&& WOL::BuddyFinds.Count == 0 && std::strcmp(WOL::BuddyFindName.PeekBuffer(), "rival") == 0
			&& WOL::LastFindTime != 0);
		Check("Yes: one ladder query", netUtil.LadderLists.size() == 1
			&& netUtil.LadderLists[0].find("rival") != std::string::npos && WOL::LadderQueries.Count == 0);
	}
	{
		InitialValues::g_b76ac4 = Wstring("pal");
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		Check("Yes, a find pending 0", WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0) == 0);
		Check("Yes, a find pending: asked as a buddy", chat.Added == std::vector<std::string>{"rival", "pal"});
		Check("Yes, a find pending: kept, not looked for", Same(WOL::Buddies, {"rival", "pal"})
			&& Same(WOL::BuddyFinds, {"pal"}) && chat.Finds.size() == 1
			&& std::strcmp(WOL::BuddyFindName.PeekBuffer(), "rival") == 0);
		Check("Yes, a find pending: the ladder query", netUtil.LadderLists.size() == 2);
	}
	{
		InitialValues::g_b76ac4 = Wstring("Rival");
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		Check("Yes, already a buddy 0", WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0) == 0);
		Check("Yes, already a buddy: ended with 1", control.IsDone() && control.GetResult() == 1);
		Check("Yes, already a buddy: nothing asked", chat.Added.size() == 2 && WOL::Buddies.Count == 2
			&& netUtil.LadderLists.size() == 2);
	}
	Platform::Set_Window_Long(dialog, 8, 0);
	UI::CloseDialog(dialog, 0);

	Reset_Lists();
	InitialValues::g_b73e40 = Wstring("");
	InitialValues::g_b76ac4 = Wstring("");
	WOL::Chat = savedChat;
	Platform::ValidateRectHandler = nullptr;
	W23dStage::Remove();
	unlink("wolinfoMD.ini");
	if (chdir("..") != 0) {
		std::printf("FAIL leaving the directory\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("w24w_matchbuddy: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
