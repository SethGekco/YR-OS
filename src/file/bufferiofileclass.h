#pragma once

#include "file/rawfileclass.h"

// A RawFileClass with a buffer in front of the operating system's file
// (YRpp CCFileClass.h, class BufferIOFileClass; the vtable at 0x7E3A2C).
// Only the constructor, the destructor and the three simple queries are
// converted (MERGE: Cache, Open, ReadBytes, Seek, WriteBytes, Close,
// SetFileName). YRpp names none of the fields; they are named here by what
// the converted functions and the buffer code at 0x431DD0-0x4325C0 do with
// them, each marked (?).
class BufferIOFileClass : public RawFileClass
{
public:
	// A closed, nameless file opened for reading, with no buffer.
	BufferIOFileClass();

	// Frees a buffer the class allocated and forgets the buffer state;
	// RawFileClass closes the file.
	~BufferIOFileClass() override;

	// A buffered file exists; otherwise the OS is asked (never with the
	// write-shared test, whatever the argument).
	bool Exists(bool writeShared = false) override;

	// Open through the buffer, or an OS handle.
	bool HasHandle() const override;

	// The buffered size when open through the buffer, else the OS's.
	int GetFileSize() override;

	bool BufferAllocated = false; // +0x24 (?) the buffer is the class's own block
	bool IsOpen = false;          // +0x25 (?) Open succeeded, Close not yet called
	bool IsDiskOpen = false;      // +0x26 (?) the OS file is open behind the buffer
	bool IsCached = false;        // +0x27 (?) the buffer holds file data
	bool IsChanged = false;       // +0x28 (?) the buffer holds unwritten data
	bool UseBuffer = false;       // +0x29 (?) reads and writes go through the buffer
	int BufferAccess = 0;         // +0x2C (?) the FileAccessMode Open was given
	void * Buffer = nullptr;      // +0x30
	int BufferSize = 0;           // +0x34
	int BufferPos = 0;            // +0x38 (?) position within the buffer
	int BufferFilePos = 0;        // +0x3C (?) file offset the buffer starts at
	int BufferChangeBeg = -1;     // +0x40 (?) first changed byte, -1 for none
	int BufferChangeEnd = -1;     // +0x44 (?) one past the last changed byte
	int BufferedFileSize = 0;     // +0x48 (?) the file's size as the buffer knows it
	int BufferFilePointer = 0;    // +0x4C (?) the file position as the buffer knows it
	int TrueFileStart = 0;        // +0x50 (?) the OS file's offset of position 0
};
