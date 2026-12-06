// CDFileClass's default constructor and Is_Disk_Inserted (wave 27 batch
// w27b09). Expected values by hand from the disassembly: the constructor
// (0x47AA30) calls BufferIOFileClass's (0x431B20), clears the byte at
// +0x54 (IsDisabled) and sets the vtable 0x7E1668 (CDFileClass's);
// Is_Disk_Inserted (0x47AA50) copies "?:\*.*" (0x81C8F0, seven bytes),
// puts the low byte of ECX plus 'A' over the '?', asks FindFirstFileA and
// answers 0 for INVALID_HANDLE_VALUE, else closes the search (FindClose,
// its answer not read) and answers 1.
// VERIFIES 0x47AA30
// VERIFIES 0x47AA50
#include "file/cdfileclass.h"

#include "platform/findfile.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <typeinfo>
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

// --- FindFirstFileA and FindClose ---------------------------------------------

std::vector<std::string> patterns;
std::vector<void *> closed;
bool anything = true;
int closeAnswer = 1;
char searchTag = 0;

void * First(char const * pattern, Platform::FindData * data)
{
	patterns.push_back(pattern);
	if (!anything || data == nullptr) {
		return Platform::Find_Invalid();
	}
	std::strcpy(data->FileName, "SETUP.EXE");
	return &searchTag;
}

int Close(void * handle)
{
	closed.push_back(handle);
	return closeAnswer;
}

bool Inserted(int disk, char const * pattern, bool found)
{
	patterns.clear();
	closed.clear();
	anything = found;
	bool const answer = CDFileClass::Is_Disk_Inserted(disk);
	bool const asked = patterns.size() == 1 && patterns[0] == pattern;
	bool const closedOnce = found ? closed.size() == 1 && closed[0] == &searchTag : closed.empty();
	return asked && closedOnce && answer == found;
}

void TestIsDiskInserted()
{
	// VERIFIES 0x47AA50
	Platform::FindFirstHandler = &First;
	Platform::FindCloseHandler = &Close;
	Check("inserted: drive C: holds something", Inserted(2, "C:\\*.*", true));
	Check("inserted: drive D: holds nothing", Inserted(3, "D:\\*.*", false));
	Check("inserted: drive A:", Inserted(0, "A:\\*.*", true));
	// Only the low byte: 0x119 is Z:, -1 is '@' (0xFF + 0x41 in a byte).
	Check("inserted: the low byte only", Inserted(0x119, "Z:\\*.*", true));
	Check("inserted: -1 wraps to '@'", Inserted(-1, "@:\\*.*", false));
	// FindClose's answer is not read.
	closeAnswer = 0;
	Check("inserted: a failed close still answers 1", Inserted(4, "E:\\*.*", true));
	closeAnswer = 1;
	Platform::FindFirstHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
}

void TestConstructor()
{
	// VERIFIES 0x47AA30: over storage full of 0xA5, every field written.
	alignas(CDFileClass) unsigned char storage[sizeof(CDFileClass)];
	std::memset(storage, 0xA5, sizeof storage);
	CDFileClass * const file = new (storage) CDFileClass;
	FileClass & base = *file;
	Check("constructor: CDFileClass's vtable", typeid(base) == typeid(CDFileClass));
	Check("constructor: the search on (+0x54 cleared)", !file->IsDisabled);
	// BufferIOFileClass's constructor ran first.
	Check("constructor: a closed nameless file for reading", file->FileAccess == FileAccessMode::Read
		&& file->FilePointer == 0 && file->FileSize == -1 && file->Handle == -1 && file->FileName == nullptr
		&& !file->FileNameAllocated && !file->SkipCDCheck);
	Check("constructor: no buffer", !file->BufferAllocated && !file->IsOpen && !file->IsDiskOpen && !file->IsCached
		&& !file->IsChanged && !file->UseBuffer && file->BufferAccess == 0 && file->Buffer == nullptr
		&& file->BufferSize == 0 && file->BufferPos == 0 && file->BufferFilePos == 0 && file->BufferChangeBeg == -1
		&& file->BufferChangeEnd == -1 && file->BufferedFileSize == 0 && file->BufferFilePointer == 0
		&& file->TrueFileStart == 0);
	Check("constructor: no name through the slot", base.GetFileName() == nullptr);
	file->~CDFileClass();
}

} // namespace

int main()
{
	TestIsDiskInserted();
	TestConstructor();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w27b09_cdfile: all passed\n");
	return 0;
}
