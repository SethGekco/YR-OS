// Wave 22b (middle range): the random-map generator's pruning of its map
// cache (mapseed/rmgcache), with the file search handed listings of our
// own and the files to delete made in a folder of the host's temporary
// directory (the deletion names the files without rmcache\, so it looks
// in the current folder). Expected values by hand from the pseudocode.
// VERIFIES 0x595CE0
#include "mapseed/rmgcache.h"

#include "platform/findfile.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::vector<Platform::FindData> Entries;
std::size_t At = 0;
std::string Pattern;
int Closes = 0;
int Handle = 0;

void * First(char const * pattern, Platform::FindData * data)
{
	Pattern = pattern;
	if (Entries.empty()) {
		return Platform::Find_Invalid();
	}
	At = 1;
	*data = Entries[0];
	return &Handle;
}

int Next(void *, Platform::FindData * data)
{
	if (At >= Entries.size()) {
		return 0;
	}
	*data = Entries[At++];
	return 1;
}

int Close(void *)
{
	++Closes;
	return 1;
}

std::string Name(int i)
{
	char name[16];
	std::snprintf(name, sizeof(name), "c%02d.mmp", i);
	return name;
}

// `count` entries c00.mmp ..., each last accessed at (i * 7) % count + 1,
// high word 1; their files made in the current folder.
void Listing(int count, bool files = true)
{
	Entries.clear();
	for (int i = 0; i < count; ++i) {
		Platform::FindData data;
		data.LastAccessTime[0] = static_cast<unsigned>((i * 7) % count + 1);
		data.LastAccessTime[1] = 1;
		std::strcpy(data.FileName, Name(i).c_str());
		Entries.push_back(data);
		if (files) {
			std::FILE * const file = std::fopen(Name(i).c_str(), "wb");
			std::fclose(file);
		}
	}
}

bool Exists(int i)
{
	return fs::exists(Name(i));
}

int Left(int count)
{
	int left = 0;
	for (int i = 0; i < count; ++i) {
		left += Exists(i) ? 1 : 0;
	}
	return left;
}

void Clean()
{
	for (int i = 0; i < 100; ++i) {
		std::remove(Name(i).c_str());
	}
}

} // namespace

int main()
{
	fs::path const saved = fs::current_path();
	fs::path const dir = fs::temp_directory_path() / "w22m_rmg_cache";
	fs::remove_all(dir);
	fs::create_directories(dir);
	fs::current_path(dir);
	Platform::FindFirstHandler = First;
	Platform::FindNextHandler = Next;
	Platform::FindCloseHandler = Close;

	// 75 found: the five oldest go (times 1..5: (i * 7) % 75 is 0..4 for
	// i 0, 43, 11, 54 and 22).
	Listing(75);
	RMG::PruneMapCache();
	Check("the pattern", Pattern == "rmcache\\*.mmp");
	Check("closed once", Closes == 1);
	Check("75: the five oldest deleted", !Exists(0) && !Exists(43) && !Exists(11) && !Exists(54) && !Exists(22));
	Check("75: seventy left", Left(75) == 70);
	Clean();

	// 70 found: nothing to do.
	Listing(70);
	RMG::PruneMapCache();
	Check("70: none deleted", Left(70) == 70);
	Clean();

	// Without a last access time, the creation time; without that, the
	// last write time; with no time at all, never.
	Listing(73);
	Entries[5].LastAccessTime[1] = 0;
	Entries[5].CreationTime[0] = 0;
	Entries[5].CreationTime[1] = 1; // before every access time
	Entries[6].LastAccessTime[1] = 0;
	Entries[6].LastWriteTime[1] = 1; // 2^32 + 0, as old
	Entries[7].LastAccessTime[0] = 0;
	Entries[7].LastAccessTime[1] = 0; // no time: skipped
	// 5 and 6 tie at 2^32 (the first kept, so 5 goes, then 6), then the
	// oldest access time ((i * 7) % 73 + 1 is 1 for i 0).
	RMG::PruneMapCache();
	Check("creation time", !Exists(5));
	Check("last write time", !Exists(6));
	Check("no time: kept", Exists(7));
	Check("then the oldest access", !Exists(0) && Left(73) == 70);
	Clean();

	// The oldest's file is not there: the pruning stops at once.
	Listing(72);
	std::remove(Name(0).c_str());
	RMG::PruneMapCache();
	Check("a failed deletion stops it", Left(72) == 71);
	Clean();

	// Nothing found.
	Entries.clear();
	Closes = 0;
	RMG::PruneMapCache();
	Check("nothing found: not closed", Closes == 0);

	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
	fs::current_path(saved);
	fs::remove_all(dir);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
