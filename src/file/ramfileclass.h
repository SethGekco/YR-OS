#pragma once

#include "file/fileclass.h"

// A file that is a block of memory: the save and scenario code hands one to
// the pipes and straws in place of a disk file. The vtable is the one at
// 0x7F0874 that the constructor stores. YRpp names the class
// (CCFileClass.h) without its layout, so the field names are chosen by what
// the methods do (?); the offsets are the executable's.
class RAMFileClass : public FileClass
{
public:
	// Reads and writes the `length` bytes at `buffer`, or, with a null
	// `buffer` and a positive `length`, a block of that size from operator
	// new that the destructor frees. The file starts closed and full
	// (Length is `length`).
	RAMFileClass(void * buffer, int length);

	// Marks the file closed and frees the block when the constructor
	// allocated it.
	~RAMFileClass() override;

	// Slot 1 (+0x04): always "UNKNOWN".
	char const * GetFileName() const override;
	// Slot 2 (+0x08): keeps no name; answers GetFileName().
	char const * SetFileName(char const * fileName) override;
	// Slots 3 and 4 (+0x0C, +0x10): while closed, empties the file (Length
	// 0) and answers true; false while open.
	bool CreateFile() override;
	bool DeleteFile() override;
	// Slot 5 (+0x14): always.
	bool Exists(bool writeShared = false) override;
	// Slot 6 (+0x18): open.
	bool HasHandle() const override;
	// Slot 7 (+0x1C): opens a closed file that has a block at offset 0;
	// opening for Write alone (2) empties it. False without a block or
	// while open.
	bool Open(FileAccessMode access) override;
	// Slot 8 (+0x20): Open(access); the name is not read.
	bool OpenEx(char const * fileName, FileAccessMode access) override;
	// Slot 9 (+0x24): copies up to `count` bytes from the current offset,
	// never past Length, and advances. A closed file is opened for Read
	// for the call and closed again; an open one must have the Read bit.
	int ReadBytes(void * buffer, int count) override;
	// Slot 10 (+0x28): moves the offset, clamped to 0 and to Length (to
	// MaxLength when the file is open with the Write bit); Length grows to
	// the offset. A closed file answers its offset unchanged.
	int Seek(int offset, FileSeekMode mode) override;
	// Slot 11 (+0x2C): Length.
	int GetFileSize() override;
	// Slot 12 (+0x30): copies up to `count` bytes to the current offset,
	// never past MaxLength, advances, and grows Length to the offset. A
	// closed file is opened for Write for the call (which empties it
	// first) and closed again; an open one must have the Write bit.
	int WriteBytes(void const * buffer, int count) override;
	// Slot 13 (+0x34): marks the file closed.
	void Close() override;
	// Slots 14 to 16 (+0x38, +0x3C, +0x40): no time (0), accepted (true),
	// nothing.
	unsigned GetFileTime() override;
	bool SetFileTime(unsigned fileTime) override;
	void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) override;

	char * Buffer;              // +0x08 (?) the block
	int MaxLength;              // +0x0C (?) the block's size
	int Length;                 // +0x10 (?) bytes of it that are the file
	int Offset;                 // +0x14 (?) the read/write position
	FileAccessMode Access;      // +0x18 (?) how it was opened; Read at first
	bool IsOpen;                // +0x1C (?)
	bool IsAllocated;           // +0x1D (?) the constructor allocated Buffer
};
