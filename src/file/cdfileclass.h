#pragma once

#include "file/bufferiofileclass.h"

// A buffered file that is also looked for along the search paths (the
// CD drives) when it is not found as named (YRpp CCFileClass.h, class
// CDFileClass; the vtable at 0x7E1668), 0x58 bytes. Open (0x47AAB0) and
// OpenEx (0x47AF10) are pure here: both need BufferIOFileClass::Open
// (0x431F70), not converted.
class CDFileClass : public BufferIOFileClass
{
public:
	// (?) One search path: a singly linked list the executable keeps at
	// 0x89E410 (the first node). Named by behavior; YRpp does not declare
	// it.
	struct SearchPath
	{
		SearchPath * Next;  // +0x00
		char const * Path;  // +0x04  with its trailing separator
	};
	static SearchPath * First; // 0x89E410

	// A BufferIOFileClass with the search enabled.
	CDFileClass();

	// Sets the name; when the search is enabled, there are search paths
	// and the file does not exist as named, each path plus the name is
	// tried in turn and the first that exists kept, else the plain name
	// again. Answers the name. The original builds each candidate in a
	// 260-byte local without a bound; here a longer candidate is cut.
	char const * SetFileName(char const * fileName) override;

	bool Open(FileAccessMode access) override = 0;
	bool OpenEx(char const * fileName, FileAccessMode access) override = 0;

	bool IsDisabled = false; // +0x54  the search is off
};
