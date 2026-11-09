#include "file/ramfileclass.h"

#include <cstring>

// gamemd 0x65C250 RAMFileClass::RAMFileClass(void *, int)
RAMFileClass::RAMFileClass(void * buffer, int length)
{
	SkipCDCheck = false;
	Buffer = static_cast<char *>(buffer);
	MaxLength = length;
	Length = length;
	Offset = 0;
	Access = FileAccessMode::Read;
	IsOpen = false;
	IsAllocated = false;
	if (buffer == nullptr && length > 0) {
		Buffer = static_cast<char *>(operator new(static_cast<unsigned>(length)));
		IsAllocated = true;
	}
}

// gamemd 0x65C2A0 RAMFileClass::~RAMFileClass()
// gamemd 0x65C5A0 RAMFileClass::~RAMFileClass() (deleting)
RAMFileClass::~RAMFileClass()
{
	// Close() written out: the destructor stores the flag itself.
	IsOpen = false;
	if (IsAllocated) {
		operator delete(Buffer);
		Buffer = nullptr;
		IsAllocated = false;
	}
}

// gamemd 0x65C550 RAMFileClass::GetFileName() const
char const * RAMFileClass::GetFileName() const
{
	return "UNKNOWN";  // the string at 0x83963C
}

// gamemd 0x65C560 RAMFileClass::SetFileName(char const *)
char const * RAMFileClass::SetFileName(char const * fileName)
{
	(void)fileName;
	return GetFileName();
}

// gamemd 0x65C2E0 RAMFileClass::CreateFile()
bool RAMFileClass::CreateFile()
{
	if (!HasHandle()) {
		Length = 0;
		return true;
	}
	return false;
}

// gamemd 0x65C300 RAMFileClass::DeleteFile()
bool RAMFileClass::DeleteFile()
{
	if (!HasHandle()) {
		Length = 0;
		return true;
	}
	return false;
}

// gamemd 0x65C320 RAMFileClass::Exists(bool)
bool RAMFileClass::Exists(bool writeShared)
{
	(void)writeShared;
	return true;
}

// gamemd 0x65C330 RAMFileClass::HasHandle() const
bool RAMFileClass::HasHandle() const
{
	return IsOpen;
}

// gamemd 0x65C350 RAMFileClass::Open(FileAccessMode)
bool RAMFileClass::Open(FileAccessMode access)
{
	if (Buffer != nullptr && !HasHandle()) {
		Offset = 0;
		Access = access;
		IsOpen = true;
		if (access == FileAccessMode::Write) {
			Length = 0;
		}
		return HasHandle();
	}
	return false;
}

// gamemd 0x65C340 RAMFileClass::OpenEx(char const *, FileAccessMode)
bool RAMFileClass::OpenEx(char const * fileName, FileAccessMode access)
{
	(void)fileName;
	return Open(access);
}

// gamemd 0x65C3A0 RAMFileClass::ReadBytes(void *, int)
int RAMFileClass::ReadBytes(void * buffer, int count)
{
	if (Buffer == nullptr || buffer == nullptr || count == 0) {
		return 0;
	}
	bool opened = false;
	if (!HasHandle()) {
		Open(FileAccessMode::Read);
		opened = true;
	} else if ((static_cast<unsigned>(Access) & 1) == 0) {
		return 0;
	}
	int const left = Length - Offset;
	if (left <= count) {
		count = left;
	}
	// A negative count is a copy of gigabytes in the executable; nothing is
	// copied for one here. The offset still moves by it, as there.
	if (count > 0) {
		std::memmove(buffer, Buffer + Offset, static_cast<unsigned>(count));
	}
	Offset += count;
	if (opened) {
		Close();
	}
	return count;
}

// gamemd 0x65C420 RAMFileClass::Seek(int, FileSeekMode)
int RAMFileClass::Seek(int offset, FileSeekMode mode)
{
	if (Buffer == nullptr || !HasHandle()) {
		return Offset;
	}
	int limit = Length;
	if ((static_cast<unsigned>(Access) & 2) != 0) {
		limit = MaxLength;
	}
	switch (mode) {
	case FileSeekMode::Set:
		Offset = offset;
		break;
	case FileSeekMode::Current:
		Offset += offset;
		break;
	case FileSeekMode::End:
		Offset = offset + limit;
		break;
	default:
		// Any other mode leaves the offset to the clamps below.
		break;
	}
	if (Offset < 0) {
		Offset = 0;
	}
	if (limit < Offset) {
		Offset = limit;
	}
	if (Offset > Length) {
		Length = Offset;
	}
	return Offset;
}

// gamemd 0x65C4A0 RAMFileClass::GetFileSize()
int RAMFileClass::GetFileSize()
{
	return Length;
}

// gamemd 0x65C4B0 RAMFileClass::WriteBytes(void const *, int)
int RAMFileClass::WriteBytes(void const * buffer, int count)
{
	if (Buffer == nullptr || buffer == nullptr || count == 0) {
		return 0;
	}
	bool opened = false;
	if (!HasHandle()) {
		Open(FileAccessMode::Write);
		opened = true;
	} else if ((static_cast<unsigned>(Access) & 2) == 0) {
		return 0;
	}
	if (MaxLength - Offset <= count) {
		count = MaxLength - Offset;
	}
	// A negative count is a copy of gigabytes in the executable; nothing is
	// copied for one here. The offset still moves by it, as there.
	if (count > 0) {
		std::memmove(Buffer + Offset, buffer, static_cast<unsigned>(count));
	}
	Offset += count;
	if (Length < Offset) {
		Length = Offset;
	}
	if (opened) {
		Close();
	}
	return count;
}

// gamemd 0x65C540 RAMFileClass::Close()
void RAMFileClass::Close()
{
	IsOpen = false;
}

// gamemd 0x65C570 RAMFileClass::GetFileTime()
unsigned RAMFileClass::GetFileTime()
{
	return 0;
}

// gamemd 0x65C580 RAMFileClass::SetFileTime(unsigned)
bool RAMFileClass::SetFileTime(unsigned fileTime)
{
	(void)fileTime;
	return true;
}

// gamemd 0x65C590 RAMFileClass::CDCheck(unsigned, bool, char const *)
void RAMFileClass::CDCheck(unsigned errorCode, bool canRetry, char const * fileName)
{
	(void)errorCode; (void)canRetry; (void)fileName;
}
