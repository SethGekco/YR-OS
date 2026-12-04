#pragma once

#include "file/cdfileclass.h"
#include "runtime/buffer.h"

// The game's file: a CDFileClass that may instead be served from a memory
// block (a member of a MIX archive held in memory) or from a stretch of an
// archive's file (YRpp CCFileClass.h, class CCFileClass; the vtable at
// 0x7E16B0), 0x6C bytes. CDCheck's CD prompt is the CD check
// (cddrive/cd.h; since wave 22a, the platform shim platform/cd.h before).
class CCFileClass : public CDFileClass
{
public:
	// A file of that name (CDFileClass::SetFileName, called directly) with
	// no memory block, at position 0, availability unknown.
	explicit CCFileClass(char const * fileName);

	// (?) The same from a Wstring, and with no name at all.
	explicit CCFileClass(Wstring const & fileName);
	CCFileClass();

	// Position cleared, the memory block's Buffer destroyed (its own block
	// freed), then CDFileClass's destructor; Availablility is not touched.
	~CCFileClass() override;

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

	// Closes first (slot 13). A file wanted for writing, or one that exists
	// on disk, is CDFileClass's to open. Else the archives are asked
	// (MixFileClass::Offset): a member held in memory becomes the block the
	// file is served from; a member of an archive on disk opens the
	// archive's file (OpenEx, slot 8) and narrows it to the member's
	// stretch with RawFileClass::Bias. A file no archive has is
	// CDFileClass's to open (and fail on).
	bool Open(FileAccessMode access) override;

	// From the block when there is one (never past its end), else
	// BufferIOFileClass's. Opens and closes around the read when the file
	// is not open.
	int ReadBytes(void * buffer, int count) override;

	// Within the block when there is one (clamped to it), else
	// BufferIOFileClass's. Answers the new position.
	int Seek(int offset, FileSeekMode mode) override;

	// Reports a write to a block-served file through CDCheck and then
	// writes through BufferIOFileClass all the same (quirk kept).
	int WriteBytes(void const * buffer, int count) override;

	// Forgets the block and the position, then BufferIOFileClass's Close.
	void Close() override;

	// RawFileClass's answer; when that is 0 (as for any closed file) and an
	// archive holds the file, the answer of a CCFileClass made for the
	// archive's file name.
	unsigned GetFileTime() override;
	bool SetFileTime(unsigned fileTime) override;

	// Asks for the game's CD (Game::RequiredCD) unless SkipCDCheck is set;
	// the arguments are not read.
	void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) override;

	::Buffer Buffer;         // +0x58  the memory block the file is served from
	int Position = 0;        // +0x64  within the block
	int Availablility = 0;   // +0x68  YRpp's spelling: 0 unknown, 1 yes, 2 no
};

// (?) Whether the expansion's EXPAND.DAT (0x822210) exists: a CCFileClass
// of that name asked Exists(false) (Availablility, a handle, a MIX file,
// then the disk), then destroyed. Nothing calls it (0x4C9160, among the
// AbstractClass and FacingClass code). Named by behavior.
bool Expand_Dat_Exists();
