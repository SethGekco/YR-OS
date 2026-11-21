#pragma once
// Wave 19b (upper range): for tests that reach EventClass::
// Print_CRCs_Current_Player (0x64DEA0), converted in wave 19b (it was a
// seam the tests answered).
//
// The printer reads, for every house, its country at the country's
// TypeIndex in HouseTypeClass::Array and the colour scheme at its
// ColorSchemeIndex in ColorScheme::Array, draws a number from
// ScenarioClass::Instance->Random, and writes to debug page 4 (0x5BC450
// page, 0x5BCC90 clear, 0x5BCC40 cursor, 0x5BD1F0 print; not converted).
// W19uCrcWorld::Scope puts the countries and schemes the houses name into
// those lists for its length (unless told not to) (taking out what it added, putting the
// TypeIndex values back) and answers the debug pages; the page's lines are
// kept, formatted, in Lines. The printer writes SYNC<player>.TXT in the
// working directory: Enter / Leave move into the test's own `<test>.d`
// directory and back; Take reads the file and removes it.
//
// The Scope's handlers replace a test's own for those addresses and are
// removed when it ends (Pending::Handler does not put an earlier one back).

#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/pending.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace W19uCrcWorld {

// The debug page's lines (0x5BD1F0), formatted; a null name is a line
// with the value alone.
inline std::vector<std::string> Lines;
// The page block handed out for page 4, and the calls on it.
inline char Page[16];
inline int PagesAsked = 0;
inline int Clears = 0;
inline int Cursors = 0;

class Scope
{
public:
	// With `fillLists` false only the debug pages are answered (a test
	// that sets the lists up itself).
	explicit Scope(bool fillLists = true)
		: PageHandler(0x5BC450, [](int index) -> void * {
			  ++PagesAsked;
			  return index == 4 ? Page : nullptr;
		  }),
		  ClearHandler(0x5BCC90, [](void * page) { Clears += page == Page ? 1 : 100; }),
		  CursorHandler(0x5BCC40, [](void * page, int x, int y) { Cursors += page == Page && x == 0 && y == 0 ? 1 : 100; }),
		  PrintHandler(0x5BD1F0, [](void * page, char const * format, char const * name, int value) {
			  char text[256];
			  if (name != nullptr) {
				  std::snprintf(text, sizeof text, format, name, value);
			  } else {
				  std::snprintf(text, sizeof text, format, value);
			  }
			  Lines.push_back(page == Page ? text : std::string("?") + text);
		  })
	{
		Lines.clear();
		PagesAsked = Clears = Cursors = 0;
		for (int i = 0; fillLists && i < HouseClass::ArrayCount; ++i) {
			HouseClass * const house = HouseClass::ArrayItems[i];
			HouseTypeClass * const country = house->Type;
			if (country != nullptr) {
				int at = HouseTypeClass::Array.FindItemIndex(country);
				if (at == -1) {
					HouseTypeClass::Array.AddItem(country);
					Countries.push_back(country);
					at = HouseTypeClass::Array.Count - 1;
				}
				TypeIndexes.emplace_back(country, country->TypeIndex);
				country->TypeIndex = at;
			}
			while (ColorScheme::Array.Count <= house->ColorSchemeIndex) {
				auto * const scheme = new ColorScheme; // joins the list
				scheme->ID = static_cast<char *>(std::malloc(24));
				std::snprintf(scheme->ID, 24, "Scheme%d", ColorScheme::Array.Count - 1);
				Schemes.push_back(scheme);
			}
		}
	}

	~Scope()
	{
		for (auto it = TypeIndexes.rbegin(); it != TypeIndexes.rend(); ++it) {
			it->first->TypeIndex = it->second;
		}
		for (HouseTypeClass * const country : Countries) {
			int const at = HouseTypeClass::Array.FindItemIndex(country);
			if (at != -1) {
				HouseTypeClass::Array.RemoveItem(at);
			}
		}
		for (ColorScheme * const scheme : Schemes) {
			delete scheme; // leaves the list, frees the name
		}
	}

	Scope(Scope const &) = delete;
	Scope & operator=(Scope const &) = delete;

private:
	Pending::Handler PageHandler;
	Pending::Handler ClearHandler;
	Pending::Handler CursorHandler;
	Pending::Handler PrintHandler;
	std::vector<HouseTypeClass *> Countries;
	std::vector<std::pair<HouseTypeClass *, int>> TypeIndexes;
	std::vector<ColorScheme *> Schemes;
};

// Into `<name>.d` (made when missing); answers the directory left.
inline std::string Enter(char const * name)
{
	char previous[4096];
	if (getcwd(previous, sizeof previous) == nullptr) {
		previous[0] = '\0';
	}
	std::string const directory = std::string(name) + ".d";
	mkdir(directory.c_str(), 0755);
	if (chdir(directory.c_str()) != 0) {
		std::printf("cannot enter %s\n", directory.c_str());
	}
	return previous;
}

inline void Leave(std::string const & previous)
{
	if (!previous.empty() && chdir(previous.c_str()) != 0) {
		std::printf("cannot go back to %s\n", previous.c_str());
	}
}

// A file's bytes, the file then removed; empty when there is none.
inline std::string Take(char const * name)
{
	std::string text;
	if (std::FILE * const file = std::fopen(name, "rb")) {
		char buffer[4096];
		std::size_t got = 0;
		while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
		std::remove(name);
	}
	return text;
}

// Whether `text` holds `part`.
inline bool Has(std::string const & text, char const * part)
{
	return text.find(part) != std::string::npos;
}

} // namespace W19uCrcWorld
