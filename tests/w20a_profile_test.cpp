// The player's online profile and wolinfoMD.ini (wave 20a,
// session/playerprofile.h): the constructor 0x779690, Load 0x778A20, the
// default profile 0x778710, Save 0x77A080, the months turned to the names
// shown 0x778F30 and back 0x779230, and the wide string's ReplaceAll
// 0x7B73F0 they use. The file is written and read in this test's own
// directory (w20a_profile_test.d); the string table holds the twelve
// TXT_<MONTH> labels with French names (ASCII); the registry's WOLAPI
// options are set through the registry shim. Expected values: the keys,
// defaults and the +0x18 value (1 verified, 3 not, 0 by default) by hand
// from the disassembly; the month strings and ReplaceAll's results from a
// small Python model of 0x7B73F0 (the text before a match appended at
// twice its length by wcsncat given a byte count).
// VERIFIES 0x779690
// VERIFIES 0x778A20
// VERIFIES 0x778710
// VERIFIES 0x77A080
// VERIFIES 0x778F30
// VERIFIES 0x779230
// VERIFIES 0x7B73F0
#include "file/rawfileclass.h"
#include "game/initialvalues.h"
#include "ini/iniclass.h"
#include "platform/registry.h"
#include "runtime/fixes.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "text/stringtable.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>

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
		out += *text < 0x80 ? static_cast<char>(*text) : '?';
	}
	return out;
}

std::u16string Wide(char const * text)
{
	std::u16string out;
	for (; *text != 0; ++text) {
		out += static_cast<char16_t>(static_cast<unsigned char>(*text));
	}
	return out;
}

std::string Text(WideWstring const & text)
{
	return Narrow(text.PeekBuffer());
}

std::string Text(Wstring const & text)
{
	return text.PeekBuffer();
}

WideWstring Make_Wide(char const * text)
{
	std::u16string const wide = Wide(text);
	return WideWstring(wide.c_str());
}

void Write_File(char const * text)
{
	if (std::FILE * const file = std::fopen("wolinfoMD.ini", "wb")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

std::string Read_File()
{
	std::string text;
	if (std::FILE * const file = std::fopen("wolinfoMD.ini", "rb")) {
		char buffer[4096];
		std::size_t got = 0;
		while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	return text;
}

bool File_There()
{
	return access("wolinfoMD.ini", F_OK) == 0;
}

// The twelve month labels in _stricmp order, as the loader sorts them.
void Install_Months()
{
	struct Entry
	{
		char const * Label;
		char const * Value;
	};
	Entry const entries[12] = {
		{"TXT_APRIL", "Avril"}, {"TXT_AUGUST", "Aout"}, {"TXT_DECEMBER", "Decembre"},
		{"TXT_FEBRUARY", "Fevrier"}, {"TXT_JANUARY", "Janvier"}, {"TXT_JULY", "Juillet"},
		{"TXT_JUNE", "Juin"}, {"TXT_MARCH", "Mars"}, {"TXT_MAY", "Mai"},
		{"TXT_NOVEMBER", "Novembre"}, {"TXT_OCTOBER", "Octobre"}, {"TXT_SEPTEMBER", "Septembre"},
	};
	auto * const labels = new CSFLabel[12];
	auto ** const values = new WideChar *[12];
	auto ** const extras = new char *[12];
	for (int i = 0; i < 12; ++i) {
		std::memset(&labels[i], 0, sizeof labels[i]);
		std::strcpy(labels[i].Name, entries[i].Label);
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
		std::u16string const wide = Wide(entries[i].Value);
		values[i] = new WideChar[wide.size() + 1];
		std::memcpy(values[i], wide.c_str(), (wide.size() + 1) * sizeof(WideChar));
		extras[i] = nullptr;
	}
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 12;
	StringTable::ValueCount = 12;
	StringTable::MaxLabelLen = 13;
	StringTable::IsLoaded = true;
}

PlayerProfile * Held(RefCountPtr const & held)
{
	return static_cast<PlayerProfile *>(held.Pointer);
}

void TestReplaceAll()
{
	struct Case
	{
		char const * Text; // null: a null string
		char const * What;
		char const * With; // null: removed
		char const * Result;
	};
	// From the Python model (tests' comment): the prefix appended twice
	// as long.
	Case const cases[] = {
		{"hello", "l", "L", "hellLLo"},
		{"abcabc", "b", nullptr, "abcabcc"},
		{"xyz", "q", "Q", "xyz"},
		{nullptr, "a", "b", ""},
		{"abab", "ab", "X", "XX"},
		{"12345Q", "Q", "!", "12345Q!"},
		{"aaa", "", "b", "aaa"}, // FIX WideWstringReplaceEmpty: the executable loops forever here
	};
	for (Case const & one : cases) {
		if (!Fixes::Enabled && one.What[0] == '\0') {
			continue;
		}
		WideWstring text;
		if (one.Text != nullptr) {
			text = Make_Wide(one.Text);
		}
		std::u16string const what = Wide(one.What);
		std::u16string const with = one.With != nullptr ? Wide(one.With) : std::u16string();
		bool const answer = text.ReplaceAll(what.c_str(), one.With != nullptr ? with.c_str() : nullptr);
		std::string const got = Text(text);
		if (got != one.Result) {
			std::printf("  ReplaceAll(%s, %s): '%s', not '%s'\n", one.Text != nullptr ? one.Text : "null", one.What,
				got.c_str(), one.Result);
		}
		Check("WideWstring::ReplaceAll as the model", answer && got == one.Result);
	}
	WideWstring none;
	none.ReplaceAll(u"a", u"b");
	Check("ReplaceAll: a null string becomes an empty one", none.Length() == 0 && none.PeekBuffer()[0] == 0);
}

void TestMonths()
{
	struct Case
	{
		char const * In;
		char const * Out;
	};
	Case const forward[] = {
		{"Mon Jan 12 10:00:00 2003", "Mon Jan Janvier 12 10:00:00 2003"},
		{"Jan 12", "Janvier 12"},
		{"Mar 3 Feb", "Mar 3 FebFevrier"}, // the first month in month order only
		{"Jan Jan", "Janvier JJanvier"},
		{"12:00", "12:00"},
		{"", ""},
	};
	for (Case const & one : forward) {
		WideWstring out;
		PlayerProfile::Localize_Months(Wstring(one.In), out);
		if (Text(out) != one.Out) {
			std::printf("  Localize_Months('%s'): '%s'\n", one.In, Text(out).c_str());
		}
		Check("Localize_Months as the model", Text(out) == one.Out);
	}
	Case const back[] = {
		{"Janvier 5", "Jan 5"},
		{"Mars Mai", "Mar MaiMay"}, // every month tried
		{"5 Mai 2003", "5 MaMay 2003"},
		{"Juin Juillet", "Jun JuilJul"},
		{"x", "x"},
	};
	for (Case const & one : back) {
		Wstring out("left over");
		PlayerProfile::Unlocalize_Months(Make_Wide(one.In), out);
		if (Text(out) != one.Out) {
			std::printf("  Unlocalize_Months('%s'): '%s'\n", one.In, Text(out).c_str());
		}
		Check("Unlocalize_Months as the model", Text(out) == one.Out);
	}
}

void TestConstructor()
{
	WideWstring const date = Make_Wide("2003-01-02");
	WideWstring const time = Make_Wide("10:00");
	PlayerProfile const profile(Wstring("west"), 3, true, 1, 2, 5, 10, 900, 4, 6, 1, false, date, time);
	Check("the constructor: every field as given", Text(profile.Server) == "west" && profile.Locale == 3
		&& profile.LocaleVerified && profile.State == 1 && profile.Country == 2 && profile.Color == 5
		&& profile.Rank == 10 && profile.Points == 900 && profile.Wins == 4 && profile.Losses == 6
		&& profile.Disconnects == 1 && !profile.MatchByRes);
	Check("the constructor: the 13th argument is the date (+0x40), the 14th the time (+0x3C)",
		Text(profile.UpdateDate) == "2003-01-02" && Text(profile.UpdateTime) == "10:00");
	Check("the constructor: not changed, no reference", !profile.Changed && profile.RefCount == 0);
}

void TestLoad()
{
	// No file: made empty, no section, the defaults.
	unlink("wolinfoMD.ini");
	{
		RefCountPtr held;
		PlayerProfile::Load(held, Wstring("Bob"));
		PlayerProfile const * const profile = Held(held);
		Check("no file: made, empty", File_There() && Read_File().empty());
		Check("no file: a profile held once", profile != nullptr && profile->RefCount == 1);
		Check("no file: the defaults", profile != nullptr && Text(profile->Server).empty() && profile->Locale == 0
			&& !profile->LocaleVerified && profile->State == 0 && profile->Country == -2 && profile->Color == -2
			&& profile->Rank == -1 && profile->Points == -1 && profile->Wins == -1 && profile->Losses == -1
			&& profile->Disconnects == -1 && profile->MatchByRes && !profile->Changed
			&& Text(profile->UpdateTime).empty() && Text(profile->UpdateDate).empty());
	}

	// No section for the name: the _Default_ section's keys (only those
	// six; Rank there is not read).
	Write_File("[_Default_]\nServer=east\nLocale=7\nLocaleVerified=yes\nCountry=4\nColor=8\nRank=55\n"
			   "UpdateTime=Jan 3\nUpdateDate=Feb 4\n");
	{
		RefCountPtr held;
		PlayerProfile::Load(held, Wstring("Nobody"));
		PlayerProfile const * const profile = Held(held);
		Check("no section: the _Default_ keys", profile != nullptr && Text(profile->Server) == "east"
			&& profile->Locale == 7 && profile->Country == 4 && profile->Color == 8);
		Check("no section: LocaleVerified and +0x18 0, the counts -1, MatchByRes true", profile != nullptr
			&& !profile->LocaleVerified && profile->State == 0 && profile->Rank == -1 && profile->Wins == -1
			&& profile->MatchByRes);
		Check("no section: the time's month localized, the date as it is", profile != nullptr
			&& Text(profile->UpdateTime) == "Janvier 3" && Text(profile->UpdateDate) == "Feb 4");
	}

	// The name's section, lowercased.
	Write_File("[_Default_]\nServer=east\n[bob]\nServer=west\nLocale=3\nLocaleVerified=yes\nCountry=2\nColor=5\n"
			   "Rank=10\nPoints=900\nWins=4\nLosses=6\nDisconnects=1\nMatchByRes=no\nUpdateTime=Mon Jan 12\n"
			   "UpdateDate=2003-01-02\n");
	{
		RefCountPtr held;
		PlayerProfile::Load(held, Wstring("Bob"));
		PlayerProfile const * const profile = Held(held);
		Check("[bob]: every key", profile != nullptr && Text(profile->Server) == "west" && profile->Locale == 3
			&& profile->LocaleVerified && profile->Country == 2 && profile->Color == 5 && profile->Rank == 10
			&& profile->Points == 900 && profile->Wins == 4 && profile->Losses == 6 && profile->Disconnects == 1
			&& !profile->MatchByRes);
		Check("[bob]: +0x18 1 for a verified locale", profile != nullptr && profile->State == 1);
		Check("[bob]: the time localized (the model's prefix quirk), the date widened", profile != nullptr
			&& Text(profile->UpdateTime) == "Mon Jan Janvier 12" && Text(profile->UpdateDate) == "2003-01-02");
	}

	// Not verified, keys missing: 3 and the defaults.
	Write_File("[bob]\nLocaleVerified=no\n");
	{
		RefCountPtr held;
		PlayerProfile::Load(held, Wstring("BOB"));
		PlayerProfile const * const profile = Held(held);
		Check("[bob] bare: +0x18 3, Country and Color -2, the counts -1, MatchByRes true", profile != nullptr
			&& profile->State == 3 && !profile->LocaleVerified && profile->Locale == 0 && profile->Country == -2
			&& profile->Color == -2 && profile->Rank == -1 && profile->Points == -1 && profile->Disconnects == -1
			&& profile->MatchByRes && Text(profile->Server).empty());
	}
}

void TestSave()
{
	unsigned const optionsOff = 0;
	unsigned const optionsBit1 = 2;
	Platform::Registry_Clear();

	Write_File("[_Default_]\nServer=east\n[bob]\nServer=west\nLocale=3\nLocaleVerified=yes\nCountry=2\nColor=5\n"
			   "Rank=10\nPoints=900\nWins=4\nLosses=6\nDisconnects=1\nMatchByRes=no\nUpdateTime=Janv\n"
			   "UpdateDate=2003-01-02\n");
	std::string const before = Read_File();
	RefCountPtr held;
	PlayerProfile::Load(held, Wstring("Bob"));
	PlayerProfile * const profile = Held(held);
	if (profile == nullptr) {
		Check("save: a profile", false);
		return;
	}

	// Not changed: nothing written.
	profile->Save(Wstring("Bob"));
	Check("save: not changed, the file as it was", Read_File() == before);

	// Changed: every key under [bob]; the other section kept.
	profile->Add_Wins(2);
	profile->Server = "south";
	profile->UpdateTime = Make_Wide("Janvier 5");
	profile->UpdateDate = Make_Wide("Mai");
	profile->Save(Wstring("Bob"));
	Check("save: Changed cleared", !profile->Changed);
	{
		INIClass back;
		RawFileClass file("wolinfoMD.ini");
		back.Load(file, false);
		char server[16] = {};
		char time[32] = {};
		char date[32] = {};
		char other[16] = {};
		back.ReadString("bob", "Server", "", server, sizeof server);
		back.ReadString("bob", "UpdateTime", "", time, sizeof time);
		back.ReadString("bob", "UpdateDate", "", date, sizeof date);
		back.ReadString("_Default_", "Server", "", other, sizeof other);
		Check("save: the counts and numbers", back.ReadInteger("bob", "Wins", 0) == 6
			&& back.ReadInteger("bob", "Losses", 0) == 6 && back.ReadInteger("bob", "Disconnects", 0) == 1
			&& back.ReadInteger("bob", "Rank", 0) == 10 && back.ReadInteger("bob", "Points", 0) == 900
			&& back.ReadInteger("bob", "Locale", 0) == 3 && back.ReadInteger("bob", "Country", 0) == 2
			&& back.ReadInteger("bob", "Color", 0) == 5);
		Check("save: the flags", back.ReadBool("bob", "LocaleVerified", false) && !back.ReadBool("bob", "MatchByRes", true));
		Check("save: the server", std::strcmp(server, "south") == 0);
		Check("save: the time's months back to English, the date narrowed as it is",
			std::strcmp(time, "Jan 5") == 0 && std::strcmp(date, "Mai") == 0);
		Check("save: the other section kept", std::strcmp(other, "east") == 0);
	}

	// Bit 1 of the options set: a name's profile is not written.
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &optionsBit1, 4);
	std::string const saved = Read_File();
	profile->Add_Losses(1);
	profile->Save(Wstring("Bob"));
	Check("save: options bit 1 set, nothing written, still changed", Read_File() == saved && profile->Changed);

	// An empty name: "_Default_", the options not looked at.
	profile->Save(Wstring(""));
	Check("save: an empty name writes _Default_ (bit 1 set all the same), Changed cleared", !profile->Changed);
	{
		INIClass back;
		RawFileClass file("wolinfoMD.ini");
		back.Load(file, false);
		Check("save: _Default_ holds the profile now, [bob] as it was",
			back.ReadInteger("_Default_", "Losses", 0) == 7 && back.ReadInteger("_Default_", "Wins", 0) == 6
				&& back.ReadInteger("bob", "Losses", 0) == 6);
	}
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &optionsOff, 4);

	// No file: made and opened for reading (as Load makes it); the INI's
	// writes go to that read-only handle and are lost, yet Changed is
	// cleared (quirk kept).
	unlink("wolinfoMD.ini");
	profile->Add_Wins(1);
	profile->Save(Wstring("Bob"));
	Check("save: no file: made, nothing in it, Changed cleared (quirk kept)", File_There() && Read_File().empty()
		&& !profile->Changed);

	Platform::Registry_Clear();
}

} // namespace

int main()
{
	mkdir("w20a_profile_test.d", 0755);
	if (chdir("w20a_profile_test.d") != 0) {
		std::printf("FAIL cannot enter w20a_profile_test.d\n");
		return 1;
	}
	Install_Months();
	TestReplaceAll();
	TestMonths();
	TestConstructor();
	TestLoad();
	TestSave();
	StringTable::Unload();
	StringTable::LabelCount = StringTable::ValueCount = 0;
	unlink("wolinfoMD.ini");
	if (chdir("..") == 0) {
		rmdir("w20a_profile_test.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w20a_profile: all passed\n");
	return 0;
}
