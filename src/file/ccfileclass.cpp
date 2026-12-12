#include "file/ccfileclass.h"

#include "cddrive/cd.h"

#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"

#include <cstdlib>
#include <cstring>
#include <new>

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

// gamemd 0x4739F0 CCFileClass::CCFileClass(const char*)
CCFileClass::CCFileClass(char const * fileName)
	: CDFileClass()
	, Buffer(nullptr, 0)
	, Position(0)
	, Availablility(0)
{
	// A direct call of CDFileClass's body, not through the vtable.
	CDFileClass::SetFileName(fileName);
}

// gamemd 0x535A70 CCFileClass::~CCFileClass()
// gamemd 0x4019A0 CCFileClass::~CCFileClass() (deleting)
CCFileClass::~CCFileClass()
{
	Position = 0; // +0x64
	// The Buffer at +0x58 goes (0x43AE50), then CDFileClass's destructor
	// (inlined: its vtable, then 0x431B80).
}

// gamemd 0x473FC0 CCFileClass::SetFileName(const char*)
char const * CCFileClass::SetFileName(char const * fileName)
{
	Availablility = 0;
	return CDFileClass::SetFileName(fileName);
}

// gamemd 0x473C50 CCFileClass::Exists(bool)
bool CCFileClass::Exists(bool writeShared)
{
	(void)writeShared; // not read
	if (Availablility == 1) {
		return true;
	}
	if (HasHandle()) { // slot 6
		Availablility = 1;
		return true;
	}
	if (MixFileClass::Offset(GetFileName(), nullptr, nullptr, nullptr, nullptr)) { // slot 1
		Availablility = 1;
		return true;
	}
	if (BufferIOFileClass::Exists(false)) {
		Availablility = 1;
		return true;
	}
	Availablility = 2;
	return false;
}

// gamemd 0x473CD0 CCFileClass::HasHandle()
bool CCFileClass::HasHandle() const
{
	if (Buffer.Block != nullptr) {
		return true;
	}
	return BufferIOFileClass::HasHandle();
}

// gamemd 0x473C00 CCFileClass::GetFileSize()
int CCFileClass::GetFileSize()
{
	if (Buffer.Block != nullptr) {
		return Buffer.Size;
	}
	if (!BufferIOFileClass::Exists(false)) {
		int length = 0;
		MixFileClass::Offset(GetFileName(), nullptr, nullptr, nullptr, &length); // slot 1
		return length;
	}
	return BufferIOFileClass::GetFileSize();
}

// gamemd 0x401980 CCFileClass::OpenEx(const char*, FileAccessMode)
bool CCFileClass::OpenEx(char const * fileName, FileAccessMode access)
{
	SetFileName(fileName); // slot 2
	return Open(access);   // slot 7
}

// gamemd 0x473A30 CCFileClass::CCFileClass(Wstring const&) (?)
CCFileClass::CCFileClass(Wstring const & fileName)
	: CDFileClass()
	, Buffer(nullptr, 0)
	, Position(0)
	, Availablility(0)
{
	CDFileClass::SetFileName(fileName.PeekBuffer());
}

// gamemd 0x473A80 CCFileClass::CCFileClass() (?)
CCFileClass::CCFileClass()
	: CDFileClass()
	, Buffer(nullptr, 0)
	, Position(0)
	, Availablility(0)
{
}

// gamemd 0x473AB0 CCFileClass::CDCheck(DWORD, bool, const char*)
void CCFileClass::CDCheck(unsigned, bool, char const *)
{
	if (!SkipCDCheck) {
		// A CD object (vtable 0x7E4C30) on the stack and its ForceAvailable
		// (0x4790E0); the answer is not read.
		CD cd;
		cd.ForceAvailable(Game::RequiredCD); // 0x81C1D0
	}
}

// gamemd 0x473AE0 CCFileClass::WriteBytes(void*, int)
int CCFileClass::WriteBytes(void const * buffer, int count)
{
	if (Buffer.Block != nullptr) {
		CDCheck(13, false, GetFileName()); // slots 16 and 1; EACCES
	}
	return BufferIOFileClass::WriteBytes(buffer, count);
}

// gamemd 0x473B10 CCFileClass::ReadBytes(void*, int)
int CCFileClass::ReadBytes(void * buffer, int count)
{
	bool openedHere = false;
	if (!HasHandle()) { // slot 6
		if (Open(FileAccessMode::Read)) { // slot 7
			openedHere = true;
		}
	}
	if (Buffer.Block == nullptr) {
		count = BufferIOFileClass::ReadBytes(buffer, count);
		if (openedHere) {
			Close(); // slot 13
		}
		return count;
	}
	int const available = Buffer.Size - Position;
	if (available < count) {
		count = available;
	}
	// A negative count (or a position past the block) is copied as a huge
	// length (memmove 0x7CA090): a fault.
	bool copy = count != 0;
	if constexpr (Fixes::Enabled) {
		// FIX CCFileNegativeRead: the executable copies a negative count
		// from the block as a huge length (a fault); this reads nothing.
		copy = count > 0;
	}
	if (copy) {
		std::memmove(buffer, static_cast<char const *>(Buffer.Block) + Position, static_cast<std::size_t>(count));
		Position += count;
	}
	if (openedHere) {
		// Quirk kept: Close forgets the block, so the bytes just read are
		// all a file opened here ever gives; the next read starts over.
		Close();
	}
	return count;
}

// gamemd 0x473BA0 CCFileClass::Seek(int, FileSeekMode)
int CCFileClass::Seek(int offset, FileSeekMode mode)
{
	if (Buffer.Block == nullptr) {
		return BufferIOFileClass::Seek(offset, mode);
	}
	if (mode == FileSeekMode::Set) {
		Position = 0;
	} else if (mode == FileSeekMode::End) {
		Position = Buffer.Size;
	}
	Position += offset;
	if (Position < 0) {
		Position = 0;
	}
	if (Position > Buffer.Size) {
		Position = Buffer.Size;
	}
	return Position;
}

// gamemd 0x473CE0 CCFileClass::Close()
void CCFileClass::Close()
{
	// The original constructs the Buffer again in place (0x43AD00 with a
	// null block and size 0) without destroying the old one; the blocks
	// Open puts here are never the Buffer's own, so nothing is lost.
	new (&Buffer) ::Buffer(nullptr, 0);
	Position = 0;
	BufferIOFileClass::Close();
}

// gamemd 0x473D10 CCFileClass::Open(FileAccessMode)
bool CCFileClass::Open(FileAccessMode access)
{
	Close(); // slot 13
	if ((static_cast<unsigned>(access) & 2) != 0 || BufferIOFileClass::Exists(false)) {
		return CDFileClass::Open(access);
	}
	void * data = nullptr;
	MixFileClass * archive = nullptr;
	int offset = 0;
	int length = 0;
	if (!MixFileClass::Offset(GetFileName(), &data, &archive, &offset, &length)) { // slot 1
		return CDFileClass::Open(access);
	}
	if (data == nullptr && archive != nullptr) {
		// The archive is on disk: its file is opened under this object and
		// narrowed to the member.
		if (!OpenEx(archive->FileName, FileAccessMode::Read)) { // slot 8
			return false;
		}
		// The name the search found the archive under is set again with
		// the search off (it must not be looked for a second time).
		char * const name = Duplicate(GetFileName());
		IsDisabled = true;
		SetFileName(name); // slot 2
		IsDisabled = false;
		RawFileClass::Bias(0, -1);
		RawFileClass::Bias(offset, length);
		Seek(0, FileSeekMode::Set); // slot 10
		std::free(name);
		return true;
	}
	// In memory: the member's bytes are the file. (In place, as in Close.)
	new (&Buffer) ::Buffer(data, length);
	Position = 0;
	return true;
}

// gamemd 0x473E50 CCFileClass::GetFileTime()
unsigned CCFileClass::GetFileTime()
{
	unsigned time = RawFileClass::GetFileTime();
	if (time == 0) {
		MixFileClass * archive = nullptr;
		if (MixFileClass::Offset(GetFileName(), nullptr, &archive, nullptr, nullptr)) { // slot 1
			// A CCFileClass built in place for the archive's name.
			CCFileClass file;
			file.CDFileClass::SetFileName(archive->FileName);
			time = file.GetFileTime(); // slot 14
		}
	}
	return time;
}

// gamemd 0x473F00 CCFileClass::SetFileTime(DWORD)
bool CCFileClass::SetFileTime(unsigned fileTime)
{
	bool done = RawFileClass::SetFileTime(fileTime);
	if (!done) {
		MixFileClass * archive = nullptr;
		if (MixFileClass::Offset(GetFileName(), nullptr, &archive, nullptr, nullptr)) { // slot 1
			CCFileClass file;
			file.CDFileClass::SetFileName(archive->FileName);
			done = file.SetFileTime(fileTime); // slot 15
		}
	}
	return done;
}

// gamemd 0x4C9160 Expand_Dat_Exists() (?)
bool Expand_Dat_Exists()
{
	CCFileClass file("EXPAND.DAT"); // 0x4739F0
	return file.Exists(false);      // 0x473C50; the destructor in line
}
