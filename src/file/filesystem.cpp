#include "file/filesystem.h"

#include "file/ccfileclass.h"
#include "mix/mixfileclass.h"

#include <new>

namespace FileSystem {

ConvertClass * x_PAL = nullptr; // 0x87F6B8
ConvertClass * UNITx_PAL = nullptr; // 0x87F6B4
BytePalette * GRFXTXT_PAL = nullptr; // 0xA8F790

// gamemd 0x4A38D0 FileSystem::LoadWholeFileEx(const char*, bool&)
void * LoadWholeFileEx(char const * name, bool & allocated)
{
	allocated = false;
	void * data = MixFileClass::Retrieve(name, false); // 0x5B40B0
	if (data != nullptr) {
		return data;
	}
	CCFileClass file(name); // 0x4739F0
	if (file.Exists(false)) { // slot 5 (+0x14)
		int const size = file.GetFileSize(); // slot 11 (+0x2C)
		// The game's operator new (0x7C8E17), which answers null when out
		// of memory.
		data = ::operator new(static_cast<std::size_t>(static_cast<unsigned>(size)), std::nothrow);
		if (data != nullptr) {
			file.ReadBytes(data, size); // slot 9 (+0x24)
		}
	}
	allocated = data != nullptr;
	// The file's buffer and the file go with the local (0x43AE50, 0x431B80).
	return data;
}

} // namespace FileSystem
