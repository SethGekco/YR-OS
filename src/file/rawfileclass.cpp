#include "file/rawfileclass.h"

// gamemd 0x65CA80 RawFileClass::RawFileClass(char const * fileName)
RawFileClass::RawFileClass(char const * fileName)
{
	FileSize = -1;
	Handle = -1;
	SkipCDCheck = false;
	FileAccess = FileAccessMode::None;
	FilePointer = 0;
	FileName = fileName;
	FatTime = 0;
	FatDate = 0;
	FileNameAllocated = false;
}

// gamemd 0x65D420 RawFileClass::HasHandle() const
bool RawFileClass::HasHandle() const
{
	return Handle != -1;
}
