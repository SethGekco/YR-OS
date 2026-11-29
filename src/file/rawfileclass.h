#pragma once

#include "file/fileclass.h"

// A file in the game directory, read through the operating system (YRpp
// CCFileClass.h, class RawFileClass; the OS calls go through
// platform/file.h). The vtable is the one at 0x7F0904 that the constructor
// stores. A bias window (FilePointer, FileSize) makes a stretch of the file
// look like the whole of it, which the MIX reader uses for files inside an
// archive.
class RawFileClass : public FileClass
{
public:
	// Remembers `fileName` (not copied) and leaves the file closed.
	explicit RawFileClass(char const * fileName);

	// Closes the file and frees a name SetFileName allocated. (The
	// executable's deleting destructor 0x65D3A0 is this body followed by
	// operator delete.)
	~RawFileClass() override;

	char const * GetFileName() const override;
	// Frees the previous name if it was allocated; a null name leaves the
	// file nameless. Resets the bias window; does not close the file.
	char const * SetFileName(char const * fileName) override;
	// Creates (truncates) the file and leaves it closed.
	bool CreateFile() override;
	bool DeleteFile() override;
	// Whether the file can be opened for reading. True at once while it is
	// open. With `writeShared` the test open is Open(Read) and a file that
	// fails to open is reported as existing (quirk kept).
	bool Exists(bool writeShared = false) override;
	// True while a file is open.
	bool HasHandle() const override;
	// Closes any open file, opens the named one for `access` (an unknown
	// mode opens nothing) and seeks to the start of the bias window.
	bool Open(FileAccessMode access) override;
	bool OpenEx(char const * fileName, FileAccessMode access) override;
	// Reads up to `count` bytes (fewer at the end of the bias window),
	// opening and closing the file around the read when it is not open.
	// Retries a failed read after reporting it through CDCheck, except
	// while Unsorted::IsReadingAudioFile is set, which it clears.
	int ReadBytes(void * buffer, int count) override;
	// Moves within the bias window and answers the new position relative to
	// it; without a window, the OS's answer (0 on failure).
	int Seek(int offset, FileSeekMode mode) override;
	// The bias window's length, measured (and cached in FileSize) the first
	// time; opening and closing the file for the measurement if needed.
	int GetFileSize() override;
	// Writes `count` bytes, opening and closing the file around the write
	// when it is not open; extends the bias window when the write passed its
	// end.
	int WriteBytes(void const * buffer, int count) override;
	void Close() override;
	// The last-write time as a DOS date/time, 0 for a closed file.
	unsigned GetFileTime() override;
	bool SetFileTime(unsigned fileTime) override;
	// Nothing: a plain file has no CD to ask for.
	void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) override;

	// Makes the file look like the `length` bytes from `start` (-1: to the
	// end); start 0 removes the window. Seeks to the window's start when the
	// file is open.
	void Bias(int start, int length = -1);

	FileAccessMode FileAccess;  // +0x08
	int FilePointer;            // +0x0C bias start of a window into the file
	int FileSize;               // +0x10 bias length, -1 for the whole file
	int Handle;                 // +0x14 OS handle, -1 when closed
	char const * FileName;      // +0x18
	short FatTime;              // +0x1C YRpp: unknown_short_1C //FatTime?
	short FatDate;              // +0x1E YRpp: unknown_short_1E //FatDate?
	bool FileNameAllocated;     // +0x20

	// (?) The seek (the original source's Raw_Seek): the OS's new
	// position (SetFilePointer from `offset` by `mode`, 0 to 2 passed as
	// they are, as is any other), or 0 after a CDCheck report (slot 16)
	// when the file is not open (slot 6; error 9) or the OS refused (its
	// error). Its own function in the executable (0x65D320, no caller
	// there); the other seeks of the executable have it in line.
	int RawSeek(int offset, FileSeekMode mode);
};
