// The file seek's own function (wave 25a, fork 1 second batch):
// RawFileClass::RawSeek, which the executable has once out of line with no
// caller. Expected values by hand from the disassembly: closed, a CDCheck
// report of error 9 (no retry, the file's name) and 0; open, the OS's new
// position (the mode passed as it is, no clamping to the file's size) or,
// when the OS refuses, a report of its error and 0. The file's own fields
// are not changed. On a 13-byte scratch file in the working directory
// (as tests/file_test.cpp), deleted at the end.
// VERIFIES 0x65D320
#include "file/rawfileclass.h"
#include "platform/file.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A RawFileClass that records what CDCheck was told.
class WatchedFile : public RawFileClass
{
public:
	explicit WatchedFile(char const * name) : RawFileClass(name) {}
	void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) override
	{
		++Reports;
		LastError = errorCode;
		LastRetry = canRetry;
		LastName = fileName;
	}
	int Reports = 0;
	unsigned LastError = 0;
	bool LastRetry = true;
	char const * LastName = nullptr;
};

char const * const ScratchName = "w25a_f1b_rawseek.tmp";

} // namespace

int main()
{
	WatchedFile file(ScratchName);
	file.DeleteFile(); // a leftover from an earlier run, if any
	file.Reports = 0;
	// Closed: error 9 reported, 0.
	Check("closed: 0", file.RawSeek(5, FileSeekMode::Set) == 0);
	Check("closed: reported", file.Reports == 1 && file.LastError == 9 && !file.LastRetry && file.LastName == ScratchName);

	Check("create", file.CreateFile());
	Check("write", file.WriteBytes("Hello, world!", 13) == 13 && !file.HasHandle());
	Check("open", file.Open(FileAccessMode::Read) && file.HasHandle());
	file.Reports = 0;
	int const pointer = file.FilePointer;
	int const size = file.FileSize;
	Check("set", file.RawSeek(5, FileSeekMode::Set) == 5);
	Check("current", file.RawSeek(3, FileSeekMode::Current) == 8);
	Check("end", file.RawSeek(-1, FileSeekMode::End) == 12);
	// Past the end: the OS's answer as it is (Seek would clamp it).
	Check("past the end", file.RawSeek(100, FileSeekMode::Set) == 100);
	Check("no reports", file.Reports == 0);
	Check("the fields kept", file.FilePointer == pointer && file.FileSize == size);
	// Before the start: refused, its error reported, 0.
	Check("before the start: 0", file.RawSeek(-5, FileSeekMode::Set) == 0);
	Check("before the start: reported", file.Reports == 1 && file.LastError != 0 && file.LastError == Platform::File_LastError()
		&& !file.LastRetry && file.LastName == ScratchName);
	// A mode past the three goes to the OS as it is, which refuses it.
	Check("another mode: 0", file.RawSeek(0, static_cast<FileSeekMode>(7)) == 0);
	Check("another mode: reported", file.Reports == 2 && file.LastError != 0);
	// The handle stays where the OS left it (after the 100).
	Check("the handle", file.RawSeek(0, FileSeekMode::Current) == 100);
	file.Close();
	Check("delete", file.DeleteFile() && !file.Exists());
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
