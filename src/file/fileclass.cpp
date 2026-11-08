#include "file/fileclass.h"

#include <new>

// gamemd 0x65C5F0 FileClass::GetFileTime()
unsigned FileClass::GetFileTime()
{
	return 0;
}

// gamemd 0x65C600 FileClass::SetFileTime(unsigned)
bool FileClass::SetFileTime(unsigned)
{
	return false;
}

// gamemd 0x4A3890 FileClass::ReadWholeFile()
void * FileClass::ReadWholeFile()
{
	void * buffer = nullptr;
	if (Exists(false)) {
		int const size = GetFileSize();
		// The original's operator new returns null when it fails; the size
		// is taken unsigned, so a negative one asks for a block that cannot
		// be had.
		buffer = ::operator new(static_cast<unsigned>(size), std::nothrow);
		if (buffer != nullptr) {
			ReadBytes(buffer, size);
		}
	}
	return buffer;
}
