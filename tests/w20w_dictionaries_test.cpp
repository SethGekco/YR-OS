// The online code's dictionaries (wave 20a, WOL pass): the five start-up
// constructors (128 buckets, zeroed; NetShare::HashName; thresholds 0.2
// and 0.8; MinTableSize 128), the Expand copies of the three table types
// (the table doubled with every key found again; nothing under KeepSize),
// the guarded Shrink copies (halved only above MinTableSize and without
// KeepSize), and the sink slots that fill the tables: OnSetLocale (the
// session's handle lower-cased as the key; `res` not read; an earlier
// entry replaced), OnSetTeam (nothing on failure; otherwise idxSide and
// Teams) and OnHighscore (nothing on failure; each record of the list by
// its lower-cased login name, a later one replacing an earlier). Expected
// values by hand from the disassembly.
// VERIFIES 0x77C3B0
// VERIFIES 0x77C180
// VERIFIES 0x77BFB0
// VERIFIES 0x77BDE0
// VERIFIES 0x77BA40
// VERIFIES 0x7AE020
// VERIFIES 0x7AE510
// VERIFIES 0x7AE0E0
// VERIFIES 0x7ADF70
// VERIFIES 0x7AE460
// VERIFIES 0x7AEF50
// VERIFIES 0x7ABAF0
// VERIFIES 0x7ABFA0
// VERIFIES 0x7A3B30
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "w20w_sinks.h"
#include "wol/dictionaries.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class V>
bool Fresh(Dictionary<Wstring, V> const & table)
{
	if (table.Table == nullptr || table.TableSize != 128 || table.TableBits != 7 || table.Count != 0
		|| table.HashFunction != &NetShare::HashName || table.MinTableSize != 128 || table.KeepSize
		|| table.ShrinkThreshold != 0.2 || table.ExpandThreshold != 0.8) {
		return false;
	}
	for (unsigned i = 0; i < table.TableSize; ++i) {
		if (table.Table[i] != nullptr) {
			return false;
		}
	}
	return true;
}

void TestConstructors()
{
	Check("locales built", Fresh(WOL::Locales));
	Check("teams built", Fresh(WOL::Teams));
	Check("high scores built", Fresh(WOL::Highscores));
	Check("ladders built", Fresh(WOL::Ladders));
	Check("tournament ladders built", Fresh(WOL::TournamentLadders));
}

template<class V>
bool Has(Dictionary<Wstring, V> & table, char const * key)
{
	return table.Find(Wstring(key)) != nullptr;
}

template<class V>
void TestGrowth(char const * name)
{
	char what[96];
	Dictionary<Wstring, V> table(2, &NetShare::HashName);
	table.Insert(Wstring("alice"), V{});
	table.Insert(Wstring("bob"), V{}); // 2 / 2 reaches 0.8: grown to 4
	std::snprintf(what, sizeof what, "%s: grown by the insert", name);
	Check(what, table.TableSize == 4 && table.TableBits == 2 && Has(table, "alice") && Has(table, "bob"));
	table.Expand();
	std::snprintf(what, sizeof what, "%s: expanded", name);
	Check(what, table.TableSize == 8 && table.TableBits == 3 && table.Count == 2 && Has(table, "alice")
		&& Has(table, "bob") && !Has(table, "carol"));
	table.KeepSize = true;
	table.Expand();
	std::snprintf(what, sizeof what, "%s: kept size", name);
	Check(what, table.TableSize == 8 && table.TableBits == 3);

	// The guarded Shrink: not at MinTableSize (2 here), nor under KeepSize.
	table.KeepSize = false;
	WOL::Shrink_Table(table);
	std::snprintf(what, sizeof what, "%s: shrunk", name);
	Check(what, table.TableSize == 4 && table.TableBits == 2 && Has(table, "alice") && Has(table, "bob"));
	table.KeepSize = true;
	WOL::Shrink_Table(table);
	std::snprintf(what, sizeof what, "%s: no shrink under KeepSize", name);
	Check(what, table.TableSize == 4);
	table.KeepSize = false;
	WOL::Shrink_Table(table);
	WOL::Shrink_Table(table);
	std::snprintf(what, sizeof what, "%s: not below MinTableSize", name);
	Check(what, table.TableSize == 2 && table.TableBits == 1 && Has(table, "alice") && Has(table, "bob"));
}

int * Value(Dictionary<Wstring, int> & table, char const * key)
{
	return table.Find(Wstring(key));
}

void TestLocaleAndTeam()
{
	W20wSinks::ChatSink * const sink = new W20wSinks::ChatSink();
	std::strcpy(SessionClass::Instance.Handle, "Alice");
	Check("locale: 0", sink->OnSetLocale(-1, 3) == 0);
	Check("locale: res not read, the key lower-cased", WOL::Locales.Count == 1 && Value(WOL::Locales, "alice") != nullptr
		&& *Value(WOL::Locales, "alice") == 3 && Value(WOL::Locales, "Alice") == nullptr);
	sink->OnSetLocale(0, 7);
	Check("locale: replaced", WOL::Locales.Count == 1 && *Value(WOL::Locales, "alice") == 7);
	std::strcpy(SessionClass::Instance.Handle, "BOB");
	sink->OnSetLocale(0, 2);
	Check("locale: another player", WOL::Locales.Count == 2 && *Value(WOL::Locales, "bob") == 2
		&& *Value(WOL::Locales, "alice") == 7);

	SessionClass::Instance.idxSide = 9;
	Check("team: failure 0", sink->OnSetTeam(1, 4) == 0);
	Check("team: failure keeps nothing", SessionClass::Instance.idxSide == 9 && WOL::Teams.Count == 0);
	Check("team: 0", sink->OnSetTeam(0, 4) == 0);
	Check("team: the side and the table", SessionClass::Instance.idxSide == 4 && WOL::Teams.Count == 1
		&& *Value(WOL::Teams, "bob") == 4);
	sink->OnSetTeam(0, 1);
	Check("team: replaced", SessionClass::Instance.idxSide == 1 && WOL::Teams.Count == 1 && *Value(WOL::Teams, "bob") == 1);
	Check("chat: no unconverted slot reached", W20wSinks::Unconverted() == 0);
	sink->AddRef();
	sink->Release(); // freed
	std::memset(SessionClass::Instance.Handle, 0, sizeof SessionClass::Instance.Handle);
	SessionClass::Instance.idxSide = 0;
}

WOL::THighscore Record(char const * name, unsigned points, unsigned rank)
{
	WOL::THighscore record;
	std::strcpy(record.login_name, name);
	record.SKU = 0x2100;
	record.wins = points / 10;
	record.losses = 1;
	record.points = points;
	record.rank = rank;
	record.accomplishments = 5;
	return record;
}

void TestHighscore()
{
	W20wSinks::NetUtilSink * const sink = new W20wSinks::NetUtilSink();
	WOL::THighscore list[3] = {Record("Bob", 100, 7), Record("CAROL", 200, 3), Record("bob", 150, 6)};
	list[0].next = &list[1];
	list[1].next = &list[2];
	Check("high score: failure 0", sink->OnHighscore(0x80004005, list, 3, 0, 0) == 0);
	Check("high score: failure keeps nothing", WOL::Highscores.Count == 0);
	Check("high score: 0", sink->OnHighscore(0, list, 3, 0, 0) == 0);
	WOL::THighscore const * const bob = WOL::Highscores.Find(Wstring("bob"));
	WOL::THighscore const * const carol = WOL::Highscores.Find(Wstring("carol"));
	Check("high score: two players, the later bob kept", WOL::Highscores.Count == 2 && bob != nullptr
		&& carol != nullptr && bob->points == 150 && bob->rank == 6 && std::strcmp(bob->login_name, "bob") == 0);
	Check("high score: the record copied whole", carol->SKU == 0x2100 && carol->wins == 20 && carol->losses == 1
		&& carol->points == 200 && carol->rank == 3 && carol->accomplishments == 5 && carol->next == &list[2]
		&& std::strcmp(carol->login_name, "CAROL") == 0);
	Check("high score: an empty list", sink->OnHighscore(0, nullptr, 0, 0, 0) == 0 && WOL::Highscores.Count == 2);
	Check("net util: no unconverted slot reached", W20wSinks::Unconverted() == 0);
	sink->AddRef();
	sink->Release(); // freed
}

} // namespace

int main()
{
	TestConstructors();
	TestGrowth<int>("<Wstring, int>");
	TestGrowth<WOL::TLadder>("<Wstring, TLadder>");
	TestGrowth<WOL::THighscore>("<Wstring, THighscore>");
	TestLocaleAndTeam();
	TestHighscore();
	if (failures == 0) {
		std::printf("w20w_dictionaries_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
