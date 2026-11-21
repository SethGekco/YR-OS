#pragma once
// Wave 19b (upper range): for tests that reach EventClass::
// Print_CRCs_Current_Player (0x64DEA0), converted in wave 19b (it was a
// seam the tests answered).
//
// The printer reads, for every house, its country at the country's
// TypeIndex in HouseTypeClass::Array and the colour scheme at its
// ColorSchemeIndex in ColorScheme::Array, draws a number from
// ScenarioClass::Instance->Random, and writes to debug page 4 (0x5BC450
// page, 0x5BCC90 clear, 0x5BCC40 cursor, 0x5BD1F0 print; converted in wave
// 20a, game/debugpages.h). W19uCrcWorld::Scope puts the countries and
// schemes the houses name into those lists for its length (unless told
// not to) (taking out what it added, putting the TypeIndex values back)
// and puts a real page in the table as page 4 with the window up
// (DebugPages::Visible, so that the page prints; no current page, so
// nothing is drawn), as 0x5BC180 makes it (spaces, colour 0, the cursor
// at 0, 0, the window 80 x 25), and the table and flags back when it
// ends; PageLines() reads the page's lines back. The printer writes
// SYNC<player>.TXT in the working directory: Enter / Leave move into the
// test's own `<test>.d` directory and back; Take reads the file and
// removes it.

#include "convert/colorscheme.h"
#include "game/debugpages.h"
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

// Debug page 4 while a Scope lasts.
inline DebugPage Page;

// The page as 0x5BC180 makes it.
inline void Reset_Page()
{
	std::memset(Page.Text, ' ', sizeof Page.Text);
	std::memset(Page.Colors, 0, sizeof Page.Colors);
	Page.Color = 0;
	Page.DrawnColor = 0;
	Page.Index = 4;
	Page.CursorX = 0;
	Page.CursorY = 0;
	Page.WindowX = 0;
	Page.WindowY = 0;
	Page.Width = DebugPage::Columns;
	Page.Height = DebugPage::Rows;
	Page.Changed = false;
}

// The page's lines (the cells are column * 25 + row), each without its
// trailing spaces, the empty lines at the bottom left out.
inline std::vector<std::string> PageLines()
{
	std::vector<std::string> lines;
	for (int row = 0; row < DebugPage::Rows; ++row) {
		std::string line;
		for (int column = 0; column < DebugPage::Columns; ++column) {
			line += Page.Text[column * DebugPage::Rows + row];
		}
		line.erase(line.find_last_not_of(' ') + 1);
		lines.push_back(line);
	}
	while (!lines.empty() && lines.back().empty()) {
		lines.pop_back();
	}
	return lines;
}

class Scope
{
public:
	// With `fillLists` false only the debug pages are answered (a test
	// that sets the lists up itself).
	explicit Scope(bool fillLists = true)
		: EarlierPage(DebugPages::Pages[4]), EarlierVisible(DebugPages::Visible),
		  EarlierCurrent(DebugPages::CurrentPage)
	{
		Reset_Page();
		DebugPages::Pages[4] = &Page;
		DebugPages::Visible = true;
		DebugPages::CurrentPage = nullptr;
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
		DebugPages::Pages[4] = EarlierPage;
		DebugPages::Visible = EarlierVisible;
		DebugPages::CurrentPage = EarlierCurrent;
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
	DebugPage * EarlierPage;
	bool EarlierVisible;
	DebugPage * EarlierCurrent;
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
