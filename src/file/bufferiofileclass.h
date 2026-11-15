#pragma once

#include "file/rawfileclass.h"

// A RawFileClass with a buffer in front of the operating system's file
// (YRpp CCFileClass.h, class BufferIOFileClass; the vtable at 0x7E3A2C).
// The buffer is switched on by Cache and off by Free; without it every
// slot is RawFileClass's. YRpp names none of the fields; they are named
// here by what the buffer code at 0x431BC0-0x4325C0 does with them, each
// marked (?).
class BufferIOFileClass : public RawFileClass
{
public:
	// A closed, nameless file opened for reading, with no buffer.
	BufferIOFileClass();

	// The same, named `fileName` (this class's SetFileName in line: with no
	// buffer in use it is RawFileClass's).
	explicit BufferIOFileClass(char const * fileName);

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

	// (?) Switches the buffer on: `size` bytes (at least 1,024; 0 means the
	// file's size) in `buffer`, or in a block from operator new when
	// `buffer` is null. A file that exists is read into it (the whole file
	// when it fits, else the first `size` bytes from the current position).
	// False when a buffer is already in use (true if both arguments are 0),
	// when the size comes to 0 or the block cannot be had. Named by
	// behavior. Quirk kept: the block is marked as the class's own even
	// when the caller supplied it, so Free and the destructor hand it to
	// operator delete.
	bool Cache(int size = 0, void * buffer = nullptr);

	// (?) Switches the buffer off: the block is freed when it is marked as
	// the class's own, and the open and cache flags are cleared. The
	// changed part is not written back. Named by behavior.
	void Free();

	// Closes first (as Close does). Without a buffer RawFileClass's Open.
	// With one: a file opened for reading that fits the buffer is not
	// opened on disk at all; writing first truncates the file on disk and
	// then opens it for reading and writing. Always true with a buffer.
	bool Open(FileAccessMode access) override;

	// SetFileName (slot 2) then this class's Open, called directly.
	bool OpenEx(char const * fileName, FileAccessMode access) override;

	// Through the buffer when one is in use: always `count` bytes, whatever
	// the file's size (quirk kept: past the end of the data the buffer's
	// stale contents are copied, and a file smaller than the buffer is read
	// again from its start). Opens and closes the file around the read
	// when it is not open.
	int ReadBytes(void * buffer, int count) override;

	// Moves the buffered position, clamped to the buffered size; a
	// position outside the buffered stretch writes the buffer back and
	// drops the cached data. Answers the new position.
	int Seek(int offset, FileSeekMode mode) override;

	// Into the buffer when one is in use, written back whenever the buffer
	// fills; the buffered size grows with the position. Opens (for
	// writing) and closes the file around the write when it is not open.
	int WriteBytes(void const * buffer, int count) override;

	// Writes the buffer back and closes the file on disk if it was opened.
	void Close() override;

	// With a buffer in use and a name already set: the same name changes
	// nothing; another one first writes the buffer back (Commit) and drops
	// the cached data. Then RawFileClass's SetFileName. Answers the name.
	char const * SetFileName(char const * fileName) override;

	// (?) Writes the changed part of the buffer (BufferChangeBeg ..
	// BufferChangeEnd) to the file: through the open OS file, seeking back
	// to the buffered file position afterwards, or by opening the file (for
	// reading, as the executable does), writing and closing it. True when
	// something was written. Named by behavior.
	bool Commit();

private:
	// (?) The two stretches ReadBytes and WriteBytes share (inlined in both
	// in the executable; no functions of their own there).
	void Fill();
	void Advance(int remaining);

public:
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
