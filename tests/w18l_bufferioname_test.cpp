// BufferIOFileClass's named constructor (wave 18, lower range). Expected
// states by hand from the disassembly: the default constructor's fields,
// then the name copied (RawFileClass::SetFileName, as no buffer is in use
// yet).
// VERIFIES 0x431A30
#include "file/bufferiofileclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Test()
{
	char name[] = "W18L.INI";
	{
		BufferIOFileClass file(name);
		Check("named: a copy of the name", file.GetFileName() != nullptr && file.GetFileName() != name
			&& std::strcmp(file.GetFileName(), "W18L.INI") == 0 && file.FileNameAllocated);
		name[0] = 'X';
		Check("named: the copy is its own", std::strcmp(file.GetFileName(), "W18L.INI") == 0);
		Check("named: closed, for reading", file.FileAccess == FileAccessMode::Read && file.FilePointer == 0
			&& file.FileSize == -1 && file.Handle == -1 && !file.SkipCDCheck);
		Check("named: no buffer state", !file.BufferAllocated && !file.IsOpen && !file.IsDiskOpen && !file.IsCached
			&& !file.IsChanged && !file.UseBuffer && file.BufferAccess == 0 && file.Buffer == nullptr
			&& file.BufferSize == 0 && file.BufferPos == 0 && file.BufferFilePos == 0 && file.BufferChangeBeg == -1
			&& file.BufferChangeEnd == -1 && file.BufferedFileSize == 0 && file.BufferFilePointer == 0
			&& file.TrueFileStart == 0);
	}
	{
		// No name: as the default constructor.
		BufferIOFileClass file(static_cast<char const *>(nullptr));
		Check("null: nameless", file.GetFileName() == nullptr && !file.FileNameAllocated && file.FileSize == -1);
	}
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_bufferioname: all passed\n");
	return 0;
}
