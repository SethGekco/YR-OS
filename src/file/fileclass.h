#pragma once

// The abstract file interface (YRpp's CCFileClass.h, class FileClass): a
// vtable at +0x00 and one flag. Declared only as far as RawFileClass's
// constructor (0x65CA80) fills it; the virtual functions (Open, Read, Seek,
// ...) and ReadWholeFile (0x4A3890) are later conversions (MERGE: FileClass
// vtable).
class FileClass
{
public:
	virtual ~FileClass() = default;

	bool SkipCDCheck;  // +0x04
};
