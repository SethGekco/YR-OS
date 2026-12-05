// The online code's small pieces no caller reaches (wave 26, w26b14):
// the channel tests (IsTournamentChannel: the tournament word or bit
// 0x100 of the reserved word; IsTeamLockedChannel bit 0x100,
// IsMatchChannel bit 0x800, IsTourChannel bit 0x1000; each false outside
// an internet game, SessionClass GameMode 4) and the files' checks
// exclusive-ored. Kick_User of a narrow name (the first of Users matching
// without case asked to be kicked; no match nothing; under Fixes no chat
// object nothing). The users' pings asked (nothing once GamePhase is not
// 0; each user's address at 1,000 ms; under Fixes nothing without the
// utility object). A user's lobby row cleared of its ping (the first
// player row whose node's name is the user's, case-sensitive: the ping
// control of that row asked of the lobby dialog 0xC2; nothing for no
// user, no match or no lobby). List<int>::Grow's second copy (nothing
// while Count is below Capacity; else twice Count, at least 10, the
// elements kept and the rest zeroed). The tour's getters and setters
// (the previous state's and campaign's addresses; the blocks' getters,
// and setters that delete the old block first), the lone `mov al, 1;
// ret`, and the exit routines of the tour's statics (the four side codes
// and four region codes, Wstrings; the two blocks; the four reference
// pointers): their types are not trivially destructible, and the codes
// are as their functions answer them. Expected values by hand from the
// disassembly.
// VERIFIES 0x77D910
// VERIFIES 0x77D990
// VERIFIES 0x77D9B0
// VERIFIES 0x77D9D0
// VERIFIES 0x77E780
// VERIFIES 0x7A2830
// VERIFIES 0x7A0D10
// VERIFIES 0x7A0DD0
// VERIFIES 0x7AEEC0
// VERIFIES 0x7B0290
// VERIFIES 0x7B0380
// VERIFIES 0x7B0310
// VERIFIES 0x7B0320
// VERIFIES 0x7B0340
// VERIFIES 0x7B0350
// VERIFIES 0x7B0430
// VERIFIES 0x7AF390
// VERIFIES 0x7AF3A0
// VERIFIES 0x7AF3B0
// VERIFIES 0x7AF3C0
// VERIFIES 0x7AF4C0
// VERIFIES 0x7AF4D0
// VERIFIES 0x7AF4E0
// VERIFIES 0x7AF4F0
// VERIFIES 0x7B00B0
// VERIFIES 0x7B00F0
// VERIFIES 0x7B0130
// VERIFIES 0x7B0170
// VERIFIES 0x7B01B0
// VERIFIES 0x7B01F0
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/gdlgsupp.h"
#include "ui/ui.h"
#include "w21w_fakes.h"
#include "wol/channelusers.h"
#include "wol/lists.h"
#include "wol/wdt.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_trivially_destructible_v<Wstring>, "the code statics' exit routines run ~Wstring");
static_assert(!std::is_trivially_destructible_v<WOL::OwnedBlock>, "the blocks' exit routines delete the block");
static_assert(!std::is_trivially_destructible_v<rc_ptr<WDTState>>, "the states' exit routines release them");
static_assert(!std::is_trivially_destructible_v<rc_ptr<WorldDominationTour::Campaign>>,
	"the campaigns' exit routines release them");

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

WOL::TUser User(char const * name, unsigned long address)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof user.name - 1);
	user.ipaddr = address;
	return user;
}

void Fill_Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

void Test_Channels()
{
	SessionClass & session = SessionClass::Instance;
	WOL::TChannel channel;
	channel.tournament = 1;
	channel.reserved = 0x1900; // 0x100, 0x800 and 0x1000
	session.GameMode = 3;
	Check("channels: not internet, all false", !WOL::IsTournamentChannel(&channel)
		&& !WOL::IsTeamLockedChannel(&channel) && !WOL::IsMatchChannel(&channel) && !WOL::IsTourChannel(&channel));
	session.GameMode = 4;
	Check("channels: internet, all true", WOL::IsTournamentChannel(&channel) && WOL::IsTeamLockedChannel(&channel)
		&& WOL::IsMatchChannel(&channel) && WOL::IsTourChannel(&channel));
	channel.reserved = 0;
	Check("channels: the tournament word alone", WOL::IsTournamentChannel(&channel)
		&& !WOL::IsTeamLockedChannel(&channel) && !WOL::IsMatchChannel(&channel) && !WOL::IsTourChannel(&channel));
	channel.tournament = 0;
	channel.reserved = 0x100;
	Check("channels: bit 0x100 alone", WOL::IsTournamentChannel(&channel) && WOL::IsTeamLockedChannel(&channel)
		&& !WOL::IsMatchChannel(&channel) && !WOL::IsTourChannel(&channel));
	channel.reserved = 0x800;
	Check("channels: bit 0x800 alone", !WOL::IsTournamentChannel(&channel) && !WOL::IsTeamLockedChannel(&channel)
		&& WOL::IsMatchChannel(&channel) && !WOL::IsTourChannel(&channel));
	channel.reserved = 0x1000;
	Check("channels: bit 0x1000 alone", !WOL::IsTournamentChannel(&channel) && !WOL::IsTeamLockedChannel(&channel)
		&& !WOL::IsMatchChannel(&channel) && WOL::IsTourChannel(&channel));
	channel.reserved = 0xFFFFE6FFu; // every other bit
	Check("channels: the other bits read nothing", !WOL::IsTournamentChannel(&channel)
		&& !WOL::IsTeamLockedChannel(&channel) && !WOL::IsMatchChannel(&channel) && !WOL::IsTourChannel(&channel));
	session.GameMode = 0;

	WOL::RulesCRC = 0x11110000u;
	WOL::ArtCRC = 0x00FF00FFu;
	WOL::AICRC = 0x0F0F0F0Fu;
	Check("files' checks", WOL::Files_CRC() == (0x11110000u ^ 0x00FF00FFu ^ 0x0F0F0F0Fu));
	WOL::RulesCRC = WOL::ArtCRC = WOL::AICRC = 0;
}

void Test_Kick()
{
	W21w::Chat chat;
	Fill_Users({User("Alpha", 1), User("bravo", 2), User("BRAVO", 3)});
	Wstring name("Bravo");
	WOL::Kick_User(name);
	Check("kick: the first match without case", chat.Kicks == std::vector<std::string>{"bravo"});
	Wstring other("Charlie");
	WOL::Kick_User(other);
	Check("kick: no match, nothing", chat.Kicks.size() == 1);
	WOL::Users.Clear();
	WOL::Kick_User(name);
	Check("kick: no users, nothing", chat.Kicks.size() == 1);
	if constexpr (Fixes::Enabled) {
		Fill_Users({User("Bravo", 2)});
		WOL::IChat * const saved = WOL::Chat;
		WOL::Chat = nullptr;
		WOL::Kick_User(name); // FIX WOLKickNarrowNullChat: nothing asked
		WOL::Chat = saved;
		Check("kick, no chat object (Fixes): nothing", chat.Kicks.size() == 1);
		WOL::Users.Clear();
	}
}

void Test_Pings()
{
	W21w::NetUtil util;
	Fill_Users({User("Alpha", 0x04030201u), User("Bravo", 0x08070605u)});
	WOL::GamePhase = 1;
	WOL::Request_User_Pings();
	Check("pings: none once the game is under way", util.Pings.empty());
	WOL::GamePhase = 0;
	WOL::Request_User_Pings();
	Check("pings: each user's address at 1,000 ms",
		util.Pings == std::vector<std::string>{"1.2.3.4/1000", "5.6.7.8/1000"});
	WOL::Users.Clear();
	WOL::Request_User_Pings();
	Check("pings: no users, none", util.Pings.size() == 2);
	if constexpr (Fixes::Enabled) {
		Fill_Users({User("Alpha", 0x04030201u)});
		WOL::INetUtil * const saved = WOL::NetUtil;
		WOL::NetUtil = nullptr;
		WOL::Request_User_Pings(); // FIX WOLRequestUserPingsNullNetUtil
		WOL::NetUtil = saved;
		Check("pings, no utility object (Fixes): none", util.Pings.size() == 2);
		WOL::Users.Clear();
	}
}

std::vector<std::pair<void *, int>> ItemAsks;

void Test_Clear_Ping()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType alpha{};
	NodeNameType bravo{};
	std::u16string const a = u"Alpha";
	std::u16string const b = u"Bravo";
	std::memcpy(alpha.Name, a.c_str(), (a.size() + 1) * sizeof(char16_t));
	std::memcpy(bravo.Name, b.c_str(), (b.size() + 1) * sizeof(char16_t));
	session.PlayerRowNodes[1] = &alpha;
	session.PlayerRowNodes[4] = &bravo;
	session.PlayerRowNodes[6] = &bravo; // a second row of the name: not reached
	char lobby = 0;
	UI::DialogStack[0].Window = &lobby;
	UI::DialogStack[0].Value = 0xC2;
	UI::DialogCount = 1;
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		ItemAsks.emplace_back(dialog, id);
		return nullptr;
	};

	WOL::TUser const user = User("Bravo", 0);
	WOL::Clear_User_Ping(&user);
	Check("clear ping: the row's control asked of the lobby",
		ItemAsks == std::vector<std::pair<void *, int>>{{&lobby, GDlgSupp::PingId(4)}});
	ItemAsks.clear();
	WOL::TUser const lower = User("bravo", 0);
	WOL::Clear_User_Ping(&lower);
	Check("clear ping: the names compared with case", ItemAsks.empty());
	WOL::Clear_User_Ping(nullptr);
	Check("clear ping: no user, nothing", ItemAsks.empty());
	UI::DialogCount = 0;
	WOL::Clear_User_Ping(&user);
	Check("clear ping: no lobby, nothing", ItemAsks.empty());

	Platform::DialogItemHandler = nullptr;
	UI::DialogStack[0] = UI::DialogStackEntry{};
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = nullptr;
	}
}

void Test_Grow()
{
	WOL::List<int> list;
	Check("grow: empty grows to 10", list.Grow() && list.Capacity == 10 && list.Items != nullptr && list.Count == 0);
	bool zeroed = true;
	for (int i = 0; i < 10; ++i) {
		zeroed = zeroed && list.Items[i] == 0;
	}
	Check("grow: the block zeroed", zeroed);
	Check("grow: not full, nothing", !list.Grow() && list.Capacity == 10);
	for (int i = 0; i < 10; ++i) {
		list.Items[i] = i + 1;
	}
	list.Count = 10;
	Check("grow: full grows to twice Count", list.Grow() && list.Capacity == 20 && list.Count == 10);
	bool kept = true;
	for (int i = 0; i < 20; ++i) {
		kept = kept && list.Items[i] == (i < 10 ? i + 1 : 0);
	}
	Check("grow: the elements kept, the rest zeroed", kept);
	::operator delete(static_cast<void *>(list.Items));
}

void Test_Tour()
{
	Check("previous state's address", WOL::Previous_WDT_State() == &WOL::PreviousWDTState);
	Check("previous campaign's address", WOL::Previous_Campaign() == &WOL::PreviousCampaign);
	Check("return true", WOL::ReturnTrue());

	Check("block A: none at first", WOL::WDT_Block_A() == nullptr && WOL::WDT_Block_B() == nullptr);
	void * const first = ::operator new(16);
	WOL::Set_WDT_Block_A(first);
	Check("block A: kept", WOL::WDT_Block_A() == first && WOL::WDTBlockA.Block == first);
	void * const second = ::operator new(16);
	WOL::Set_WDT_Block_A(second); // the first deleted
	Check("block A: replaced", WOL::WDT_Block_A() == second);
	WOL::Set_WDT_Block_A(nullptr); // the second deleted
	Check("block A: cleared", WOL::WDTBlockA.Block == nullptr);
	void * const third = ::operator new(16);
	WOL::Set_WDT_Block_B(third);
	Check("block B: kept", WOL::WDT_Block_B() == third && WOL::WDTBlockB.Block == third);
	WOL::Set_WDT_Block_B(nullptr);
	Check("block B: cleared", WOL::WDT_Block_B() == nullptr);

	// The statics the exit routines destroy.
	Check("side codes", std::strcmp(WOL::WDT_Side_Code(1).PeekBuffer(), "DIS") == 0
		&& std::strcmp(WOL::WDT_Side_Code(2).PeekBuffer(), "ALL") == 0
		&& std::strcmp(WOL::WDT_Side_Code(3).PeekBuffer(), "SOV") == 0
		&& std::strcmp(WOL::WDT_Side_Code(0).PeekBuffer(), "xx") == 0);
	Check("region codes", std::strcmp(WOL::WDT_Region_Code(1).PeekBuffer(), "NA") == 0
		&& std::strcmp(WOL::WDT_Region_Code(2).PeekBuffer(), "EU") == 0
		&& std::strcmp(WOL::WDT_Region_Code(3).PeekBuffer(), "AS") == 0
		&& std::strcmp(WOL::WDT_Region_Code(9).PeekBuffer(), "XX") == 0);
}

} // namespace

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	Test_Channels();
	Test_Kick();
	Test_Pings();
	Test_Clear_Ping();
	Test_Grow();
	Test_Tour();
	WOL::Users.Clear();
	if (failures == 0) {
		std::printf("w26b14_wol: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
