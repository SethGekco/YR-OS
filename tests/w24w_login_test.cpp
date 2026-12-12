// VERIFIES 0x7864C0
//
// The connection to a listed server (wave 24w, fork L1), expected values
// by hand from the disassembly: the nick and password copied into the
// record, the events reset, RequestConnection (timeout 0x14, the mangle
// byte); the abort, EventError (TXT_CANT_CONNECT), the 30 s timeout (300
// waits of 100 ms) and the twenty-second other event (TXT_CANT_CONNECT)
// answering false (even when the twenty-second is 2); 2 as the
// twenty-first event still connects. Connected
// (online options bit 1 set, HeldProfile, game kind 4): the client version
// 0x10010, AwaitingConnection cleared, the profile's server the host, the
// session's handle, side and colour from the profile; the player's own
// locale asked and waited for (event 14); a listed locale verified into
// the unset profile locale, sent, asked again and kept; without one the
// profile's locale sent and the table left as it was.
#include "w24u_b_standins.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/registry.h"
#include "rules/rulesclass.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "wol/channellist.h"
#include "wol/dictionaries.h"
#include "wol/login.h"
#include "wol/matchrequest.h"

#include <cstdio>
#include <cstring>
#include <deque>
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

struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	int RandomAICountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
};

struct Chat : W21w::Chat
{
	std::vector<std::string> Connections;
	std::vector<unsigned long> Versions;
	std::vector<int> SetLocales;
	long OPENYR_SYSTEM_CALL RequestConnection(WOL::TServer * server, int timeout, int mangle) override
	{
		Connections.push_back(std::string(server->login) + "/" + server->password + "/" + std::to_string(timeout) + "/"
			+ std::to_string(mangle));
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetClientVersion(unsigned long version) override
	{
		Versions.push_back(version);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestSetLocale(int locale) override
	{
		SetLocales.push_back(locale);
		return 0;
	}
};

char EventMarks[18];
std::deque<unsigned> Waits;
std::vector<unsigned> Timeouts;
std::vector<int> Resets;

unsigned On_Wait(void * const *, unsigned count, unsigned milliseconds)
{
	Timeouts.push_back(milliseconds);
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends any runaway case
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	return result;
}

bool On_Reset(void * event)
{
	int index = -1;
	for (int i = 0; i < 18; ++i) {
		if (event == &EventMarks[i]) {
			index = i;
		}
	}
	Resets.push_back(index);
	return true;
}

WOL::TServer Record()
{
	WOL::TServer server;
	std::strcpy(server.name, "USA:east.example");
	return server;
}

bool Run(std::vector<unsigned> const & waits, WOL::TServer & server)
{
	Waits.assign(waits.begin(), waits.end());
	Timeouts.clear();
	Resets.clear();
	return WOL::Connect_Server(server);
}

std::vector<int> All_Then(std::vector<int> const & after)
{
	std::vector<int> resets;
	for (int i = 0; i < 18; ++i) {
		resets.push_back(i);
	}
	resets.insert(resets.end(), after.begin(), after.end());
	return resets;
}

void Test_Failures(Chat & chat)
{
	WOL::TServer server = Record();
	Check("abort: false", !Run({0}, server));
	Check("abort: the record's login and password", std::strcmp(server.login, "Nick1") == 0
		&& std::strcmp(server.password, "pw") == 0);
	Check("abort: the connection asked", chat.Connections == std::vector<std::string>{"Nick1/pw/20/1"});
	Check("abort: the events reset, then the abort", Resets == All_Then({0}) && Timeouts == std::vector<unsigned>{100});
	{
		W22wBox::Scope box;
		Check("error: false", !Run({5}, server));
		Check("error: can't connect", box.Texts() == std::vector<std::u16string>{u"no connect"});
	}
	{
		std::vector<unsigned> waits(300, 0x102);
		waits.push_back(2); // never reached
		Check("timeout: false", !Run(waits, server));
		Check("timeout: 300 waits", Timeouts.size() == 300 && Resets == All_Then({}));
	}
	{
		W22wBox::Scope box;
		std::vector<unsigned> waits(21, 3);
		waits.push_back(2); // counted down before it is looked at
		Check("countdown: false", !Run(waits, server));
		Check("countdown: can't connect after the twenty-second", box.Texts() == std::vector<std::u16string>{u"no connect"}
			&& Timeouts.size() == 22);
	}
	Check("abort: no client version", chat.Versions.empty());
}

void Test_Connected(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	unsigned const options = 2; // bit 1 set: HeldProfile
	Platform::Registry_Clear();
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &options, 4);
	auto * const held = new PlayerProfile();
	held->Country = 1;
	held->Color = 5;
	WOL::HeldProfile.Assign(held);
	session.unknown_0C = 4;
	session.PortSettingsRead = true;
	WOL::AwaitingConnection = true;
	WOL::Locales.Insert(Wstring("nick1"), 7);

	std::vector<unsigned> waits(20, 3); // the twenty-first event may still be 2
	waits.push_back(2);
	waits.push_back(14);
	WOL::TServer server = Record();
	chat.LocaleAsks.clear();
	Check("connected: true", Run(waits, server));
	Check("connected: the client version", chat.Versions == std::vector<unsigned long>{0x10010});
	Check("connected: AwaitingConnection cleared", !WOL::AwaitingConnection);
	Check("connected: the profile's server", held->Server == "east.example" && held->Changed);
	Check("connected: the handle, side and colour", std::strcmp(session.Handle, "Nick1") == 0 && session.idxSide == 1);
	Check("connected: the locale taken (state 2)", held->Locale == 7 && held->State == 2 && !held->LocaleVerified);
	Check("connected: sent and asked twice", chat.SetLocales == std::vector<int>{7}
		&& chat.LocaleAsks == std::vector<std::vector<std::string>>{{"Nick1"}, {"Nick1"}});
	int * kept = nullptr;
	Check("connected: kept under the nick", WOL::Locales.FindValue(Wstring("nick1"), &kept) && kept != nullptr && *kept == 7);
	Check("connected: the events reset twice", Resets.size() == 18 + 21 + 18 + 1);

	// Not in the table: the profile's locale sent, the table unchanged.
	int removed = 0;
	WOL::Locales.Remove(Wstring("nick1"), &removed);
	held->Locale = 4;
	chat.SetLocales.clear();
	chat.LocaleAsks.clear();
	Check("unlisted: true", Run({2, 14}, server));
	Check("unlisted: the profile's locale sent", chat.SetLocales == std::vector<int>{4} && chat.LocaleAsks.size() == 2);
	Check("unlisted: not kept", !WOL::Locales.FindValue(Wstring("nick1"), &kept));

	WOL::HeldProfile.Assign(nullptr);
	Platform::Registry_Clear();
	session.unknown_0C = 0;
}

} // namespace

int main()
{
	mkdir("w24w_login_test.d", 0755);
	if (chdir("w24w_login_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	RulesClass rules;
	RulesClass::Instance = &rules;
	CCINIClass rulesIni;
	rulesIni.WriteString("Countries", "0", "Americans");
	rulesIni.WriteString("Countries", "1", "Russians");
	CCINIClass::INI_Rules = &rulesIni;
	static Mode first;
	first.MPModeIndex = 1;
	MPGameModeClass::ModeList()->Clear();
	MPGameModeClass::ModeList()->AddItem(&first);
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	MapClass::Instance.Cells.Items = cells.data();

	W20wStrings::Scope strings({{"TXT_CANT_CONNECT", u"no connect"}, {"TXT_CONNECTING_SERVER", u"connecting"},
		{"TXT_WDT_NET_ERR", u"net error"}});
	InitialValues::g_b73e40 = "Nick1";
	InitialValues::g_b7778c = "pw";
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;
	{
		Chat chat;
		Test_Failures(chat);
		Test_Connected(chat);
	}
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	MapClass::Instance.Cells.Items = savedCells;
	MPGameModeClass::ModeList()->Clear();
	CCINIClass::INI_Rules = nullptr;
	RulesClass::Instance = nullptr;
	if (chdir("..") != 0) {
		return 1;
	}
	if (failures == 0) {
		std::printf("w24w_login_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
