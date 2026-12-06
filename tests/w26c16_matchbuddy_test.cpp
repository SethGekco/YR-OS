// The match buddy dialog's procedure (0x7A29E0, converted in wave 24w,
// checked against the pseudocode and marked in wave 26 c16): the paths
// tests/w24w_matchbuddy_test.cpp leaves out, on the same stage (dialog
// 0x122). WM_INITDIALOG without init data keeps nothing; WM_DRAWITEM
// answers 1. Yes (1): when the chat object makes the opponent a buddy
// itself (so he may no longer be added), nothing is kept or looked for
// but the ladder queries are sent; when the player is the opponent, not
// even those. A pending find 10 seconds old is dropped and the opponent
// looked for; one whose time is ahead of the clock counts as old too (the
// difference compared unsigned); one 2 seconds old keeps the opponent
// waiting in BuddyFinds. No (2) unchecked: asked again, ended with 2.
// Expected values by hand from the disassembly.
// VERIFIES 0x7A29E0
#include "w24u_b_standins.h"
#include "w24u_paint_standins.h"
#include "file/rawfileclass.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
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
#include <ctime>
#include <string>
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

// A chat object that, when asked to add a buddy, may put him in Buddies
// itself (as a server answer would).
struct BuddyChat : W19nFakeChat
{
	std::vector<std::string> Added;
	bool Keeps = false;
	long OPENYR_SYSTEM_CALL RequestBuddyAdd(WOL::TUser * user) override
	{
		Added.emplace_back(user->name);
		if (Keeps) {
			WOL::Buddies.Insert(Wstring(user->name), WOL::Buddies.Count);
		}
		return 0;
	}
};

int Checked = 0;

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (window == W23dStage::Item(0x6F9) && message == 0xF0) { // BM_GETCHECK
		return Checked;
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
		if (names[static_cast<std::size_t>(i)] != list.Items[i].PeekBuffer()) {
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

int Now()
{
	return static_cast<int>(std::time(nullptr));
}

} // namespace

int main()
{
	mkdir("w26c16_matchbuddy.d", 0755);
	if (chdir("w26c16_matchbuddy.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	W23dStage::Install();
	W23dStage::Answer = &On_Send;
	W24uPaint::StandIns paint;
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
		Platform::Set_Window_Long(dialog, 8, 0x1234);
		WOL::Match_Buddy_Proc(dialog, 0x110, 0, 0);
		Check("WM_INITDIALOG without init data: nothing kept", Platform::Get_Window_Long(dialog, 8) == 0x1234);
		Init(dialog, control);
		// The draw itself is the owner-draw code's: without the screens it
		// returns at once.
		Surface * const savedPrimary = DSurface::Primary;
		DSurface::Primary = nullptr;
		OwnerDraw::DrawItemStruct item;
		Check("WM_DRAWITEM 1", WOL::Match_Buddy_Proc(dialog, 0x2B, 0, reinterpret_cast<std::intptr_t>(&item)) == 1);
		DSurface::Primary = savedPrimary;
		Check("WM_DRAWITEM: not ended", !control.IsDone());
	}
	{
		// The chat object makes him a buddy: the second test fails.
		chat.Keeps = true;
		WOL::LadderQueries.Insert(Wstring("x"), 0);
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		Check("Yes, kept by the chat 0", WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0) == 0);
		Check("Yes, kept by the chat: ended with 1", control.IsDone() && control.GetResult() == 1);
		Check("Yes, kept by the chat: asked once, not kept again", chat.Added == std::vector<std::string>{"rival"}
			&& Same(WOL::Buddies, {"rival"}) && WOL::BuddyFinds.Count == 0 && chat.Finds.empty());
		Check("Yes, kept by the chat: the ladder queries sent", netUtil.LadderLists.size() == 1
			&& netUtil.LadderLists[0].find(" x") != std::string::npos && WOL::LadderQueries.Count == 0);
		chat.Keeps = false;
	}
	{
		// The player himself: not even the ladder queries.
		InitialValues::g_b76ac4 = Wstring("Me");
		WOL::LadderQueries.Insert(Wstring("y"), 0);
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0);
		Check("Yes, himself: ended with 1, the queries left", control.IsDone() && control.GetResult() == 1
			&& netUtil.LadderLists.size() == 1 && Same(WOL::LadderQueries, {"y"}) && chat.Added.size() == 1);
		WOL::LadderQueries.Clear();
	}
	{
		// A find 10 seconds old: dropped, the opponent looked for.
		InitialValues::g_b76ac4 = Wstring("pal");
		WOL::BuddyFindName = Wstring("old");
		int const before = Now();
		WOL::LastFindTime = before - 10;
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0);
		Check("Yes, an old find: looked for", chat.Finds == std::vector<std::string>{"pal"}
			&& std::strcmp(WOL::BuddyFindName.PeekBuffer(), "pal") == 0 && WOL::BuddyFinds.Count == 0
			&& WOL::LastFindTime >= before && WOL::LastFindTime <= Now());
		Check("Yes, an old find: kept, one query", Same(WOL::Buddies, {"rival", "pal"}) && netUtil.LadderLists.size() == 2
			&& control.GetResult() == 1);
	}
	{
		// A find whose time is ahead of the clock: the difference, unsigned,
		// is huge, so it counts as old.
		InitialValues::g_b76ac4 = Wstring("ally");
		WOL::LastFindTime = Now() + 100;
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0);
		Check("Yes, a find ahead of the clock: looked for", chat.Finds == std::vector<std::string>{"pal", "ally"}
			&& std::strcmp(WOL::BuddyFindName.PeekBuffer(), "ally") == 0 && WOL::LastFindTime <= Now());
	}
	{
		// A find 2 seconds old: the opponent waits in BuddyFinds.
		InitialValues::g_b76ac4 = Wstring("chum");
		WOL::LastFindTime = Now() - 2;
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		WOL::Match_Buddy_Proc(dialog, 0x111, 1, 0);
		Check("Yes, a recent find: waiting", chat.Finds.size() == 2 && Same(WOL::BuddyFinds, {"chum"})
			&& std::strcmp(WOL::BuddyFindName.PeekBuffer(), "ally") == 0
			&& Same(WOL::Buddies, {"rival", "pal", "ally", "chum"}) && netUtil.LadderLists.size() == 4);
	}
	{
		// No, unchecked: asked again; nobody asked.
		Write_Profile("[Ask]\nAddMatchBuddies=no\n");
		Checked = 0;
		InitialValues::g_b76ac4 = Wstring("pest");
		SimpleWonlineDialogControl control;
		Init(dialog, control);
		Check("No 0", WOL::Match_Buddy_Proc(dialog, 0x111, 2, 0) == 0);
		Check("No, unchecked: asked again, ended with 2", WOL::Ask_Add_Match_Buddies() && control.IsDone()
			&& control.GetResult() == 2 && chat.Added.size() == 4 && netUtil.LadderLists.size() == 4);
	}
	Platform::Set_Window_Long(dialog, 8, 0);
	UI::CloseDialog(dialog, 0);

	Reset_Lists();
	InitialValues::g_b73e40 = Wstring("");
	InitialValues::g_b76ac4 = Wstring("");
	WOL::Chat = savedChat;
	W23dStage::Remove();
	unlink("wolinfoMD.ini");
	if (chdir("..") != 0) {
		std::printf("FAIL leaving the directory\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("w26c16_matchbuddy: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
