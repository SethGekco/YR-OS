#pragma once

// How a file is opened (YRpp CCFileClass.h).
enum class FileAccessMode : unsigned
{
	None = 0,
	Read = 1,
	Write = 2,
	ReadWrite = 3,
};

// Where a seek counts from; the values are the C library's and Win32's.
enum class FileSeekMode : unsigned
{
	Set = 0,     // SEEK_SET / FILE_BEGIN
	Current = 1, // SEEK_CUR / FILE_CURRENT
	End = 2,     // SEEK_END / FILE_END
};

// The abstract file interface (YRpp CCFileClass.h, class FileClass): the
// vtable at +0x00 and one flag. The slots are the executable's, read off
// the vtable at 0x7F08BC that RawFileClass's destructor restores: every
// slot but the destructor, GetFileTime and SetFileTime holds the pure-call
// stub there.
class FileClass
{
public:
	// Slot 0 (+0x00): restores the vtable (0x7F08BC) and, on flag 1, frees
	// the object.
	// gamemd 0x65C610 FileClass::~FileClass() (deleting)
	virtual ~FileClass() = default;

	virtual char const * GetFileName() const = 0;                               // +0x04
	// Takes a copy of the name; null drops the current name and answers null.
	virtual char const * SetFileName(char const * fileName) = 0;                // +0x08
	virtual bool CreateFile() = 0;                                              // +0x0C
	virtual bool DeleteFile() = 0;                                              // +0x10
	virtual bool Exists(bool writeShared = false) = 0;                          // +0x14
	virtual bool HasHandle() const = 0;                                         // +0x18
	virtual bool Open(FileAccessMode access) = 0;                               // +0x1C
	virtual bool OpenEx(char const * fileName, FileAccessMode access) = 0;      // +0x20
	// Bytes read / written.
	virtual int ReadBytes(void * buffer, int count) = 0;                        // +0x24
	// The new position relative to the bias window.
	virtual int Seek(int offset, FileSeekMode mode) = 0;                        // +0x28
	virtual int GetFileSize() = 0;                                              // +0x2C
	virtual int WriteBytes(void const * buffer, int count) = 0;                 // +0x30
	virtual void Close() = 0;                                                   // +0x34
	// The last-write time as a DOS date (high word) and time (low word);
	// FileClass itself knows no time.
	virtual unsigned GetFileTime();                                             // +0x38
	virtual bool SetFileTime(unsigned fileTime);                                // +0x3C
	// Called with the OS error (or an errno value the class chose), whether
	// the operation may be retried, and the file's name; the CD-aware
	// classes prompt the user, the plain ones do nothing.
	virtual void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) = 0; // +0x40

	// The whole file in a block from operator new (null when the file does
	// not exist or the block could not be had); the caller frees it.
	void * ReadWholeFile();

	bool SkipCDCheck;  // +0x04
};
