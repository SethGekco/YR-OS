// Names and small requests of the online code (wave 21w, WOL pass): the
// World Domination Tour's channel names (side 3 "WWD-Soviet", any other
// "WWD_Allied", the number in at least two digits; true); a locale's
// shown name (the string table's "WOL:Locale<nn>", below 0x25 and above
// alike); a map's description (the random map's text, else the first
// session map of the file name without case, else ""); a buddy's name checked (not empty, not the nick, no ' ', ','
// or ';', no buddy's already; without case); five numbers and a name read
// from comma-separated text (strtok: empty tokens skipped, atoi, 0 and an
// empty name when none is left); the channel list asked for (logged; on
// success the type appended to the requests and true; a failure or no
// chat object false, the requests kept), the requests empty at start
// (the initializer). The strings a table of w20w_strings.h; the chat
// object a fake. Expected values by hand from the disassembly.
// VERIFIES 0x770CE0
// VERIFIES 0x780A00
// VERIFIES 0x79C520
// VERIFIES 0x77E820
// VERIFIES 0x77EF90
// VERIFIES 0x77BA00
// VERIFIES 0x780D90
#include "game/initialvalues.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "wol/channelusers.h"
#include "wol/lists.h"
#include "wol/names.h"

#include <cstdio>
#include <cstring>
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

WideChar const * W(char16_t const * text)
{
	return reinterpret_cast<WideChar const *>(text);
}

void TestWDTNames()
{
	Wstring name("old");
	Check("soviet: true", WOL::WDT_Channel_Name(3, 7, name));
	Check("soviet: hyphen, two digits", name == "WWD-Soviet07");
	Check("allied: true", WOL::WDT_Channel_Name(1, 12, name));
	Check("allied: underscore", name == "WWD_Allied12");
	WOL::WDT_Channel_Name(0, 123, name);
	Check("allied: three digits kept", name == "WWD_Allied123");
	WOL::WDT_Channel_Name(-3, 0, name);
	Check("any side not 3 allied", name == "WWD_Allied00");
}

void TestLocaleNames()
{
	W20wStrings::Scope strings({
		{"WOL:Locale05", u"Five"},
		{"WOL:Locale40", u"Forty"},
		{"WOL:Locale123", u"Many"},
	});
	Check("locale 5", WOL::Locale_Name(5) == W(u"Five"));
	Check("locale 40 (not below 0x25): the same way", WOL::Locale_Name(40) == W(u"Forty"));
	Check("locale 123: three digits", WOL::Locale_Name(123) == W(u"Many"));
}

void TestMapDescriptions()
{
	W20wStrings::Scope strings({{"TXT_RANDOM_MAP_DESCRIPTION", u"Random"}});
	MultiMission first;
	MultiMission second;
	MultiMission third;
	std::strcpy(first.FileName, "a.map");
	std::strcpy(second.FileName, "B.MAP");
	std::strcpy(third.FileName, "b.map");
	std::memcpy(first.Description, u"First", sizeof(u"First"));
	std::memcpy(second.Description, u"Second", sizeof(u"Second"));
	std::memcpy(third.Description, u"Third", sizeof(u"Third"));
	auto & missions = SessionClass::Instance.MultiMission;
	missions.AddItem(&first);
	missions.AddItem(&second);
	missions.AddItem(&third);
	Check("map: random", WOL::Map_Description(Wstring("randmap.sed")) == W(u"Random"));
	Check("map: the first of the name, without case", WOL::Map_Description(Wstring("b.map")) == W(u"Second"));
	Check("map: another", WOL::Map_Description(Wstring("A.Map")) == W(u"First"));
	Check("map: none", WOL::Map_Description(Wstring("c.map")) == W(u""));
	missions.Clear();
	Check("map: no maps", WOL::Map_Description(Wstring("a.map")) == W(u""));
}

void TestBuddyNames()
{
	InitialValues::g_b73e40 = "Me";
	WOL::Buddies.Insert(Wstring("Bob"), 0);
	Check("empty", !WOL::Can_Add_Buddy(Wstring("")));
	Check("the nick, any case", !WOL::Can_Add_Buddy(Wstring("mE")));
	Check("a space", !WOL::Can_Add_Buddy(Wstring("a b")));
	Check("a comma", !WOL::Can_Add_Buddy(Wstring("a,b")));
	Check("a semicolon", !WOL::Can_Add_Buddy(Wstring("a;b")));
	Check("a buddy already, any case", !WOL::Can_Add_Buddy(Wstring("BOB")));
	Check("another", WOL::Can_Add_Buddy(Wstring("Cat")));
	Check("a longer name", WOL::Can_Add_Buddy(Wstring("Bobby")));
	WOL::Buddies.Clear();
	Check("no buddies", WOL::Can_Add_Buddy(Wstring("Bob")));
}

void TestCommaFields()
{
	int a = -1, b = -1, c = -1, d = -1, e = -1;
	Wstring last("old");
	char full[] = "1,2,3,4,5,Bob,x";
	WOL::Read_Comma_Fields(full, a, b, c, d, e, last);
	Check("full", a == 1 && b == 2 && c == 3 && d == 4 && e == 5 && last == "Bob");

	// strtok skips the empty token; the rest 0 and no name.
	char few[] = "7,,8";
	WOL::Read_Comma_Fields(few, a, b, c, d, e, last);
	Check("few", a == 7 && b == 8 && c == 0 && d == 0 && e == 0 && last == "");

	// atoi of a word is 0, of "-4x" -4.
	char words[] = "a,-4x,3,4,5,";
	WOL::Read_Comma_Fields(words, a, b, c, d, e, last);
	Check("words", a == 0 && b == -4 && c == 3 && d == 4 && e == 5 && last == "");
}

void TestChannelListRequests()
{
	Check("initializer: empty", WOL::ChannelListRequests.Count == 0 && WOL::ChannelListRequests.Capacity == 0
		&& WOL::ChannelListRequests.Items == nullptr);
	{
		W21w::Chat chat;
		Check("asked: true", WOL::Request_Channel_List(0x29, true));
		Check("asked again: true", WOL::Request_Channel_List(5, false));
		chat.ListResult = static_cast<long>(0x80004005); // E_FAIL
		Check("failed: false", !WOL::Request_Channel_List(7, true));
		Check("the asks", chat.ListAsks == std::vector<std::pair<int, int>>{{0x29, 1}, {5, 0}, {7, 1}});
	}
	if constexpr (Fixes::Enabled) {
		// The executable asks through the null chat object (FIX
		// WOLChannelListNullChat).
		Check("no chat: false", !WOL::Request_Channel_List(9, false));
	}
	Check("the requests, oldest first", WOL::ChannelListRequests.Count == 2
		&& WOL::ChannelListRequests.Items[0] == 0x29 && WOL::ChannelListRequests.Items[1] == 5
		&& WOL::ChannelListRequests.Capacity == 10);
	WOL::ChannelListRequests.Clear();
}

} // namespace

int main()
{
	TestChannelListRequests();
	TestWDTNames();
	TestLocaleNames();
	TestMapDescriptions();
	TestBuddyNames();
	TestCommaFields();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
