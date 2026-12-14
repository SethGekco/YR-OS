#include "library/gamma10.h"

#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "movie/movie.h"
#include "platform/stricmp.h"
#include "platform/window.h"
#include "runtime/debuglog.h"
#include "text/stringtable.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <string>

// Not game functions: library Gamma 10's movie list (Ares 0.E,
// new/movies); gamma10.h.

namespace Library {
namespace Gamma10 {

namespace {

char const Unlocked_Section[] = "UnlockedMovies";

struct Movie
{
	std::string Filename;
	std::string Description;
	bool Unlockable = true;
	bool Unlocked = false;
	MovieUnlockableInfo Info{};
};
// A deque, so the entries (the list box's item data points at Info) never
// move.
std::deque<Movie> Movies;
bool Read = false;

// `name` without a path or extension, compared with a listed file name.
bool Same_Movie(std::string const & listed, char const * name)
{
	char const * start = name;
	for (char const * c = name; *c != '\0'; ++c) {
		if (*c == '\\' || *c == '/' || *c == ':') {
			start = c + 1;
		}
	}
	char const * const dot = std::strrchr(start, '.');
	std::size_t const length = dot != nullptr ? static_cast<std::size_t>(dot - start) : std::strlen(start);
	if (length != listed.size()) {
		return false;
	}
	std::string const bare(start, length);
	return Platform_Stricmp(bare.c_str(), listed.c_str()) == 0;
}

void Read_Movies()
{
	if (Read) {
		return;
	}
	Read = true;
	CCINIClass list;
	CCFileClass file("MOVIEMD.INI");
	if (file.Exists(false)) {
		list.ReadCCFile(&file, false, false);
	}
	Read_Movie_List(&list);
}

} // namespace

void Read_Movie_List(CCINIClass * ini)
{
	Movies.clear();
	Read = true;
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char const * const section = "Movies";
	int const count = ini->GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		char name[0x80];
		if (ini->ReadString(section, ini->GetKeyName(section, i), "", name, sizeof name) == 0) {
			continue;
		}
		// The names are given without .BIK; one given with it is taken
		// too.
		char * const dot = std::strrchr(name, '.');
		if (dot != nullptr && Platform_Stricmp(dot, ".BIK") == 0) {
			*dot = '\0';
		}
		char description[0x80];
		if (ini->ReadString(name, "Description", "", description, sizeof description) == 0) {
			Debug::Log("[%s] has no Description=; left out of the movie list.\n", name);
			continue;
		}
		Movie & movie = Movies.emplace_back();
		movie.Filename = name;
		movie.Description = description;
		movie.Unlockable = ini->ReadBool(name, "Unlockable", true);
		movie.Unlocked = CCINIClass::INI_RA2MD.ReadBool(Unlocked_Section, name, false);
		movie.Info.Filename = movie.Filename.c_str();
		movie.Info.Description = movie.Description.c_str();
		movie.Info.DiskRequired = -1; // no disc asked for, as the intro
	}
}

bool Fill_Movies(void * listBox)
{
	if (!In_Series()) {
		return false;
	}
	Read_Movies();
	if (Movies.empty()) {
		return false; // gamemd's lists and trackers
	}
	for (Movie & movie : Movies) {
		if (movie.Unlockable && !movie.Unlocked) {
			continue;
		}
		char16_t const * const text = StringTable::LoadString(movie.Info.Description, nullptr, "gamma10movies.cpp", 0);
		std::intptr_t const item = Platform::Send_Message(listBox, 0x4CD, 0, reinterpret_cast<std::intptr_t>(text));
		if (item != -1) {
			Platform::Send_Message(listBox, 0x19A, static_cast<std::uintptr_t>(item), // LB_SETITEMDATA
				reinterpret_cast<std::intptr_t>(&movie.Info));
		}
	}
	return true;
}

MovieUnlockableInfo const * Listed_Movie(int answer)
{
	if (!In_Series()) {
		return nullptr;
	}
	auto const word = static_cast<std::uint32_t>(answer);
	for (Movie const & movie : Movies) {
		if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&movie.Info)) == word) {
			return &movie.Info;
		}
	}
	return nullptr;
}

bool Unlock_Movie(char const * name)
{
	if (!In_Series() || name == nullptr) {
		return false;
	}
	Read_Movies();
	for (Movie & movie : Movies) {
		if (movie.Unlockable && !movie.Unlocked && Same_Movie(movie.Filename, name)) {
			movie.Unlocked = true;
			CCINIClass::INI_RA2MD.WriteBool(Unlocked_Section, movie.Filename.c_str(), true);
			return true;
		}
	}
	return false;
}

void Movie_Played(char const * name)
{
	if (Unlock_Movie(name)) {
		RawFileClass file("RA2MD.INI");
		CCINIClass::INI_RA2MD.WriteCCFile(&file, false);
	}
}

void Reset_Movies()
{
	Movies.clear();
	Read = false;
}

} // namespace Gamma10
} // namespace Library
