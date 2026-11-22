#include "file/filestraw.h"

#include "file/fileclass.h"

// gamemd 0x7BA590 FileStraw::~FileStraw()
// gamemd 0x477770 FileStraw::~FileStraw() (deleting)
FileStraw::~FileStraw()
{
	if (File != nullptr && HasOpened) {
		File->Close();
		HasOpened = false;
		File = nullptr;
	}
	// Straw::~Straw unchains.
}

// gamemd 0x7BA530 FileStraw::Get(void * buffer, int length)
int FileStraw::Get(void * buffer, int length)
{
	if (File == nullptr || buffer == nullptr || length <= 0) {
		return 0;
	}
	if (!File->HasHandle()) {
		// Quirk: the flag is raised before the open is tried, so a file
		// that fails to open is still "ours" to close.
		HasOpened = true;
		if (!File->Exists(false)) {
			return 0;
		}
		if (!File->Open(FileAccessMode::Read)) {
			return 0;
		}
	}
	return File->ReadBytes(buffer, length);
}
