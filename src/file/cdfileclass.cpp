#include "file/cdfileclass.h"

#include "library/beta3.h"
#include "library/library.h"
#include "platform/findfile.h"
#include "runtime/wstring.h"

#include <cstdlib>
#include <cstring>

CDFileClass::SearchPath * CDFileClass::First = nullptr;
int CDFileClass::CurrentDrive = 0;
int CDFileClass::LastDrive = 0;

namespace {

// _strdup (0x7D5408): a malloc'ed copy, null for null or no memory.
char * Duplicate(char const * text)
{
	if (text == nullptr) {
		return nullptr;
	}
	std::size_t const size = std::strlen(text) + 1;
	char * const copy = static_cast<char *>(std::malloc(size));
	if (copy != nullptr) {
		std::memcpy(copy, text, size);
	}
	return copy;
}

} // namespace

// gamemd 0x47AA50 CDFileClass::Is_Disk_Inserted(int) (?)
bool CDFileClass::Is_Disk_Inserted(int disk)
{
	char scan[7];
	std::memcpy(scan, "?:\\*.*", sizeof scan); // 0x81C8F0, its seven bytes
	scan[0] = static_cast<char>(static_cast<unsigned char>(disk) + 'A'); // add $0x41,%cl
	Platform::FindData found;
	void * const search = Platform::Find_First(scan, &found); // FindFirstFileA, 0x7E1208
	if (search == Platform::Find_Invalid()) {
		return false;
	}
	Platform::Find_Close(search); // 0x7E1300
	return true;
}

// gamemd 0x47ADA0 CDFileClass::SetDrive(int) (?)
void CDFileClass::SetDrive(int drive)
{
	LastDrive = CurrentDrive;
	CurrentDrive = drive;
}

// gamemd 0x47AD50 CDFileClass::AddSearchPath(const char*) (?)
void CDFileClass::AddSearchPath(char const * path)
{
	SearchPath * const node = new SearchPath;
	// The original's _strdup faults on a null path; a null stays null here.
	node->Path = Duplicate(path);
	node->Next = nullptr;
	if (First == nullptr) {
		First = node;
		return;
	}
	SearchPath * last = First;
	while (last->Next != nullptr) {
		last = last->Next;
	}
	last->Next = node;
}

// gamemd 0x47ADC0 CDFileClass::ClearSearchPaths() (?)
void CDFileClass::ClearSearchPaths()
{
	SearchPath * node = First;
	while (node != nullptr) {
		SearchPath * const next = node->Next;
		if (node->Path != nullptr) {
			std::free(const_cast<char *>(node->Path));
		}
		delete node;
		node = next;
	}
	First = nullptr;
}

// gamemd 0x535A60 CDFileClass::~CDFileClass()
// gamemd 0x401950 CDFileClass::~CDFileClass() (deleting)
CDFileClass::~CDFileClass()
{
	// The vtable 0x7E1668 set, then a jump to 0x431B80.
}

// gamemd 0x47A9D0 CDFileClass::CDFileClass(const char*) (?)
CDFileClass::CDFileClass(char const * fileName)
	: BufferIOFileClass()
{
	IsDisabled = false;
	CDFileClass::SetFileName(fileName);
}

// gamemd 0x47AA00 CDFileClass::CDFileClass(Wstring const&) (?)
CDFileClass::CDFileClass(Wstring const & fileName)
	: BufferIOFileClass()
{
	IsDisabled = false;
	CDFileClass::SetFileName(fileName.PeekBuffer());
}

// gamemd 0x47AAB0 CDFileClass::Open(FileAccessMode)
bool CDFileClass::Open(FileAccessMode access)
{
	return BufferIOFileClass::Open(access);
}

// gamemd 0x47AF10 CDFileClass::OpenEx(const char*, FileAccessMode)
bool CDFileClass::OpenEx(char const * fileName, FileAccessMode access)
{
	BufferIOFileClass::Close();
	if (fileName == nullptr) {
		// ENOENT; the original then goes on with the null name.
		CDCheck(2, false, nullptr); // slot 16
	}
	if (!IsDisabled && access != FileAccessMode::Write) {
		SetFileName(fileName); // slot 2
		return BufferIOFileClass::Open(access);
	}
	BufferIOFileClass::SetFileName(fileName);
	return BufferIOFileClass::Open(access);
}

// gamemd 0x47AA30 CDFileClass::CDFileClass()
CDFileClass::CDFileClass()
	: BufferIOFileClass()
{
	IsDisabled = false;
}

// gamemd 0x47AE10 CDFileClass::SetFileName(const char*)
char const * CDFileClass::SetFileName(char const * fileName)
{
	if constexpr (Library::Points) {
		// LIBRARY Beta3 -MOD<path> (NPatch AE): the mod's folder first.
		if (!IsDisabled) {
			if (char const * const own = Library::Beta3::Mod_File(fileName)) {
				BufferIOFileClass::SetFileName(own);
				if (BufferIOFileClass::Exists(false)) {
					return GetFileName();
				}
			}
		}
	}
	BufferIOFileClass::SetFileName(fileName);
	if (IsDisabled || First == nullptr || BufferIOFileClass::Exists(false)) {
		return GetFileName(); // slot 1
	}
	for (SearchPath const * path = First; path != nullptr; path = path->Next) {
		char candidate[260];
		std::strncpy(candidate, path->Path, sizeof(candidate) - 1);
		candidate[sizeof(candidate) - 1] = '\0';
		std::strncat(candidate, fileName, sizeof(candidate) - 1 - std::strlen(candidate));
		BufferIOFileClass::SetFileName(candidate);
		if (BufferIOFileClass::Exists(false)) {
			return GetFileName();
		}
	}
	BufferIOFileClass::SetFileName(fileName);
	return GetFileName();
}
