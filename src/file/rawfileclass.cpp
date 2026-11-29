#include "file/rawfileclass.h"

#include "game/globals.h"
#include "platform/file.h"

#include <cstdlib>
#include <cstring>

namespace {

// The errno values the original hands to CDCheck for the failures it finds
// itself (the OS's codes go through for the others).
unsigned const ErrorNoEntry = 2;    // ENOENT: no file name
unsigned const ErrorBadFile = 9;    // EBADF: seeking a closed file
unsigned const ErrorNoMemory = 12;  // ENOMEM: the name could not be copied

unsigned const InvalidPosition = 0xFFFFFFFFu;

// The C runtime's _strdup (0x7D5408, ledger/library.tsv): a malloc'd copy,
// null when memory is short.
char * Duplicate(char const * text)
{
	std::size_t const size = std::strlen(text) + 1;
	char * copy = static_cast<char *>(std::malloc(size));
	if (copy != nullptr) {
		std::memcpy(copy, text, size);
	}
	return copy;
}

} // namespace

// gamemd 0x65CA80 RawFileClass::RawFileClass(char const * fileName)
RawFileClass::RawFileClass(char const * fileName)
{
	FileSize = -1;
	Handle = -1;
	SkipCDCheck = false;
	FileAccess = FileAccessMode::None;
	FilePointer = 0;
	FileName = fileName;
	FatTime = 0;
	FatDate = 0;
	FileNameAllocated = false;
}

// gamemd 0x65CA00 RawFileClass::~RawFileClass()
// gamemd 0x65D3A0 RawFileClass::~RawFileClass() (deleting)
RawFileClass::~RawFileClass()
{
	// Close, with HasHandle called directly rather than through the vtable
	// (which the original has just set to RawFileClass's).
	if (RawFileClass::HasHandle()) {
		if (!Platform::File_Close(Handle)) {
			CDCheck(Platform::File_LastError(), false, FileName);
		}
		Handle = -1;
	}
	if (FileNameAllocated && FileName != nullptr) {
		std::free(const_cast<char *>(FileName));
		FileName = nullptr;
		FileNameAllocated = false;
	}
}

// gamemd 0x401940 RawFileClass::GetFileName() const
char const * RawFileClass::GetFileName() const
{
	return FileName;
}

// gamemd 0x65CAC0 RawFileClass::SetFileName(char const *)
char const * RawFileClass::SetFileName(char const * fileName)
{
	if (FileName != nullptr && FileNameAllocated) {
		std::free(const_cast<char *>(FileName));
		FileName = nullptr;
		FileNameAllocated = false;
	}
	if (fileName == nullptr) {
		return nullptr;
	}
	FilePointer = 0;
	FileSize = -1;
	FileName = Duplicate(fileName);
	if (FileName == nullptr) {
		CDCheck(ErrorNoMemory, false, fileName);
		return nullptr;
	}
	FileNameAllocated = true;
	return FileName;
}

// gamemd 0x65D150 RawFileClass::CreateFile()
bool RawFileClass::CreateFile()
{
	Close();
	if (Open(FileAccessMode::Write)) {
		if (FileSize != -1) {
			Seek(0, FileSeekMode::Set);
		}
		Close();
		return true;
	}
	return false;
}

// gamemd 0x65D190 RawFileClass::DeleteFile()
bool RawFileClass::DeleteFile()
{
	Close();
	if (FileName == nullptr) {
		CDCheck(ErrorNoEntry, false, nullptr);
		return false;
	}
	if (!Exists(false)) {
		return false;
	}
	if (!Platform::File_Delete(FileName)) {
		CDCheck(Platform::File_LastError(), false, FileName);
		return false;
	}
	return true;
}

// gamemd 0x65CBF0 RawFileClass::Exists(bool)
bool RawFileClass::Exists(bool writeShared)
{
	if (FileName == nullptr) {
		return false;
	}
	if (HasHandle()) {
		return true;
	}
	if (!writeShared) {
		// A read-only, read-shared test open; the handle is parked in
		// Handle while it lives.
		Handle = Platform::File_Open(FileName, Platform::FileOpenMode::Probe);
		if (Handle == -1) {
			return false;
		}
		if (!Platform::File_Close(Handle)) {
			CDCheck(Platform::File_LastError(), false, FileName);
		}
	} else {
		// Quirk: the test open is RawFileClass::Open(Read) (not through the
		// vtable), and when it fails the file is still reported as existing.
		RawFileClass::Open(FileAccessMode::Read);
		if (!HasHandle()) {
			return true;
		}
		if (!Platform::File_Close(Handle)) {
			CDCheck(Platform::File_LastError(), false, FileName);
		}
	}
	Handle = -1;
	return true;
}

// gamemd 0x65D420 RawFileClass::HasHandle() const
bool RawFileClass::HasHandle() const
{
	return Handle != -1;
}

// gamemd 0x65CB50 RawFileClass::Open(FileAccessMode)
bool RawFileClass::Open(FileAccessMode access)
{
	Close();
	if (FileName == nullptr) {
		CDCheck(ErrorNoEntry, false, nullptr);
		return false;
	}
	// The mode is recorded even when it opens nothing.
	FileAccess = access;
	switch (access) {
	case FileAccessMode::Read:
		Handle = Platform::File_Open(FileName, Platform::FileOpenMode::Read);
		break;
	case FileAccessMode::Write:
		Handle = Platform::File_Open(FileName, Platform::FileOpenMode::Write);
		break;
	case FileAccessMode::ReadWrite:
		Handle = Platform::File_Open(FileName, Platform::FileOpenMode::ReadWrite);
		break;
	default:
		// Any other mode skips the open; the handle stays closed.
		break;
	}
	if (FilePointer != 0 || FileSize != -1) {
		Seek(0, FileSeekMode::Set);
	}
	return Handle != -1;
}

// gamemd 0x65CB30 RawFileClass::OpenEx(char const *, FileAccessMode)
bool RawFileClass::OpenEx(char const * fileName, FileAccessMode access)
{
	SetFileName(fileName);
	return Open(access);
}

// gamemd 0x65CCE0 RawFileClass::ReadBytes(void *, int)
int RawFileClass::ReadBytes(void * buffer, int count)
{
	bool openedHere = false;
	if (!HasHandle()) {
		if (!Open(FileAccessMode::Read)) {
			return 0;
		}
		openedHere = true;
	}
	if (FileSize != -1) {
		// Within the bias window: no further than its end.
		int const position = Seek(0, FileSeekMode::Current);
		if (FileSize - position <= count) {
			count = FileSize - position;
		}
	}
	int total = 0;
	if (count > 0) {
		char * cursor = static_cast<char *>(buffer);
		do {
			unsigned got = 0;
			if (!Platform::File_Read(Handle, cursor, static_cast<unsigned>(count), got)) {
				if (Unsorted::IsReadingAudioFile) {
					break;
				}
				// Reported as retryable, then tried again: a CD-aware
				// CDCheck has had the user put the disc back by now. A
				// plain file whose reads keep failing is retried forever,
				// as in the original.
				CDCheck(Platform::File_LastError(), true, FileName);
			} else if (got == 0) {
				break;
			}
			count -= static_cast<int>(got);
			cursor += got;
			total += static_cast<int>(got);
		} while (count > 0);
	}
	Unsorted::IsReadingAudioFile = false;
	if (openedHere) {
		Close();
	}
	return total;
}

// gamemd 0x65CF00 RawFileClass::Seek(int, FileSeekMode)
int RawFileClass::Seek(int offset, FileSeekMode mode)
{
	int const windowSize = FileSize;
	if (windowSize == -1) {
		// No bias window: the OS's answer straight.
		if (!HasHandle()) {
			CDCheck(ErrorBadFile, false, FileName);
			return 0;
		}
		unsigned const position = Platform::File_Seek(Handle, offset, static_cast<int>(mode));
		if (position == InvalidPosition) {
			CDCheck(Platform::File_LastError(), false, FileName);
			return 0;
		}
		return static_cast<int>(position);
	}
	// Within the window: offsets are relative to its start, and a seek
	// from its end becomes one from the file's start.
	if (mode == FileSeekMode::Set) {
		if (windowSize < offset) {
			offset = windowSize;
		}
		offset += FilePointer;
	} else if (mode == FileSeekMode::End) {
		mode = FileSeekMode::Set;
		offset += FilePointer + windowSize;
	}
	int position = RawSeek(offset, mode) - FilePointer;
	if (position < 0) {
		// Before the window: back to its start.
		position = RawSeek(FilePointer, FileSeekMode::Set) - FilePointer;
	}
	if (windowSize < position) {
		// Past the window: to its end.
		position = RawSeek(FilePointer + windowSize, FileSeekMode::Set) - FilePointer;
	}
	return position;
}

// gamemd 0x65D320 RawFileClass::RawSeek(int, FileSeekMode) (?)
// (?) no caller in the executable, which has this body in line in the
// other seeks.
int RawFileClass::RawSeek(int offset, FileSeekMode mode)
{
	if (!HasHandle()) {
		CDCheck(ErrorBadFile, false, FileName);
		return 0;
	}
	unsigned const position = Platform::File_Seek(Handle, offset, static_cast<int>(mode));
	if (position == InvalidPosition) {
		CDCheck(Platform::File_LastError(), false, FileName);
		return 0;
	}
	return static_cast<int>(position);
}

// gamemd 0x65D0D0 RawFileClass::GetFileSize()
int RawFileClass::GetFileSize()
{
	// From the disassembly (the pseudocode drops the return value): the
	// window length, measured when it is still -1.
	if (FileSize == -1) {
		unsigned size = 0;
		if (HasHandle()) {
			size = Platform::File_Size(Handle);
			if (size == InvalidPosition) {
				CDCheck(Platform::File_LastError(), false, FileName);
				FileSize = -1 - FilePointer;
				return FileSize;
			}
		} else if (Open(FileAccessMode::Read)) {
			// Through the vtable, so this very function measures (and
			// stores) it once more with the file open; quirk kept: with a
			// non-zero FilePointer the start is subtracted twice.
			size = static_cast<unsigned>(GetFileSize());
			Close();
		}
		FileSize = static_cast<int>(size) - FilePointer;
	}
	return FileSize;
}

// gamemd 0x65CDD0 RawFileClass::WriteBytes(void const *, int)
int RawFileClass::WriteBytes(void const * buffer, int count)
{
	bool openedHere = false;
	if (!HasHandle()) {
		if (!Open(FileAccessMode::Write)) {
			return 0;
		}
		openedHere = true;
	}
	unsigned written = 0;
	if (!Platform::File_Write(Handle, buffer, static_cast<unsigned>(count), written)) {
		CDCheck(Platform::File_LastError(), false, FileName);
	}
	if (FileSize != -1) {
		// The window grows to the position written to when that lies past
		// its end; the position is asked for twice in the original.
		int position = RawSeek(0, FileSeekMode::Current);
		if (FilePointer + FileSize < position) {
			position = RawSeek(0, FileSeekMode::Current);
			FileSize = position - FilePointer;
		}
	}
	if (openedHere) {
		Close();
	}
	return static_cast<int>(written);
}

// gamemd 0x65CCA0 RawFileClass::Close()
void RawFileClass::Close()
{
	if (HasHandle()) {
		if (!Platform::File_Close(Handle)) {
			CDCheck(Platform::File_LastError(), false, FileName);
		}
		Handle = -1;
	}
}

// gamemd 0x65D1F0 RawFileClass::GetFileTime()
unsigned RawFileClass::GetFileTime()
{
	// GetFileInformationByHandle, then FileTimeToDosDateTime of the
	// last-write time: date in the high word, time in the low.
	return Platform::File_Time(Handle);
}

// gamemd 0x65D240 RawFileClass::SetFileTime(unsigned)
bool RawFileClass::SetFileTime(unsigned fileTime)
{
	if (Handle == -1) {
		return false;
	}
	// The creation time is kept; access and last-write times become the
	// given DOS date/time.
	return Platform::File_SetTime(Handle, fileTime);
}

// gamemd 0x65CA70 RawFileClass::CDCheck(unsigned, bool, char const *)
void RawFileClass::CDCheck(unsigned, bool, char const *)
{
}

// gamemd 0x65D2B0 RawFileClass::Bias(int, int)
void RawFileClass::Bias(int start, int length)
{
	if (start == 0) {
		FilePointer = 0;
		FileSize = -1;
		return;
	}
	// RawFileClass::GetFileSize and ::Seek directly, not through the
	// vtable.
	int size = RawFileClass::GetFileSize();
	FileSize = size;
	FilePointer += start;
	if (length != -1) {
		if (length <= size) {
			size = length;
		}
		FileSize = size;
	}
	// A window below one byte is empty (`& ((FileSize < 1) - 1)`).
	if (FileSize < 1) {
		FileSize = 0;
	}
	if (HasHandle()) {
		RawFileClass::Seek(0, FileSeekMode::Set);
	}
}
