// The CD file search paths set from a list, and the file search along
// them (wave 18, lower range).
//
// Expected values by hand from the disassembly. The drives are the test's:
// a volume-label handler that knows D: as "YR1" and nothing else, and the
// marker "D:\YR1.dsk", a plain file name on the host, made in the working
// directory (as w14l_launcher_test does). The file search goes to handlers
// that answer from a small table.
// VERIFIES 0x47AB10
// VERIFIES 0x47AAC0
// VERIFIES 0x47AF70
// VERIFIES 0x47B0C0
// VERIFIES 0x47B130
#include "file/cdfileclass.h"
#include "platform/cd.h"
#include "platform/findfile.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <string>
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

bool Label(char const * root, char * label, unsigned size, unsigned * lastError)
{
	if (std::strcmp(root, "D:\\") == 0) {
		std::snprintf(label, size, "YR1");
		return true;
	}
	*lastError = 3;
	return false;
}

std::vector<std::string> Paths()
{
	std::vector<std::string> paths;
	for (CDFileClass::SearchPath const * path = CDFileClass::First; path != nullptr; path = path->Next) {
		paths.emplace_back(path->Path);
	}
	return paths;
}

char const Marker[] = "D:\\YR1.dsk";

void TestSetSearchPaths()
{
	std::FILE * const file = std::fopen(Marker, "wb");
#ifdef _WIN32
	// D:\ is a drive on Windows: the marker needs a writable D:, which the
	// Wine prefix has not, and every case here needs the disc.
	if (file == nullptr) {
		std::printf("note: no drive D: to put %s on; the search path cases are skipped\n", Marker);
		return;
	}
#endif
	if (file != nullptr) {
		std::fclose(file);
	}
	Platform::VolumeLabelHandler = Label;
	CDFileClass::ClearSearchPaths();
	CDFileClass::RawPath[0] = '\0';
	int const oldDrive = CDFileClass::CurrentDrive;
	CDFileClass::CurrentDrive = 0;

	Check("null: false", !CDFileClass::SetSearchPaths(nullptr) && CDFileClass::RawPath[0] == '\0');
	// D: is the disc (2), C: has no label, ?: without a drive in use is
	// skipped, the empty entry too, B: has no label.
	Check("list: found", !CDFileClass::SetSearchPaths("D:;C:\\data;?:;;B:"));
	Check("list: D: alone", Paths() == std::vector<std::string>{"D:"});
	Check("list: the raw path", std::strcmp(CDFileClass::RawPath, ";D:;C:\\data;?:;;B:") == 0);
	// ?: with D: in use: D:.
	CDFileClass::CurrentDrive = 3;
	Check("?: found", !CDFileClass::SetSearchPaths("?:"));
	Check("?: the drive's letter", Paths() == std::vector<std::string>{"D:", "D:"});
	// ?:\x with E: in use: found, though E: answers -1; nothing added.
	CDFileClass::CurrentDrive = 4;
	Check("?: with no disc: found all the same", !CDFileClass::SetSearchPaths("?:\\x"));
	Check("?: with no disc: nothing added", Paths().size() == 2);
	// A: is skipped, C:\ has no label: nothing found.
	Check("none: true", CDFileClass::SetSearchPaths("A:;C:\\"));
	Check("none: the raw path", std::strcmp(CDFileClass::RawPath, ";D:;C:\\data;?:;;B:;?:;?:\\x;A:;C:\\") == 0);
	// A trailing '\\' is added to D:sub; ?:\\x with D: in use is D:\\x\\.
	CDFileClass::CurrentDrive = 3;
	CDFileClass::RawPath[0] = '\0';
	CDFileClass::SetSearchPaths("D:sub;?:\\x");
	Check("separators", Paths() == std::vector<std::string>{"D:", "D:", "D:sub\\", "D:\\x\\"});

	// Refresh: the list made afresh from RawPath, which is appended to
	// itself.
	Check("refresh: found", !CDFileClass::RefreshSearchPaths());
	Check("refresh: the list", Paths() == std::vector<std::string>{"D:sub\\", "D:\\x\\"});
	Check("refresh: the raw path doubled", std::strcmp(CDFileClass::RawPath, ";D:sub;?:\\x;;D:sub;?:\\x") == 0);
	// The executable appends to the raw path and copies an entry into its
	// stack buffer unbounded: only FIX CDSearchPathBound cuts them.
	if constexpr (Fixes::Enabled) {
		// FIX CDSearchPathBound (the raw path cut at its 0x1FF
		// characters)
		for (int i = 0; i < 8; ++i) {
			CDFileClass::RefreshSearchPaths();
		}
		Check("refresh: cut", std::strlen(CDFileClass::RawPath) == 0x1FF);
		// An entry is cut to 258 characters and given its '\\'.
		CDFileClass::ClearSearchPaths();
		std::string const longEntry = "D:" + std::string(300, 'y');
		CDFileClass::SetSearchPaths(longEntry.c_str());
		Check("long entry: cut", Paths().size() == 1 && Paths()[0].size() == 259 && Paths()[0].back() == '\\');
	}

	CDFileClass::ClearSearchPaths();
	CDFileClass::RawPath[0] = '\0';
	CDFileClass::CurrentDrive = oldDrive;
	Platform::VolumeLabelHandler = nullptr;
	std::remove(Marker);
}

// The file search's table: pattern -> (attributes, name).
struct Entry
{
	char const * Pattern;
	unsigned Attributes;
	char const * Name;
};
Entry const table[] = {
	{"x.mix", 0, "x.mix"},
	{"a\\y.mix", 0x10, "Y.MIX"},  // a directory: refused
	{"b\\y.mix", 0x80, "Y2.MIX"},
	{"c\\y.mix", 0x80, "Y3.MIX"},
	{"a\\z.mix", 0x02, "Z.MIX"},  // hidden
};
int handles[8];
std::vector<int> closed;
int nextCalls = 0;
int nextAnswer = 1;

void * First(char const * pattern, Platform::FindData * data)
{
	for (std::size_t i = 0; i < sizeof(table) / sizeof(table[0]); ++i) {
		if (std::strcmp(pattern, table[i].Pattern) == 0) {
			data->Attributes = table[i].Attributes;
			std::strcpy(data->FileName, table[i].Name);
			return &handles[i];
		}
	}
	return Platform::Find_Invalid();
}

int Next(void * handle, Platform::FindData * data)
{
	++nextCalls;
	if (handle == &handles[2] && nextCalls == 1) {
		std::strcpy(data->FileName, "MORE.MIX");
		data->Attributes = 0x10; // not looked at
		return nextAnswer;
	}
	return 0;
}

int Close(void * handle)
{
	closed.push_back(static_cast<int>(static_cast<int *>(handle) - handles));
	return 1;
}

void TestFind()
{
	Platform::FindFirstHandler = First;
	Platform::FindNextHandler = Next;
	Platform::FindCloseHandler = Close;
	CDFileClass::ClearSearchPaths();
	CDFileClass::AddSearchPath("a\\");
	CDFileClass::AddSearchPath("b\\");
	CDFileClass::AddSearchPath("c\\");

	char name[260];
	Check("first: null", !CDFileClass::FindFirst(nullptr));
	// As named.
	std::strcpy(name, "x.mix");
	CDFileClass::FindHandle = &handles[7];
	Check("first: as named", CDFileClass::FindFirst(name) && std::strcmp(name, "x.mix") == 0
		&& CDFileClass::FindHandle == &handles[0]);
	Check("first: the old search closed", closed == std::vector<int>{7});
	// Along the paths: a\ is a directory, b\ is a file.
	std::strcpy(name, "y.mix");
	Check("first: along the paths", CDFileClass::FindFirst(name) && std::strcmp(name, "Y2.MIX") == 0
		&& CDFileClass::FindHandle == &handles[2]);
	Check("first: the refused search not closed", closed == std::vector<int>{7, 0});
	// Next: one more, then none.
	Check("next: one more", CDFileClass::FindNext(name) && std::strcmp(name, "MORE.MIX") == 0);
	Check("next: none", !CDFileClass::FindNext(name) && name[0] == '\0');
	Check("next: null", !CDFileClass::FindNext(nullptr));
	// FindNextFileA answering other than 1 counts as none.
	nextCalls = 0;
	nextAnswer = 2;
	std::strcpy(name, "keep");
	Check("next: 2 is not 1", !CDFileClass::FindNext(name) && name[0] == '\0');
	// Nothing found: false, no search kept, the name as it was.
	std::strcpy(name, "z.mix");
	Check("first: none", !CDFileClass::FindFirst(name) && std::strcmp(name, "z.mix") == 0
		&& CDFileClass::FindHandle == Platform::Find_Invalid());
	Check("first: none closed the last", closed == std::vector<int>{7, 0, 2});
	std::strcpy(name, "keep");
	Check("next: no search", !CDFileClass::FindNext(name) && name[0] == '\0');
	// FindClose: nothing without a search; one open is closed and forgotten.
	CDFileClass::FindClose();
	Check("close: no search", closed == std::vector<int>{7, 0, 2});
	CDFileClass::FindHandle = &handles[5];
	CDFileClass::FindClose();
	Check("close: closed", closed == std::vector<int>{7, 0, 2, 5} && CDFileClass::FindHandle == Platform::Find_Invalid());

	CDFileClass::ClearSearchPaths();
	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
}

} // namespace

int main()
{
	TestSetSearchPaths();
	TestFind();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_cdsearch: all passed\n");
	return 0;
}
