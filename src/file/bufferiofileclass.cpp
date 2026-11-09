#include "file/bufferiofileclass.h"

// gamemd 0x431B20 BufferIOFileClass::BufferIOFileClass()
BufferIOFileClass::BufferIOFileClass()
	: RawFileClass(nullptr)
{
	// The original writes the RawFileClass part itself (no base constructor
	// call): the same values RawFileClass(nullptr) stores, except the access
	// mode, which is Read here.
	FileAccess = FileAccessMode::Read;
	BufferAllocated = false;
	IsOpen = false;
	IsDiskOpen = false;
	IsCached = false;
	IsChanged = false;
	UseBuffer = false;
	BufferAccess = 0;
	Buffer = nullptr;
	BufferSize = 0;
	BufferPos = 0;
	BufferFilePos = 0;
	BufferChangeBeg = -1;
	BufferChangeEnd = -1;
	BufferedFileSize = 0;
	BufferFilePointer = 0;
	TrueFileStart = 0;
}

// gamemd 0x431B80 BufferIOFileClass::~BufferIOFileClass()
BufferIOFileClass::~BufferIOFileClass()
{
	// The vtable is reset to this class's first. A buffer the class made
	// goes back to operator delete; a caller's buffer is only forgotten.
	if (Buffer != nullptr) {
		if (BufferAllocated) {
			::operator delete(Buffer);
			BufferAllocated = false;
		}
		Buffer = nullptr;
	}
	BufferSize = 0;
	IsOpen = false;
	IsCached = false;
	IsChanged = false;
	UseBuffer = false;
	// RawFileClass::~RawFileClass (0x65CA00) follows: the base destructor.
}

// gamemd 0x431F10 BufferIOFileClass::Exists(bool)
bool BufferIOFileClass::Exists(bool)
{
	if (UseBuffer) {
		return true;
	}
	// Quirk: the argument is not passed on; the OS test is always the plain
	// one.
	return RawFileClass::Exists(false);
}

// gamemd 0x431F30 BufferIOFileClass::HasHandle()
bool BufferIOFileClass::HasHandle() const
{
	if (IsOpen && UseBuffer) {
		return true;
	}
	return Handle != -1;
}

// gamemd 0x4325A0 BufferIOFileClass::GetFileSize()
int BufferIOFileClass::GetFileSize()
{
	if (IsOpen && UseBuffer) {
		return BufferedFileSize;
	}
	return RawFileClass::GetFileSize();
}

#include <cstring>

// gamemd 0x431E80 BufferIOFileClass::SetFileName(const char*)
char const * BufferIOFileClass::SetFileName(char const * fileName)
{
	char const * const current = GetFileName(); // slot 1
	if (current != nullptr && UseBuffer) {
		if (std::strcmp(fileName, current) == 0) {
			return GetFileName();
		}
		Commit();
		IsCached = false;
	}
	RawFileClass::SetFileName(fileName);
	return GetFileName();
}

// gamemd 0x431DD0 BufferIOFileClass::Commit() (?)
bool BufferIOFileClass::Commit()
{
	if (!UseBuffer || !IsChanged) {
		return false;
	}
	int const length = BufferChangeEnd - BufferChangeBeg;
	if (IsDiskOpen) {
		RawFileClass::Seek(BufferFilePos + TrueFileStart + BufferChangeBeg, FileSeekMode::Set);
		RawFileClass::WriteBytes(Buffer, length);
		RawFileClass::Seek(BufferFilePointer + TrueFileStart, FileSeekMode::Set);
		IsChanged = false;
		return true;
	}
	// Quirk kept: the file is opened for reading (mode 1) to be written.
	RawFileClass::Open(FileAccessMode::Read);
	RawFileClass::Seek(TrueFileStart + BufferFilePos + BufferChangeBeg, FileSeekMode::Set);
	RawFileClass::WriteBytes(Buffer, length);
	RawFileClass::Close();
	IsChanged = false;
	return true;
}
