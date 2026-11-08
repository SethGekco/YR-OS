#pragma once

#include "runtime/straw.h"

class FileClass;

// A straw that reads from a FileClass, opening the file for reading on the
// first Get when it is not open and closing it again when the straw dies.
// Names from YRpp's Straws.h; converted from gamemd 0x7BA530 / 0x7BA590
// (vtable at 0x7E4D90). The constructor is inlined everywhere in the
// executable and carries no marker.
class FileStraw : public Straw
{
public:
	explicit FileStraw(FileClass * file = nullptr)
		: File(file)
		, HasOpened(false)
	{
	}

	// Closes the file when this straw opened it, then unchains.
	~FileStraw() override;

	// Up to `length` bytes from the file; 0 without a file, buffer or
	// positive length, or when the file could not be opened.
	int Get(void * buffer, int length) override;

	FileClass * File;  // +0x0C
	bool HasOpened;    // +0x10 this straw opened the file (set before the attempt)
};
