// VERIFIES 0x431B20 (BufferIOFileClass::BufferIOFileClass), VERIFIES 0x431B80
// (~BufferIOFileClass), VERIFIES 0x431F10 (Exists), VERIFIES 0x431F30
// (HasHandle) and VERIFIES 0x4325A0 (GetFileSize). Expected states worked
// out by hand from the pseudocode.
#include "file/bufferiofileclass.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	{
		BufferIOFileClass file;
		Check("constructor: a closed nameless file for reading", file.FileAccess == FileAccessMode::Read && file.FilePointer == 0
			&& file.FileSize == -1 && file.Handle == -1 && file.FileName == nullptr && !file.FileNameAllocated && !file.SkipCDCheck);
		Check("constructor: no buffer state", !file.BufferAllocated && !file.IsOpen && !file.IsDiskOpen && !file.IsCached
			&& !file.IsChanged && !file.UseBuffer && file.BufferAccess == 0 && file.Buffer == nullptr && file.BufferSize == 0
			&& file.BufferPos == 0 && file.BufferFilePos == 0 && file.BufferChangeBeg == -1 && file.BufferChangeEnd == -1
			&& file.BufferedFileSize == 0 && file.BufferFilePointer == 0 && file.TrueFileStart == 0);
		Check("no handle", !file.HasHandle());
		file.FileName = "/nonexistent-openyr-test-file";
		Check("a missing file does not exist", !file.Exists(false) && !file.Exists(true));
		file.UseBuffer = true;
		Check("a buffered file exists", file.Exists(false));
		Check("buffered but not open: no handle", !file.HasHandle());
		file.IsOpen = true;
		Check("buffered and open: a handle", file.HasHandle());
		file.BufferedFileSize = 1234;
		Check("buffered and open: the buffered size", file.GetFileSize() == 1234);
		file.UseBuffer = false;
		file.Handle = 5;
		Check("an OS handle counts", file.HasHandle());
		file.Handle = -1;
		file.FileName = nullptr;
	}
	// The destructor frees the class's own buffer and forgets the state.
	{
		alignas(BufferIOFileClass) unsigned char storage[sizeof(BufferIOFileClass)];
		BufferIOFileClass * file = new (storage) BufferIOFileClass;
		file->Buffer = ::operator new(64);
		file->BufferAllocated = true;
		file->BufferSize = 64;
		file->IsOpen = true;
		file->IsCached = true;
		file->IsChanged = true;
		file->UseBuffer = true;
		file->~BufferIOFileClass();
		Check("destructor frees and forgets", file->Buffer == nullptr && !file->BufferAllocated && file->BufferSize == 0
			&& !file->IsOpen && !file->IsCached && !file->IsChanged && !file->UseBuffer);
	}
	{
		alignas(BufferIOFileClass) unsigned char storage[sizeof(BufferIOFileClass)];
		BufferIOFileClass * file = new (storage) BufferIOFileClass;
		unsigned char block[8];
		file->Buffer = block;
		file->BufferAllocated = false;
		file->BufferSize = 8;
		file->~BufferIOFileClass();
		Check("destructor only forgets a caller's buffer", file->Buffer == nullptr && file->BufferSize == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
