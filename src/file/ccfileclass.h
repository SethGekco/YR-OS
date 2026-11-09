#pragma once

#include "file/cdfileclass.h"
#include "runtime/buffer.h"

// The game's file: a CDFileClass that may instead be served from a memory
// block (a member of a MIX archive) (YRpp CCFileClass.h, class CCFileClass;
// the vtable at 0x7E16B0), 0x6C bytes. Converted: the constructor,
// SetFileName, Exists, HasHandle, GetFileSize and OpenEx. Pure here, their
// bodies not converted: Open (0x473D10) and ReadBytes (0x473B10), which
// need BufferIOFileClass::Open and ReadBytes; Seek (0x473BA0), WriteBytes
// (0x473AE0) and Close (0x473CE0), which need BufferIOFileClass's; GetFileTime
// (0x473E50) and SetFileTime (0x473F00), which open the archive by name;
// CDCheck (0x473AB0), which needs the prompt at 0x4790E0.
class CCFileClass : public CDFileClass
{
public:
	// A file of that name (CDFileClass::SetFileName, called directly) with
	// no memory block, at position 0, availability unknown.
	explicit CCFileClass(char const * fileName);

	// Availability unknown again, then CDFileClass's SetFileName.
	char const * SetFileName(char const * fileName) override;

	// Whether the file can be had: remembered in Availablility (1 yes, 2
	// no, 0 not asked); yes when open, when a MIX archive holds it
	// (MixFileClass::Offset) or when it exists on disk (the OS test,
	// never write-shared).
	bool Exists(bool writeShared = false) override;

	// Served from a block, or BufferIOFileClass's answer.
	bool HasHandle() const override;

	// The block's size; else, for a file not on disk, the size the archive
	// gives (0 when none holds it); else BufferIOFileClass's.
	int GetFileSize() override;

	// SetFileName (slot 2) then Open (slot 7).
	bool OpenEx(char const * fileName, FileAccessMode access) override;

	bool Open(FileAccessMode access) override = 0;
	int ReadBytes(void * buffer, int count) override = 0;
	int Seek(int offset, FileSeekMode mode) override = 0;
	int WriteBytes(void const * buffer, int count) override = 0;
	void Close() override = 0;
	unsigned GetFileTime() override = 0;
	bool SetFileTime(unsigned fileTime) override = 0;
	void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) override = 0;

	::Buffer Buffer;         // +0x58  the memory block the file is served from
	int Position = 0;        // +0x64  within the block
	int Availablility = 0;   // +0x68  YRpp's spelling: 0 unknown, 1 yes, 2 no
};
