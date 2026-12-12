#include "file/bufferiofileclass.h"
#include "runtime/fixes.h"

#include <cstddef>
#include <cstring>
#include <new>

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

// gamemd 0x431A30 BufferIOFileClass::BufferIOFileClass(char const *)
BufferIOFileClass::BufferIOFileClass(char const * fileName)
	: BufferIOFileClass()
{
	// The fields as the constructor above sets them, then SetFileName
	// (0x431E80) in line: the name already set (slot 1) is compared only
	// while the buffer is in use (+0x29), never at this point, so it is
	// RawFileClass::SetFileName (0x65CAC0); slot 1 is read once more and
	// dropped.
	BufferIOFileClass::SetFileName(fileName);
}

// gamemd 0x431B80 BufferIOFileClass::~BufferIOFileClass()
// gamemd 0x432610 BufferIOFileClass::~BufferIOFileClass() (deleting)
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

namespace {

// The errno values the original hands to CDCheck for the failures it finds
// itself.
unsigned const ErrorIO = 5;         // EIO: the file gave fewer bytes than its size
unsigned const ErrorNoMemory = 12;  // ENOMEM: no block for the buffer
unsigned const ErrorAccess = 13;    // EACCES: reading a file open for writing, or the reverse
unsigned const ErrorInvalid = 22;   // EINVAL: a caller's buffer smaller than 1,024 bytes

} // namespace

// gamemd 0x431BC0 BufferIOFileClass::Cache(int, void *) (?)
// From the disassembly (the pseudocode loses both arguments).
bool BufferIOFileClass::Cache(int size, void * buffer)
{
	if (Buffer != nullptr) {
		// Already buffered: fine only for the argument-less call.
		return size == 0 && buffer == nullptr;
	}
	if (Exists(false)) { // slot 5
		BufferedFileSize = GetFileSize(); // slot 11
	} else {
		BufferedFileSize = 0;
	}
	if (size != 0) {
		if (size < 1024) {
			size = 1024;
			if (buffer != nullptr) {
				// Reported, and the caller's (too small) block is used as
				// if it held 1,024 bytes all the same.
				CDCheck(ErrorInvalid, false, nullptr); // slot 16
			}
		}
		BufferSize = size;
	} else {
		BufferSize = BufferedFileSize;
		if (buffer != nullptr) {
			return false;
		}
	}
	if (BufferSize == 0) {
		return false;
	}
	if (buffer != nullptr) {
		Buffer = buffer;
	} else {
		// The block is not initialized: ReadBytes can copy bytes of it the
		// file never filled.
		Buffer = ::operator new(static_cast<std::size_t>(BufferSize), std::nothrow);
		if constexpr (Fixes::Enabled) {
			// FIX BufferIOZeroBlock: the executable leaves its block
			// uninitialized, so ReadBytes can hand out heap garbage the file
			// never filled (C++ cannot reproduce those bytes); this zeroes
			// it.
			if (Buffer != nullptr) {
				std::memset(Buffer, 0, static_cast<std::size_t>(BufferSize));
			}
		}
	}
	if (Buffer == nullptr) {
		CDCheck(ErrorNoMemory, false, nullptr);
		return false;
	}
	// Quirk kept: set for a caller's block as well.
	BufferAllocated = true;
	IsDiskOpen = false;
	BufferPos = 0;
	BufferFilePos = 0;
	BufferChangeBeg = -1;
	BufferChangeEnd = -1;
	BufferFilePointer = 0;
	TrueFileStart = 0;
	if (BufferedFileSize == 0) {
		UseBuffer = true;
		return true;
	}
	int previous = 0;
	bool openedHere = false;
	int const length = BufferedFileSize > BufferSize ? BufferSize : BufferedFileSize;
	if (HasHandle()) { // slot 6
		previous = Seek(0, FileSeekMode::Current); // slot 10
		if (Handle != -1) {
			TrueFileStart = RawFileClass::Seek(0, FileSeekMode::Current);
		} else {
			TrueFileStart = previous;
		}
		if (BufferedFileSize > BufferSize) {
			BufferFilePos = previous;
			BufferFilePointer = previous;
		} else {
			if (previous != 0) {
				Seek(0, FileSeekMode::Set);
			}
			BufferPos = previous;
			BufferFilePointer = previous;
		}
	} else if (Open(FileAccessMode::Read)) { // slot 7
		TrueFileStart = RawFileClass::Seek(0, FileSeekMode::Current);
		openedHere = true;
	}
	if (ReadBytes(Buffer, length) != length) { // slot 9
		CDCheck(ErrorIO, false, nullptr);
	}
	if (openedHere) {
		Close(); // slot 13
		IsCached = true;
		UseBuffer = true;
		return true;
	}
	Seek(previous, FileSeekMode::Set);
	IsCached = true;
	UseBuffer = true;
	return true;
}

// gamemd 0x431D90 BufferIOFileClass::Free() (?)
void BufferIOFileClass::Free()
{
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
}

// gamemd 0x4325C0 BufferIOFileClass::Close()
void BufferIOFileClass::Close()
{
	if (!UseBuffer) {
		RawFileClass::Close();
		return;
	}
	Commit();
	if (IsDiskOpen) {
		if (TrueFileStart != 0) {
			// The file was open before the buffer came: closed through the
			// vtable with the buffer switched off for the call.
			UseBuffer = false;
			Close(); // slot 13
			UseBuffer = true;
			IsDiskOpen = false;
			IsOpen = false;
			return;
		}
		RawFileClass::Close();
		IsDiskOpen = false;
	}
	IsOpen = false;
}

// gamemd 0x431F70 BufferIOFileClass::Open(FileAccessMode)
bool BufferIOFileClass::Open(FileAccessMode access)
{
	// Close's body, inlined in the original.
	if (!UseBuffer) {
		RawFileClass::Close();
	} else {
		Commit();
		if (IsDiskOpen) {
			if (TrueFileStart != 0) {
				UseBuffer = false;
				Close(); // slot 13
				UseBuffer = true;
				IsDiskOpen = false;
			} else {
				RawFileClass::Close();
				IsDiskOpen = false;
			}
		}
		IsOpen = false;
	}
	if (!UseBuffer) {
		return RawFileClass::Open(access);
	}
	BufferAccess = static_cast<int>(access);
	bool onDisk = true;
	if (access == FileAccessMode::Read) {
		if (BufferedFileSize <= BufferSize) {
			// The whole file is (or will be) in the buffer.
			IsDiskOpen = false;
			onDisk = false;
		}
	} else if (access == FileAccessMode::Write) {
		// Truncated, then reopened for reading and writing.
		RawFileClass::Open(FileAccessMode::Write);
		RawFileClass::Close();
		access = FileAccessMode::ReadWrite;
		TrueFileStart = 0;
	}
	if (onDisk) {
		if (TrueFileStart == 0) {
			RawFileClass::Open(access);
		} else {
			UseBuffer = false;
			Open(access); // slot 7
			UseBuffer = true;
		}
		IsDiskOpen = true;
		if (BufferAccess == static_cast<int>(FileAccessMode::Write)) {
			BufferedFileSize = 0;
		}
	}
	BufferPos = 0;
	BufferFilePos = 0;
	BufferChangeBeg = -1;
	BufferChangeEnd = -1;
	BufferFilePointer = 0;
	IsOpen = true;
	// Quirk kept: true whatever the OS said.
	return true;
}

// gamemd 0x431F50 BufferIOFileClass::OpenEx(const char*, FileAccessMode)
bool BufferIOFileClass::OpenEx(char const * fileName, FileAccessMode access)
{
	SetFileName(fileName); // slot 2
	return BufferIOFileClass::Open(access);
}

// (?) The refill ReadBytes and WriteBytes share, inlined in both in the
// executable: the buffer is loaded from the buffered position (a file
// smaller than the buffer from its start).
void BufferIOFileClass::Fill()
{
	int length = BufferSize;
	if (BufferedFileSize < length) {
		BufferFilePos = 0;
		length = BufferedFileSize;
	} else {
		BufferFilePos = BufferFilePointer;
	}
	if (TrueFileStart == 0) {
		RawFileClass::Seek(BufferFilePos, FileSeekMode::Set);
		RawFileClass::ReadBytes(Buffer, length);
	} else {
		// Through the vtable with the buffer switched off; this path seeks
		// to the buffered position and reads a whole buffer.
		UseBuffer = false;
		Seek(BufferFilePointer, FileSeekMode::Set); // slot 10
		ReadBytes(Buffer, BufferSize);              // slot 9
		Seek(BufferFilePointer, FileSeekMode::Set);
		UseBuffer = true;
	}
	BufferPos = 0;
	BufferChangeBeg = -1;
	BufferChangeEnd = -1;
	IsCached = true;
}

// (?) What both do when the position reaches the buffer's end, inlined in
// both: the buffer is written back and moved on; the next stretch is read
// only when more is wanted and the file has more.
void BufferIOFileClass::Advance(int remaining)
{
	Commit();
	int const position = BufferFilePointer;
	BufferPos = 0;
	BufferFilePos = position;
	BufferChangeBeg = -1;
	BufferChangeEnd = -1;
	if (remaining == 0 || BufferedFileSize <= position) {
		IsCached = false;
	} else if (TrueFileStart == 0) {
		RawFileClass::Seek(position, FileSeekMode::Set);
		RawFileClass::ReadBytes(Buffer, BufferSize);
	} else {
		UseBuffer = false;
		Seek(position, FileSeekMode::Set);
		ReadBytes(Buffer, BufferSize);
		Seek(BufferFilePointer, FileSeekMode::Set);
		UseBuffer = true;
	}
}

// gamemd 0x4322A0 BufferIOFileClass::ReadBytes(void*, int)
int BufferIOFileClass::ReadBytes(void * buffer, int count)
{
	bool openedHere = false;
	if (!HasHandle()) { // slot 6
		if (Open(FileAccessMode::Read)) { // slot 7
			TrueFileStart = RawFileClass::Seek(0, FileSeekMode::Current);
			openedHere = true;
		}
	}
	int total = 0;
	if (!UseBuffer) {
		total = RawFileClass::ReadBytes(buffer, count);
	} else if (BufferAccess == static_cast<int>(FileAccessMode::Write)) {
		CDCheck(ErrorAccess, false, nullptr); // slot 16
	} else {
		// A negative count never ends the loop (the copy of a negative
		// count faults).
		while (count != 0) {
			if constexpr (Fixes::Enabled) {
				// FIX BufferIONegativeRead: the executable's loop runs on a
				// negative count (its copy faults); this reads nothing.
				if (count < 0) {
					break;
				}
			}
			int chunk = BufferSize - BufferPos;
			if (count < chunk) {
				chunk = count;
			}
			if (!IsCached) {
				Fill();
			}
			std::memmove(static_cast<char *>(buffer) + total, static_cast<char const *>(Buffer) + BufferPos, static_cast<std::size_t>(chunk));
			total += chunk;
			count -= chunk;
			BufferPos += chunk;
			BufferFilePointer = BufferPos + BufferFilePos;
			if (BufferPos == BufferSize) {
				Advance(count);
			}
		}
	}
	if (openedHere) {
		Close(); // slot 13
	}
	return total;
}

// gamemd 0x432050 BufferIOFileClass::WriteBytes(void*, int)
int BufferIOFileClass::WriteBytes(void const * buffer, int count)
{
	bool openedHere = false;
	if (!HasHandle()) { // slot 6
		if (!Open(FileAccessMode::Write)) { // slot 7
			return 0;
		}
		TrueFileStart = RawFileClass::Seek(0, FileSeekMode::Current);
		openedHere = true;
	}
	int total = 0;
	if (!UseBuffer) {
		total = RawFileClass::WriteBytes(buffer, count);
	} else if (BufferAccess == static_cast<int>(FileAccessMode::Read)) {
		CDCheck(ErrorAccess, false, nullptr); // slot 16
	} else {
		// A negative count never ends the loop, as in ReadBytes.
		while (count != 0) {
			if constexpr (Fixes::Enabled) {
				// FIX BufferIONegativeWrite: the executable's loop runs on a
				// negative count (its copy faults); this writes nothing.
				if (count < 0) {
					break;
				}
			}
			int chunk = BufferSize - BufferPos;
			if (count < chunk) {
				chunk = count;
			}
			// A write that covers the whole buffer needs no old data.
			if (chunk != BufferSize && !IsCached) {
				Fill();
			}
			std::memmove(static_cast<char *>(Buffer) + BufferPos, static_cast<char const *>(buffer) + total, static_cast<std::size_t>(chunk));
			total += chunk;
			count -= chunk;
			IsChanged = true;
			if (BufferChangeBeg == -1) {
				BufferChangeBeg = BufferPos;
				BufferChangeEnd = BufferPos;
			} else if (BufferPos < BufferChangeBeg) {
				BufferChangeBeg = BufferPos;
			}
			BufferPos += chunk;
			if (BufferChangeEnd < BufferPos) {
				BufferChangeEnd = BufferPos;
			}
			BufferFilePointer = BufferFilePos + BufferPos;
			if (BufferedFileSize < BufferFilePointer) {
				BufferedFileSize = BufferFilePointer;
			}
			if (BufferPos == BufferSize) {
				Advance(count);
			}
		}
	}
	if (openedHere) {
		Close(); // slot 13
	}
	return total;
}

// gamemd 0x4324B0 BufferIOFileClass::Seek(int, FileSeekMode)
int BufferIOFileClass::Seek(int offset, FileSeekMode mode)
{
	if (!UseBuffer) {
		return RawFileClass::Seek(offset, mode);
	}
	bool adjusted = false;
	if (mode == FileSeekMode::Set) {
		BufferFilePointer = 0;
	} else if (mode == FileSeekMode::End) {
		BufferFilePointer = BufferedFileSize;
	}
	// Quirk kept: an offset at or past the OS position the file had when
	// it was buffered is taken as an OS offset, whatever the mode.
	if (TrueFileStart != 0 && TrueFileStart <= offset) {
		offset -= TrueFileStart;
		adjusted = true;
	}
	BufferFilePointer += offset;
	if (BufferFilePointer < 0) {
		BufferFilePointer = 0;
	}
	if (BufferedFileSize < BufferFilePointer) {
		BufferFilePointer = BufferedFileSize;
	}
	if (BufferSize < BufferedFileSize) {
		if (BufferFilePointer < BufferFilePos || BufferSize + BufferFilePos <= BufferFilePointer) {
			Commit();
			if (TrueFileStart == 0) {
				RawFileClass::Seek(BufferFilePointer, FileSeekMode::Set);
			} else {
				UseBuffer = false;
				Seek(BufferFilePointer, FileSeekMode::Set); // slot 10
				UseBuffer = true;
			}
			IsCached = false;
		} else {
			BufferPos = BufferFilePointer - BufferFilePos;
		}
	} else {
		BufferPos = BufferFilePointer;
	}
	if (TrueFileStart != 0 && adjusted) {
		return BufferFilePointer + TrueFileStart;
	}
	return BufferFilePointer;
}
