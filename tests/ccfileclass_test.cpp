// VERIFIES 0x4739F0 (CCFileClass::CCFileClass), VERIFIES 0x473FC0
// (SetFileName), VERIFIES 0x473C50 (Exists), VERIFIES 0x473CD0 (HasHandle),
// VERIFIES 0x473C00 (GetFileSize), VERIFIES 0x401980 (OpenEx), VERIFIES
// 0x47AA30 (CDFileClass::CDFileClass), VERIFIES 0x47AE10
// (CDFileClass::SetFileName), VERIFIES 0x431E80
// (BufferIOFileClass::SetFileName) and VERIFIES 0x431DD0 (Commit). Expected
// values worked out by hand from the pseudocode; no file of the names used
// exists and no archive is loaded.
#include "file/ccfileclass.h"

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

bool Named(FileClass const & file, char const * name)
{
	return file.GetFileName() != nullptr && std::strcmp(file.GetFileName(), name) == 0;
}

// The slots whose bodies are not converted, answered trivially.
class TestFile : public CCFileClass
{
public:
	using CCFileClass::CCFileClass;
	bool Open(FileAccessMode access) override
	{
		++Opens;
		LastMode = access;
		return false;
	}
	int ReadBytes(void *, int) override { return 0; }
	int Seek(int, FileSeekMode) override { return 0; }
	int WriteBytes(void const *, int) override { return 0; }
	void Close() override {}
	unsigned GetFileTime() override { return 0; }
	bool SetFileTime(unsigned) override { return false; }
	void CDCheck(unsigned, bool, char const *) override {}
	int Opens = 0;
	FileAccessMode LastMode = FileAccessMode::None;
};

} // namespace

int main()
{
	// BufferIOFileClass::SetFileName and Commit.
	{
		BufferIOFileClass file;
		Check("a first name", std::strcmp(file.SetFileName("one.txt"), "one.txt") == 0 && Named(file, "one.txt"));
		file.UseBuffer = true;
		file.IsCached = true;
		file.SetFileName("one.txt");
		Check("the same name changes nothing", Named(file, "one.txt") && file.IsCached);
		file.SetFileName("two.txt");
		Check("another name drops the cache", Named(file, "two.txt") && !file.IsCached);
		Check("nothing changed: nothing written back", !file.Commit());
		file.UseBuffer = false;
		file.IsChanged = true;
		Check("no buffer in use: nothing written back", !file.Commit() && file.IsChanged);
		file.IsChanged = false;
	}

	// CDFileClass.
	{
		CDFileClass::SearchPath path{nullptr, "/no-such-directory-openyr/"};
		TestFile file("nothere.mix");
		Check("the constructor", !file.IsDisabled && Named(file, "nothere.mix") && file.Position == 0 && file.Availablility == 0
			&& file.Buffer.Block == nullptr && file.Buffer.Size == 0);
		CDFileClass::First = &path;
		file.CDFileClass::SetFileName("abc.ini");
		Check("not found along the search path: the plain name", Named(file, "abc.ini"));
		file.IsDisabled = true;
		file.CDFileClass::SetFileName("def.ini");
		Check("search off: the plain name", Named(file, "def.ini"));
		file.IsDisabled = false;
		CDFileClass::First = nullptr;
	}

	// CCFileClass.
	{
		TestFile file("nothere.mix");
		Check("missing everywhere", !file.Exists() && file.Availablility == 2);
		file.Availablility = 1;
		Check("remembered as available", file.Exists());
		file.Availablility = 0;
		Check("no block, not open", !file.HasHandle());
		int block = 0;
		file.Buffer = Buffer(&block, 123);
		Check("a block counts as a handle", file.HasHandle() && file.Exists() && file.Availablility == 1);
		Check("the block's size", file.GetFileSize() == 123);
		file.Buffer = Buffer(nullptr, 0);
		Check("missing: size 0", file.GetFileSize() == 0);
		file.SetFileName("other.mix");
		Check("SetFileName forgets the availability", Named(file, "other.mix") && file.Availablility == 0);
		Check("OpenEx names then opens", !file.OpenEx("third.mix", FileAccessMode::Read) && Named(file, "third.mix")
			&& file.Opens == 1 && file.LastMode == FileAccessMode::Read);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
