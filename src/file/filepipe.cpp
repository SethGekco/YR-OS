#include "file/filepipe.h"

#include "file/fileclass.h"

// gamemd 0x7BA420 FilePipe::~FilePipe()
// gamemd 0x477790 FilePipe::~FilePipe() (deleting)
FilePipe::~FilePipe()
{
	if (File != nullptr && HasOpened) {
		HasOpened = false;
		File->Close();
		File = nullptr;
	}
	// Pipe::~Pipe unchains.
}

// gamemd 0x7BA450 FilePipe::End()
int FilePipe::End()
{
	int const result = Flush();  // through the vtable
	if (File != nullptr && HasOpened) {
		HasOpened = false;
		File->Close();
	}
	return result;
}

// gamemd 0x7BA480 FilePipe::Put(void const * source, int length)
int FilePipe::Put(void const * source, int length)
{
	if (File == nullptr || source == nullptr || length <= 0) {
		return 0;
	}
	if (!File->HasHandle()) {
		HasOpened = true;
		// Whether the open succeeded is not looked at; WriteBytes copes.
		File->Open(FileAccessMode::Write);
	}
	return File->WriteBytes(source, length);
}
