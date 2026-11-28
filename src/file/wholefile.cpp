#include "file/wholefile.h"

#include "file/fileclass.h"
#include "runtime/fixes.h"

#include <new>

// gamemd 0x4A3BB0 WholeFile::Read(FileClass &) (?)
void * WholeFile::Read(FileClass & file)
{
	if (!file.Exists(false)) { // slot 5 (+0x14)
		return nullptr;
	}
	int const size = file.GetFileSize(); // slot 11 (+0x2C)
	// The size is taken unsigned, so a negative one asks for a block that
	// cannot be had (null).
	void * const buffer = ::operator new(static_cast<unsigned>(size), std::nothrow); // 0x7C8E17
	// The block is not checked: a null one is read into (a fault).
	bool read = true;
	if constexpr (Fixes::Enabled) {
		// FIX WholeFileNullBlock: the executable reads the file into a null
		// block when operator new failed (a fault); this reads nothing then.
		read = buffer != nullptr;
	}
	if (read) {
		file.ReadBytes(buffer, size); // slot 9 (+0x24), its answer dropped
	}
	return buffer;
}
