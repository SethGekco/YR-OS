// The chat sink's public game options (wave 24w): the first call starts
// PreviewTimer; muted, starting, 'Z' and 'W' options and this player as
// host stop after the decoding; in a quick match without this player's
// node nothing is sent; with a preview held control 0x71F is hidden and
// 0x468 shown; a preview awaited too long is asked for again as "P<map>"
// in private options to the first user (the host poke then stops at the
// chat channel); with no map the timer restarts and dialog 0xC9 on top is
// invalidated. Poke_The_Host stops for mode 4, fewer than two users and
// this player as host. The sink is W20wSinks's, its slot called by its
// qualified name. Expected values by hand from the disassembly. Not
// covered: a new scenario (the option decoder's answer), the clan game's
// "A0" and the poke's packet (the session's players and the network).
// VERIFIES 0x7A7EA0
// VERIFIES 0x796960
#include "game/initialvalues.h"
#include "ipx/modemlobby.h"
#include "platform/window.h"
#include "runtime/systemtimer.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w20w_sinks.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"
#include "wol/sinkpublic.h"

#include <cstdio>
#include <cstring>
#include <string>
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

struct Chat : W21w::Chat
{
	std::vector<std::pair<std::string, std::string>> Privates;
	long OPENYR_SYSTEM_CALL RequestPrivateGameOptions(WOL::TUser * user, char * options) override
	{
		Privates.emplace_back(user->name, options);
		return 0;
	}
};

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

void Set_Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

long Options(W20wSinks::ChatSink * sink, int res, char const * text, WOL::TUser * sender)
{
	static char buffer[64];
	std::strcpy(buffer, text);
	return sink->WOL::CChatEventSink::OnPublicGameOptions(res, nullptr, sender, buffer);
}

void Age_Timer()
{
	WOL::PreviewTimer.StartTime = static_cast<int>(SystemTimer::GetTime()) - 1000;
}

} // namespace

int main()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	session.unknown_0C = 0;
	InitialValues::g_b73e40 = "me";
	Chat chat;
	WOL::Chat = &chat;
	WOL::ChatMuted = false;
	WOL::GamePhase = 0;
	WOL::PreviewDownloading = false;
	ModemLobby::Preview = nullptr;
	WOL::Channel = WOL::TChannel{};
	WOL::TUser sender = W21w::User("bob", 1);
	Set_Users({W21w::User("bob", 1), W21w::User("me")});
	auto * const sink = new W20wSinks::ChatSink;
	W23dStage::Install();
	// The placeholders the lobby always has: FindNode reads their names
	// unchecked in the executable (FIX NetShareFindNodeNoPlaceholder).
	NetShare::MakePlaceholders();
	void * const top = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC9)), &Quiet_Proc, 0);
	Check("dialog 0xC9 opened", top != nullptr && UI::GetTopDialog() == top);

	// The first call starts the timer, a failure stops there.
	Check("guard clear", WOL::PreviewTimerGuard == 0);
	Check("failure: 0", Options(sink, -1, "K1", &sender) == 0);
	Check("failure: timer started", WOL::PreviewTimerGuard == 1
		&& WOL::PreviewTimer.StartTime <= static_cast<int>(SystemTimer::GetTime()));
	std::strcpy(session.ScenarioFilename, "RandMap.Sed");

	// Stops after the decoding: muted, starting, 'Z' and 'W', this player hosts.
	Age_Timer();
	WOL::ChatMuted = true;
	Check("muted: 0", Options(sink, 0, "K1", &sender) == 0);
	WOL::ChatMuted = false;
	WOL::GamePhase = 2;
	Check("starting: 0", Options(sink, 0, "K1", &sender) == 0);
	WOL::GamePhase = 0;
	Check("Z: 0", Options(sink, 0, "Z", &sender) == 0);
	Check("W: 0", Options(sink, 0, "W", &sender) == 0);
	Set_Users({W21w::User("ME", 1), W21w::User("bob")});
	Check("host: 0", Options(sink, 0, "K1", &sender) == 0);
	Check("stopped: nothing asked", chat.Privates.empty());
	Set_Users({W21w::User("bob", 1), W21w::User("me")});

	// A quick match without this player's node: nothing sent.
	session.unknown_0C = 3;
	Check("quick: 0", Options(sink, 0, "1", &sender) == 0);
	Check("quick: nothing", chat.PublicOptions.empty() && chat.Privates.empty());
	session.unknown_0C = 0;

	// A preview held: 0x71F hidden, 0x468 shown.
	int held = 0;
	ModemLobby::Preview = reinterpret_cast<PreviewClass *>(&held);
	W23dStage::Log.clear();
	Check("preview: 0", Options(sink, 0, "K1", &sender) == 0);
	std::vector<W23dStage::Call> const shown = W23dStage::Calls('W');
	Check("preview: shown", shown.size() == 2 && shown[0].Window == W23dStage::Item(0x71F) && shown[0].WParam == 0
		&& shown[1].Window == W23dStage::Item(0x468) && shown[1].WParam == 1);
	Check("preview: nothing asked", chat.Privates.empty());
	ModemLobby::Preview = nullptr;

	// Awaited too long: asked again (a random map: no clan test, no redraw).
	WOL::Channel.type = 0; // a chat channel: the poke stops there
	Age_Timer();
	int const aged = WOL::PreviewTimer.StartTime;
	W23dStage::Log.clear();
	Check("again: 0", Options(sink, 0, "K1", &sender) == 0);
	Check("again: asked of the first user", chat.Privates.size() == 1 && chat.Privates[0].first == "bob"
		&& chat.Privates[0].second == "PRandMap.Sed");
	Check("again: timer kept", WOL::PreviewTimer.StartTime == aged);
	Check("again: no redraw", W23dStage::Calls('I').empty());

	// No map: the timer restarted, dialog 0xC9 invalidated, nothing asked.
	session.ScenarioFilename[0] = 0;
	Age_Timer();
	W23dStage::Log.clear();
	Check("no map: 0", Options(sink, 0, "K1", &sender) == 0);
	Check("no map: timer restarted", WOL::PreviewTimer.StartTime > aged);
	std::vector<W23dStage::Call> const redrawn = W23dStage::Calls('I');
	Check("no map: 0xC9 invalidated", redrawn.size() == 1 && redrawn[0].Window == top);
	Check("no map: nothing asked", chat.Privates.size() == 1);

	// Poke_The_Host's early ends.
	WOL::Channel.type = 0x29;
	session.GameMode = 4;
	WOL::Poke_The_Host();
	session.GameMode = 3;
	Set_Users({W21w::User("bob", 1)});
	WOL::Poke_The_Host();
	Set_Users({W21w::User("me", 1), W21w::User("bob")});
	WOL::FlaggedUser = WOL::TUser{};
	WOL::Poke_The_Host();
	Check("poke host: the operator kept", std::strcmp(WOL::FlaggedUser.name, "me") == 0);
	Check("no stub reached", W20wSinks::Unconverted() == 0);

	// Left as found (the sink is left, as the earlier sink tests leave theirs).
	UI::CloseDialog(top, 0);
	W23dStage::Remove();
	WOL::Users.Clear();
	WOL::Channel = WOL::TChannel{};
	WOL::FlaggedUser = WOL::TUser{};
	WOL::Chat = nullptr;
	session.GameMode = 0;
	if (failures == 0) {
		std::printf("w24w_sinkpublic: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
