// VERIFIES 0x77A4D0
// VERIFIES 0x77A760
// VERIFIES 0x77A780
// VERIFIES 0x77A7A0
// VERIFIES 0x77A7C0
// VERIFIES 0x77A840
// VERIFIES 0x77A8D0
// VERIFIES 0x77A9F0
// VERIFIES 0x789630
// VERIFIES 0x786E70
// VERIFIES 0x7896A0
// VERIFIES 0x798F50
//
// The online profile on the persona pages (wave 24w, fork L1), expected
// values by hand from the disassembly: the update stamp (the month's name,
// the two-digit day and the year; the clock; Changed); the three small
// setters (a new value stored with Changed, the same one leaves Changed
// alone); the ladder record taken in (each field, the stamp when any
// differed, disconnects alone stamping too) and the rung/points test; the
// profile fields emptied (with and without the nick box); a profile shown
// (the nick box both ways, the server, locale, country and colour boxes by
// item data, a missing box skipped, the check box, the five numbers or
// GUI:UnknownStats, the formatted label and welcome line, GUI:Blank
// without an update stamp); a server's host; the server looked up by host;
// the server list (one record: GUI:NoServersAvailable and the control
// disabled; a combo box with the file's preferred server, matched ignoring
// case; a list box without a profile scrolled to row 0); the locale list
// (last first, the two first locales with 0x4C1, the profile's selected).
// The messages go to a recording stand-in (controls are 0x10000 + id).
#include "game/initialvalues.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/wol.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "wol/lists.h"
#include "wol/matchrequest.h"
#include "wol/profile.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Narrow(WideWstring const & text)
{
	return Narrow(text.PeekBuffer());
}

char Dialog;

void * Item(void * dialog, int id)
{
	if (dialog != &Dialog || id == 0x6A2) {
		return nullptr; // 0x6A2 is missing on this page
	}
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int Id(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::vector<std::string> Log;
// Answers by "id:message:wParam".
std::map<std::string, std::intptr_t> Answers;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	char head[64];
	std::snprintf(head, sizeof(head), "%X:%X:%lld", Id(window), message,
		static_cast<long long>(static_cast<std::intptr_t>(wParam)));
	std::string text;
	switch (message) {
	case 0x4B4:
	case 0x4B9:
	case 0x4BC:
	case 0x4C8:
		text = reinterpret_cast<char const *>(lParam);
		break;
	case 0x4B2:
	case 0x4BF:
	case 0x4C1:
	case 0x4C2:
		text = Narrow(reinterpret_cast<WideChar const *>(lParam));
		break;
	default:
		text = std::to_string(static_cast<long long>(lParam));
		break;
	}
	Log.push_back(std::string(head) + ":" + text);
	// A text answer ("id:message:*:text") first, then one by wParam, else 0.
	char kind[32];
	std::snprintf(kind, sizeof(kind), "%X:%X:*:", Id(window), message);
	auto found = Answers.find(kind + text);
	if (found == Answers.end()) {
		found = Answers.find(head);
	}
	return found != Answers.end() ? found->second : 0;
}

int Invalidate(void * window, void const * rect, int erase)
{
	Log.push_back("inval:" + std::to_string(Id(window)) + ":" + (rect == nullptr ? "null" : "rect") + ":" +
		std::to_string(erase));
	return 1;
}

int Enable(void * window, int enable)
{
	Log.push_back("enable:" + std::to_string(Id(window)) + ":" + std::to_string(enable));
	return 0;
}

bool Same(std::vector<std::string> const & expected)
{
	if (Log == expected) {
		return true;
	}
	for (std::string const & line : Log) {
		std::printf("  got %s\n", line.c_str());
	}
	return false;
}

void Set_Options(unsigned value)
{
	Platform::Registry_Clear();
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &value, 4);
}

struct LocaleChat : W21w::Chat
{
	long OPENYR_SYSTEM_CALL GetLocaleCount(int * count) override
	{
		*count = 3;
		return 0;
	}
};

std::string Expected_Date(std::time_t at)
{
	static char const * const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct",
		"Nov", "Dec"};
	std::tm const * const local = std::localtime(&at);
	char text[64];
	std::snprintf(text, sizeof(text), "%s %02d %04d", months[local->tm_mon], local->tm_mday, local->tm_year + 1900);
	return text;
}

std::string Expected_Clock(std::time_t at)
{
	std::tm const * const local = std::localtime(&at);
	char text[16];
	std::snprintf(text, sizeof(text), "%02d:%02d:%02d", local->tm_hour, local->tm_min, local->tm_sec);
	return text;
}

void Test_Stamp()
{
	PlayerProfile profile;
	profile.UpdateDate = u"old";
	std::time_t const before = std::time(nullptr);
	WOL::Stamp_Profile(profile);
	std::time_t const after = std::time(nullptr);
	std::string const date = Narrow(profile.UpdateDate);
	std::string const clock = Narrow(profile.UpdateTime);
	Check("stamp: the month, day and year", date == Expected_Date(before) || date == Expected_Date(after));
	Check("stamp: the clock", clock == Expected_Clock(before) || clock == Expected_Clock(after));
	Check("stamp: Changed", profile.Changed);
}

void Test_Setters()
{
	PlayerProfile profile;
	WOL::Set_Profile_Match_By_Res(profile, false);
	WOL::Set_Profile_Country(profile, 0);
	WOL::Set_Profile_Color(profile, 0);
	Check("setters: the same values leave Changed", !profile.Changed);
	WOL::Set_Profile_Match_By_Res(profile, true);
	Check("match by res: stored", profile.MatchByRes && profile.Changed);
	profile.Changed = false;
	WOL::Set_Profile_Country(profile, 5);
	Check("country: stored", profile.Country == 5 && profile.Changed);
	profile.Changed = false;
	WOL::Set_Profile_Color(profile, 7);
	Check("color: stored", profile.Color == 7 && profile.Changed);
	Check("setters: the others untouched", profile.Country == 5 && profile.MatchByRes);
}

void Test_Ladder()
{
	PlayerProfile profile;
	profile.Rank = profile.Points = profile.Wins = profile.Losses = profile.Disconnects = -1;
	WOL::TLadder ladder;
	ladder.rung = 5;
	ladder.rank = 99; // not read
	ladder.points = 100;
	ladder.wins = 3;
	ladder.losses = 2;
	ladder.disconnects = 1;
	Check("differs: rung", WOL::Profile_Ladder_Differs(profile, ladder));
	WOL::Set_Profile_Ladder(profile, ladder);
	Check("ladder: the fields", profile.Rank == 5 && profile.Points == 100 && profile.Wins == 3
		&& profile.Losses == 2 && profile.Disconnects == 1);
	Check("ladder: stamped", profile.Changed && profile.UpdateTime.Length() == 8);
	Check("differs: the same", !WOL::Profile_Ladder_Differs(profile, ladder));
	profile.Changed = false;
	profile.UpdateDate = u"kept";
	WOL::Set_Profile_Ladder(profile, ladder);
	Check("ladder: the same record stamps nothing", !profile.Changed && Narrow(profile.UpdateDate) == "kept");
	ladder.disconnects = 4;
	WOL::Set_Profile_Ladder(profile, ladder);
	Check("ladder: disconnects alone stamps", profile.Disconnects == 4 && profile.Changed
		&& Narrow(profile.UpdateDate) != "kept");
	profile.Changed = false;
	profile.UpdateDate = u"kept";
	ladder.wins = 4;
	Check("differs: wins are not read", !WOL::Profile_Ladder_Differs(profile, ladder));
	WOL::Set_Profile_Ladder(profile, ladder);
	Check("ladder: wins alone stamps", profile.Wins == 4 && profile.Changed && Narrow(profile.UpdateDate) != "kept");
	ladder.points = 7;
	Check("differs: points", WOL::Profile_Ladder_Differs(profile, ladder));
}

void Test_Clear()
{
	Log.clear();
	WOL::Clear_Profile_Fields(&Dialog, true);
	Check("clear: with the nick box", Same({"628:4B4:0:", "inval:1576:null:0", "6EF:4B2:0:", "6F0:4B2:0:?",
		"6F1:4B2:0:?", "701:4B2:0:?", "6F4:4B2:0:?", "6F5:4B2:0:?"}));
	Log.clear();
	WOL::Clear_Profile_Fields(&Dialog, false);
	Check("clear: without", Same({"6EF:4B2:0:", "6F0:4B2:0:?", "6F1:4B2:0:?", "701:4B2:0:?", "6F4:4B2:0:?",
		"6F5:4B2:0:?"}));
}

void Fill(PlayerProfile & profile)
{
	profile.Server = "east";
	profile.Locale = 2;
	profile.Country = 3;
	profile.Color = 4;
	profile.Rank = 7;
	profile.Points = -1;
	profile.Wins = 10;
	profile.Losses = -1;
	profile.Disconnects = 0;
	profile.MatchByRes = true;
	profile.UpdateDate = u"May 05 2026";
	profile.UpdateTime = u"10:00:00";
}

void Test_Show()
{
	PlayerProfile profile;
	Fill(profile);
	Wstring const nick("Nick1");
	Answers = {{"628:4CE:0", 0}, {"628:4B9:-1", -1}, {"629:4B9:-1", 4}, {"62A:146:0", 3}, {"62A:150:0", 1},
		{"62A:150:1", 2}, {"62A:150:2", 3}, {"6A1:146:0", 2}, {"6A1:150:0", 3}, {"6A1:150:1", 5}};
	Log.clear();
	WOL::Show_Profile(profile, &Dialog, nick, true);
	Check("show: everything", Same({"628:4CE:0:0", "628:4B9:-1:Nick1", "628:14E:-1:0", "628:4B4:0:Nick1",
		"629:4B9:-1:east", "629:14E:4:0", "62A:146:0:0", "62A:150:0:0", "62A:150:1:0", "62A:14E:1:0",
		"6A1:146:0:0", "6A1:150:0:0", "6A1:14E:0:0", "773:F1:1:0", "6F4:4B2:0:7", "6F5:4B2:0:?", "6F0:4B2:0:10",
		"6F1:4B2:0:?", "701:4B2:0:0", "6EF:4B2:0:Profile of Nick1", "797:4B2:0:Updated May 05 2026 at 10:00:00"}));

	// The box asked something: the wide nick looked for, then GUI:Default.
	Answers = {{"628:4CE:0", 1}, {"628:4BF:*:Nick1", -1}, {"628:4BF:*:Default", 2}};
	profile.UpdateTime = u"";
	profile.MatchByRes = false;
	Log.clear();
	WOL::Show_Profile(profile, &Dialog, nick, true);
	std::vector<std::string> head(Log.begin(), Log.begin() + 4);
	Check("show: the wide nick, then the default", head == std::vector<std::string>{"628:4CE:0:0",
		"628:4BF:-1:Nick1", "628:4BF:-1:Default", "628:14E:2:0"});
	Check("show: not checked", std::find(Log.begin(), Log.end(), "773:F1:0:0") != Log.end());
	Check("show: no update stamp", Log.back() == "797:4B2:0:Blank");

	// An empty nick that the box asked nothing about: the default added.
	Answers = {{"628:4CE:0", 0}, {"628:4BF:*:Default", -1}};
	Log.clear();
	WOL::Show_Profile(profile, &Dialog, Wstring(""), true);
	std::vector<std::string> empty(Log.begin(), Log.begin() + 4);
	Check("show: an empty nick", empty == std::vector<std::string>{"628:4CE:0:0", "628:4BF:-1:Default",
		"628:14E:-1:0", "628:4B2:0:Default"});
	Check("show: no label for an empty nick", std::find(Log.begin(), Log.end(), "6EF:4B2:0:") != Log.end());

	Answers.clear();
	Log.clear();
	WOL::Show_Profile(profile, &Dialog, nick, false);
	Check("show: no nick box", Log.front() == "629:4B9:-1:east");
}

WOL::TServer Server(char const * name)
{
	WOL::TServer server;
	std::strcpy(server.name, name);
	return server;
}

WOL::TServer Records[4];

void Use_Records(int count)
{
	WOL::Servers.Count = count;
	WOL::Servers.Capacity = 4;
	WOL::Servers.Items = Records;
}

void Test_Hosts()
{
	Check("host: after the colon", WOL::Server_Host(Server("USA:east.example")) == "east.example");
	Check("host: the first colon", WOL::Server_Host(Server("a:b:c")) == "b:c");
	Check("host: no colon is empty", WOL::Server_Host(Server("nocolon")) == "");
	Check("host: an empty name", WOL::Server_Host(Server("")) == "");

	Records[0] = Server("x:skip");
	Records[1] = Server("USA:east.example");
	Records[2] = Server("Europe:West.example");
	Records[3] = Server("nocolon");
	Use_Records(4);
	Check("find: the second", WOL::Find_Server(Wstring("West.example")) == 2);
	Check("find: the first", WOL::Find_Server(Wstring("east.example")) == 1);
	Check("find: case matters", WOL::Find_Server(Wstring("west.example")) == -1);
	Check("find: record 0 is not looked at", WOL::Find_Server(Wstring("skip")) == -1);
	Check("find: an empty host", WOL::Find_Server(Wstring("")) == -1);
}

void * const Control = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + 0x500));

void Test_Server_List()
{
	// One record: nothing to choose.
	Use_Records(1);
	Answers.clear();
	Log.clear();
	Check("servers: one record answers false", !WOL::Fill_Server_List(Control, true));
	Check("servers: none available", Same({"500:146:0:0", "500:4BC:0:GUI:NoServersAvailable", "enable:1280:0"}));

	// A combo box with the file's profile (options bit 1 clear).
	Set_Options(0);
	{
		std::FILE * const file = std::fopen("wolinfoMD.ini", "w");
		std::fputs("[nick1]\nServer=west.EXAMPLE\nLocale=1\n", file);
		std::fclose(file);
	}
	InitialValues::g_b73e40 = "Nick1";
	Use_Records(4);
	WOL::ServerIndex = WOL::ServerIndex2 = 77;
	Answers = {{"500:4BC:*:east.example", 10}, {"500:4BC:*:West.example", 11}, {"500:4BC:*:", 12}};
	Log.clear();
	Check("servers: a combo box answers true", WOL::Fill_Server_List(Control, true));
	Check("servers: the combo box", Same({"500:146:0:0", "enable:1280:1", "500:4BC:0:east.example",
		"500:151:10:1", "500:4BC:0:West.example", "500:151:11:2", "500:4BC:0:", "500:151:12:3", "500:14E:11:0"}));
	Check("servers: the preferred index", WOL::ServerIndex == 2 && WOL::ServerIndex2 == 2);

	// A list box with HeldProfile (bit 1 set) and none held: row 0.
	Set_Options(2);
	WOL::ServerIndex = WOL::ServerIndex2 = 77;
	Answers = {{"500:4C8:*:east.example", 3}, {"500:4C8:*:West.example", 4}, {"500:4C8:*:", 5}};
	Log.clear();
	Check("servers: a list box answers true", WOL::Fill_Server_List(Control, false));
	Check("servers: the list box", Same({"500:18B:0:0", "enable:1280:1", "500:4C8:0:east.example", "500:19A:3:1",
		"500:4C8:0:West.example", "500:19A:4:2", "500:4C8:0:", "500:19A:5:3", "500:186:0:0", "500:197:0:0"}));
	Check("servers: no preferred index", WOL::ServerIndex == 77 && WOL::ServerIndex2 == 77);
	WOL::Servers.Count = 0;
	WOL::Servers.Capacity = 0;
	WOL::Servers.Items = nullptr;
}

void Test_Locales()
{
	Set_Options(2);
	auto * const held = new PlayerProfile();
	held->Locale = 1;
	WOL::HeldProfile.Assign(held);
	LocaleChat chat;
	Answers = {{"500:4C2:*:L2", 20}, {"500:4C1:*:L1", 21}, {"500:4C1:*:L0", 22}};
	Log.clear();
	WOL::Fill_Locale_List(Control);
	Check("locales: last first", Same({"500:146:0:0", "500:4C2:0:L2", "500:151:20:2", "500:4C1:0:L1",
		"500:151:21:1", "500:14E:21:0", "500:4C1:0:L0", "500:151:22:0"}));
	WOL::HeldProfile.Assign(nullptr);
}

} // namespace

int main()
{
	mkdir("w24w_profile_test.d", 0755);
	if (chdir("w24w_profile_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	std::remove("wolinfoMD.ini");
	Platform::DialogItemHandler = Item;
	Platform::SendMessageHandler = Send;
	Platform::InvalidateRectHandler = Invalidate;
	Platform::EnableWindowHandler = Enable;
	W20wStrings::Scope strings({
		{"TXT_JANUARY", u"Jan"}, {"TXT_FEBRUARY", u"Feb"}, {"TXT_MARCH", u"Mar"}, {"TXT_APRIL", u"Apr"},
		{"TXT_MAY", u"May"}, {"TXT_JUNE", u"Jun"}, {"TXT_JULY", u"Jul"}, {"TXT_AUGUST", u"Aug"},
		{"TXT_SEPTEMBER", u"Sep"}, {"TXT_OCTOBER", u"Oct"}, {"TXT_NOVEMBER", u"Nov"}, {"TXT_DECEMBER", u"Dec"},
		{"GUI:UnknownStats", u"?"}, {"GUI:Default", u"Default"}, {"GUI:UserProfileLabel", u"Profile of %hs"},
		{"GUI:WelcomeUpdate", u"Updated %s at %s"}, {"GUI:Blank", u"Blank"}, {"WOL:Locale00", u"L0"},
		{"WOL:Locale01", u"L1"}, {"WOL:Locale02", u"L2"},
	});
	Test_Stamp();
	Test_Setters();
	Test_Ladder();
	Test_Clear();
	Test_Show();
	Test_Hosts();
	Test_Server_List();
	Test_Locales();
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::Registry_Clear();
	if (chdir("..") != 0) {
		return 1;
	}
	if (failures == 0) {
		std::printf("w24w_profile_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
