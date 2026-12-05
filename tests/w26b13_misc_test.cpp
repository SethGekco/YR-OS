// The rest of batch w26b13 (wave 26): the build's initials and tag, the
// input method helpers (a candidate appended only under Fixes: the
// executable reads a block it never fills; the result string sent unit by
// unit; open and close), PlayerProfile's widen and narrow, the session's
// game kind tests, the online lists' and dictionaries' exit routines
// (GlobalList and ~Dictionary: their types not trivially destructible; the
// bodies are pinned by tests/w26b12_wolexit_test.cpp and the dictionary
// tests), and the chat filter's neighbours (spaces, the user search, the
// talk tests, the filter commands, the buddy and squad tests, a user's
// address). Expected values by hand from the disassembly.
// VERIFIES 0x777B80
// VERIFIES 0x777BB0
// VERIFIES 0x777E40
// VERIFIES 0x777F90
// VERIFIES 0x778130
// VERIFIES 0x778150
// VERIFIES 0x779650
// VERIFIES 0x779670
// VERIFIES 0x77B280
// VERIFIES 0x77CF60
// VERIFIES 0x77C900
// VERIFIES 0x77C960
// VERIFIES 0x77C9C0
// VERIFIES 0x77CE70
// VERIFIES 0x77CED0
// VERIFIES 0x77CB00
// VERIFIES 0x77CCD0
// VERIFIES 0x77D140
// VERIFIES 0x77D210
// VERIFIES 0x77D240
// VERIFIES 0x77D290
// VERIFIES 0x77D2A0
// VERIFIES 0x77D2E0
// VERIFIES 0x77D350
// VERIFIES 0x77D3A0
// VERIFIES 0x77D3F0
// VERIFIES 0x77D490
// VERIFIES 0x77D720
#include "w20w_strings.h"
#include "game/buildinfo.h"
#include "ipx/ipxaddressclass.h"
#include "platform/ime.h"
#include "platform/imestatus.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"
#include "wol/accept.h"
#include "wol/chatfilter.h"
#include "wol/dictionaries.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/matchrequest.h"
#include "wol/pings.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <vector>

// The exit routines: the statics' destructors.
static_assert(std::is_same_v<decltype(WOL::Buddies), WOL::GlobalList<Wstring>>, "0x77C900");
static_assert(std::is_same_v<decltype(WOL::BuddyFinds), WOL::GlobalList<Wstring>>, "0x77C960");
static_assert(std::is_same_v<decltype(WOL::LadderQueries), WOL::GlobalList<Wstring>>, "0x77C9C0");
static_assert(std::is_same_v<decltype(WOL::PingQueue), WOL::GlobalList<Wstring>>, "0x77CE70");
static_assert(std::is_same_v<decltype(WOL::PendingPings), WOL::GlobalList<Wstring>>, "0x77CED0");
static_assert(!std::is_trivially_destructible_v<WOL::GlobalList<Wstring>>, "GlobalList");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BuddyStates)>, "0x77CB00");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BuddyChannels)>, "0x77CCD0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::HeldProfile)>, "0x77D140");

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestBuildInfo()
{
	char initials[4] = {'x', 'x', 'x', 'x'};
	Check("initials: g", BuildInfo::Builder_Initials(initials) == initials && initials[0] == 'g' && initials[1] == 0
		&& initials[2] == 0 && initials[3] == 'x');
	char tag[64];
	Check("tag: g-25", BuildInfo::Build_Tag(tag) == tag && std::strcmp(tag, "g-25") == 0);
	char saved[sizeof(BuildInfo::Builder)];
	std::memcpy(saved, BuildInfo::Builder, sizeof(saved));
	int const number = BuildInfo::Number;
	std::strcpy(BuildInfo::Builder, "gs_mallwoo");
	BuildInfo::Number = -7;
	BuildInfo::Builder_Initials(initials);
	Check("initials: the letter after the underscore", initials[0] == 'g' && initials[1] == 'm' && initials[2] == 0);
	BuildInfo::Build_Tag(tag);
	Check("tag: gm--7", std::strcmp(tag, "gm--7") == 0);
	std::memcpy(BuildInfo::Builder, saved, sizeof(saved));
	BuildInfo::Number = number;
}

int CandidateCalls = 0;
std::vector<std::uintptr_t> SentUnits;
std::vector<int> OpenCalls;

void TestIME()
{
	void * const context = reinterpret_cast<void *>(0x1C);
	Platform::ImeCandidateListHandler = [](void *, unsigned index, void * list, unsigned size) -> unsigned {
		++CandidateCalls;
		if (index != 3) {
			return 0;
		}
		unsigned char block[0x30] = {};
		std::uint32_t const words[6] = {0x30, 0, 2, 1, 0, 2};
		std::memcpy(block, words, sizeof(words));
		std::uint32_t const offsets[2] = {0x20, 0x28};
		std::memcpy(block + 0x18, offsets, sizeof(offsets));
		std::memcpy(block + 0x20, "ab", 3);
		std::memcpy(block + 0x28, "cdefg", 6);
		if (list != nullptr && size >= sizeof(block)) {
			std::memcpy(list, block, sizeof(block));
		}
		return sizeof(block);
	};
	char buffer[16] = "x";
	OwnerDraw::AppendIMECandidate(nullptr, 3, buffer, sizeof(buffer));
	Check("candidate: no context, nothing", CandidateCalls == 0 && std::strcmp(buffer, "x") == 0);
	OwnerDraw::AppendIMECandidate(context, 4, buffer, sizeof(buffer));
	Check("candidate: no list, nothing", CandidateCalls == 1 && std::strcmp(buffer, "x") == 0);
	if constexpr (Fixes::Enabled) {
		CandidateCalls = 0;
		OwnerDraw::AppendIMECandidate(context, 3, buffer, sizeof(buffer));
		Check("fix: the selected candidate appended", CandidateCalls == 2 && std::strcmp(buffer, "xcdefg") == 0);
		OwnerDraw::AppendIMECandidate(context, 3, buffer, 9);
		Check("fix: strncat, then the size's last byte ended", std::strcmp(buffer, "xcdefgcd") == 0);
	}
	Platform::ImeCandidateListHandler = nullptr;

	Unsorted::hIMC = nullptr;
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
								   std::intptr_t lParam) -> std::intptr_t {
		if (window == reinterpret_cast<void *>(0x77) && message == 0x4D9
			&& static_cast<std::intptr_t>(wParam) == lParam) {
			SentUnits.push_back(wParam);
		}
		return 0;
	};
	Platform::ImeCompositionHandler = [](void *, unsigned index, void * text, unsigned length) -> long {
		if (index != 0x800 || length != 0x200) {
			return -1;
		}
		std::memcpy(text, "hiXX", 4); // the length cuts it
		return 2;
	};
	OwnerDraw::SendIMEResult(reinterpret_cast<void *>(0x77));
	Check("result: no context, nothing", SentUnits.empty());
	Unsorted::hIMC = context;
	OwnerDraw::SendIMEResult(reinterpret_cast<void *>(0x77));
	Check("result: each unit sent", SentUnits.size() == 2 && SentUnits[0] == 'h' && SentUnits[1] == 'i');
	SentUnits.clear();
	Platform::ImeCompositionHandler = [](void *, unsigned, void *, unsigned) -> long { return 0; };
	OwnerDraw::SendIMEResult(reinterpret_cast<void *>(0x77));
	Check("result: no result, nothing", SentUnits.empty());
	Platform::ImeCompositionHandler = nullptr;
	Platform::SendMessageHandler = nullptr;

	Platform::ImeOpenStatusHandler = [](void * handle, int open) {
		OpenCalls.push_back(handle == reinterpret_cast<void *>(0x1C) ? open : -1);
		return 1;
	};
	Unsorted::hIMC = nullptr;
	OwnerDraw::CloseIME();
	OwnerDraw::OpenIME();
	Check("open status: no context, nothing", OpenCalls.empty());
	Unsorted::hIMC = context;
	OwnerDraw::CloseIME();
	OwnerDraw::OpenIME();
	Check("open status: closed, opened", OpenCalls.size() == 2 && OpenCalls[0] == 0 && OpenCalls[1] == 1);
	Unsorted::hIMC = nullptr;
	Platform::ImeOpenStatusHandler = nullptr;
}

void TestProfile()
{
	Wstring const narrow("Oct 5");
	WideWstring wide;
	PlayerProfile::Widen(narrow, wide);
	WideChar const * const w = wide.PeekBuffer();
	Check("widen", w != nullptr && w[0] == u'O' && w[3] == u' ' && w[4] == u'5' && w[5] == 0);
	WideWstring const text(u"Nov 6");
	Wstring out;
	PlayerProfile::Narrow(text, out);
	Check("narrow", out.PeekBuffer() != nullptr && std::strcmp(out.PeekBuffer(), "Nov 6") == 0);
}

void TestKinds()
{
	int const saved = SessionClass::Instance.unknown_0C;
	char const classes[8] = {0, 1, 1, 2, 1, 1, 0, 1};
	bool ok = true;
	for (int kind = 0; kind < 8; ++kind) {
		SessionClass::Instance.unknown_0C = kind;
		ok = ok && WOL::Game_Kind_Class() == classes[kind] && WOL::Is_Game_Kind_2() == (kind == 2);
	}
	Check("game kinds", ok);
	SessionClass::Instance.unknown_0C = saved;
}

WOL::TUser User(char const * name, char const * squad, unsigned flags)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof(user.name) - 1);
	std::strncpy(user.squadname, squad, sizeof(user.squadname) - 1);
	user.flags = flags;
	return user;
}

void TestChat()
{
	char text[] = "a b  c ";
	WOL::Spaces_To_Underscores(text);
	Check("spaces", std::strcmp(text, "a_b__c_") == 0);

	Check("find user: none", WOL::Find_User(Wstring("bob")) == -1);
	WOL::Users.Insert(User("ann", "", 0), 0);
	WOL::Users.Insert(User("bob", "", 0), 1);
	WOL::Users.Insert(User("bob", "", 0), 2);
	Check("find user: the first, without case", WOL::Find_User(Wstring("BOB")) == 1
		&& WOL::Find_User(Wstring("ann")) == 0 && WOL::Find_User(Wstring("cy")) == -1);
	WOL::Users.Clear();

	WOL::TUser const plain = User("ann", "Clan", 0);
	WOL::TUser const flagged = User("bob", "CLAN", 1);
	int const latin = WOL::DisplayLatin;
	int const asian = WOL::DisplayAsian;
	WOL::DisplayLatin = 1;
	WOL::DisplayAsian = 0;
	WideWstring const english(u"hello");
	WideChar const kanji[] = {0x4E2D, 0};
	WideWstring const other(kanji);
	Check("latin talk: none, flagged, by DisplayLatin", !WOL::Shows_Latin_Talk_From(nullptr)
		&& WOL::Shows_Latin_Talk_From(&flagged) && WOL::Shows_Latin_Talk_From(&plain));
	Check("talk text: by the text", !WOL::Shows_Talk_Text(nullptr, english) && WOL::Shows_Talk_Text(&flagged, other)
		&& WOL::Shows_Talk_Text(&plain, english) && !WOL::Shows_Talk_Text(&plain, other));
	WOL::DisplayLatin = 0;
	WOL::DisplayAsian = 1;
	Check("talk: the other way", !WOL::Shows_Latin_Talk_From(&plain) && !WOL::Shows_Talk_Text(&plain, english)
		&& WOL::Shows_Talk_Text(&plain, other));
	WOL::DisplayLatin = latin;
	WOL::DisplayAsian = asian;

	{
		W20wStrings::Scope strings({{"TXT_BUDDY_FILTER", u"/buddies"}, {"TXT_CLAN_FILTER", u"/clan"}});
		Check("buddy filter", WOL::Is_Buddy_Filter(u"/BUDDIES on") && WOL::Is_Buddy_Filter(u"/buddies")
			&& !WOL::Is_Buddy_Filter(u"/budd") && !WOL::Is_Buddy_Filter(u"/clan"));
		Check("clan filter", WOL::Is_Clan_Filter(u"/Clan x") && !WOL::Is_Clan_Filter(u"/cla")
			&& !WOL::Is_Clan_Filter(u"/buddies"));
	}

	Check("buddy: none listed", !WOL::Is_Buddy_User(&plain));
	WOL::Buddies.Insert(Wstring("cy"), 0);
	WOL::Buddies.Insert(Wstring("ann"), 1);
	WOL::TUser const shouting = User("ANN", "", 0);
	Check("buddy: case kept", WOL::Is_Buddy_User(&plain) && !WOL::Is_Buddy_User(&shouting)
		&& !WOL::Is_Buddy_User(&flagged) && !WOL::Is_Buddy_User(nullptr));
	WOL::Buddies.Clear();

	WOL::TUser const stranger = User("cy", "other", 0);
	Check("same squad", WOL::Same_Squad(&plain, &flagged) && !WOL::Same_Squad(&plain, &stranger)
		&& !WOL::Same_Squad(nullptr, &plain) && !WOL::Same_Squad(&plain, nullptr));

	WOL::TUser addressed = User("dee", "", 0);
	unsigned char const ip[4] = {10, 1, 2, 3};
	std::memcpy(&addressed.ipaddr, ip, 4);
	IPXAddressClass const address = WOL::User_Address(&addressed);
	unsigned char network[4] = {9, 9, 9, 9};
	unsigned char node[6] = {9, 9, 9, 9, 9, 9};
	address.Get(network, node);
	// Network number 0 (or port 0 in its first two bytes, by Protocol).
	Check("address: the ip's bytes as the node", network[0] == 0 && network[1] == 0 && node[0] == 10
		&& node[1] == 1 && node[2] == 2 && node[3] == 3 && node[4] == 0 && node[5] == 0);
}

} // namespace

int main()
{
	TestBuildInfo();
	TestIME();
	TestProfile();
	TestKinds();
	TestChat();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
