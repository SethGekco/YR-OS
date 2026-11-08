#pragma once

// A file in the game directory, read through the operating system. Names and
// layout from YRpp's CCFileClass.h; only what the converted methods touch is
// declared. The Win32-calling methods (Open, ReadBytes, WriteBytes, Seek,
// Close, CreateFile) wait for a platform file layer.
enum class FileAccessMode : unsigned
{
	None = 0,
	Read = 1,
	Write = 2,
	ReadWrite = 3,
};

// MERGE: the abstract FileClass base (vtable at +0x00, SkipCDCheck at +0x04)
// is declared here only as far as RawFileClass's constructor fills it.
class FileClass
{
public:
	virtual ~FileClass() = default;

	bool SkipCDCheck;  // +0x04
};

class RawFileClass : public FileClass
{
public:
	// Remembers `fileName` (not copied) and leaves the file closed.
	explicit RawFileClass(char const * fileName);

	// True while a file is open.
	bool HasHandle() const;

	FileAccessMode FileAccess;  // +0x08
	int FilePointer;            // +0x0C bias start of a window into the file
	int FileSize;               // +0x10 bias length, -1 for the whole file
	int Handle;                 // +0x14 OS handle, -1 when closed
	char const * FileName;      // +0x18
	short FatTime;              // +0x1C YRpp: unknown_short_1C //FatTime?
	short FatDate;              // +0x1E YRpp: unknown_short_1E //FatDate?
	bool FileNameAllocated;     // +0x20
};
