// VERIFIES 0x65CA80 (RawFileClass::RawFileClass), VERIFIES 0x65CA00
// (~RawFileClass), VERIFIES 0x65D420 (HasHandle), VERIFIES 0x401940
// (GetFileName), VERIFIES 0x65CAC0 (SetFileName), VERIFIES 0x65CB30
// (OpenEx), VERIFIES 0x65CB50 (Open), VERIFIES 0x65CBF0 (Exists),
// VERIFIES 0x65CCA0 (Close), VERIFIES 0x65CCE0 (ReadBytes),
// VERIFIES 0x65CDD0 (WriteBytes), VERIFIES 0x65CF00 (Seek),
// VERIFIES 0x65D0D0 (GetFileSize), VERIFIES 0x65D150 (CreateFile),
// VERIFIES 0x65D190 (DeleteFile), VERIFIES 0x65D1F0 (GetFileTime),
// VERIFIES 0x65D240 (SetFileTime), VERIFIES 0x65CA70 (CDCheck),
// VERIFIES 0x65D2B0 (Bias), VERIFIES 0x65C5F0 (FileClass::GetFileTime),
// VERIFIES 0x65C600 (FileClass::SetFileTime) and VERIFIES 0x4A3890
// (FileClass::ReadWholeFile). Expected values read off the pseudocode,
// exercised on a scratch file the test makes in its working directory
// (the build tree) and deletes again; no game file is read.
#include "file/rawfileclass.h"

#include "game/globals.h"

#include <cstdio>
#include <cstring>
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

// A FileClass with none of its pure virtuals doing anything, to reach the
// base class's two time functions.
class NoFile : public FileClass
{
public:
	NoFile() { SkipCDCheck = false; }
	char const * GetFileName() const override { return nullptr; }
	char const * SetFileName(char const *) override { return nullptr; }
	bool CreateFile() override { return false; }
	bool DeleteFile() override { return false; }
	bool Exists(bool) override { return false; }
	bool HasHandle() const override { return false; }
	bool Open(FileAccessMode) override { return false; }
	bool OpenEx(char const *, FileAccessMode) override { return false; }
	int ReadBytes(void *, int) override { return 0; }
	int Seek(int, FileSeekMode) override { return 0; }
	int GetFileSize() override { return 0; }
	int WriteBytes(void const *, int) override { return 0; }
	void Close() override {}
	void CDCheck(unsigned, bool, char const *) override {}
};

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
	bool LastRetry = false;
	char const * LastName = nullptr;
};

char const * const ScratchName = "rawfile_test.tmp";
char const * const SecondName = "rawfile_test2.tmp";

} // namespace

int main()
{
	// The constructor.
	char const * name = "RULESMD.INI";
	{
		RawFileClass file(name);
		Check("name kept, not copied", file.FileName == name && file.GetFileName() == name);
		Check("closed", file.Handle == -1 && !file.HasHandle());
		Check("no bias", file.FilePointer == 0 && file.FileSize == -1);
		Check("no access", file.FileAccess == FileAccessMode::None);
		Check("CD check on", !file.SkipCDCheck);
		Check("time zero", file.FatTime == 0 && file.FatDate == 0);
		Check("name not owned", !file.FileNameAllocated);
		file.Handle = 12;
		Check("has handle", file.HasHandle());
		file.Handle = 0;
		Check("handle 0 counts as open", file.HasHandle());
		file.Handle = -1;  // nothing to close
	}

	// FileClass's own time functions.
	NoFile none;
	Check("FileClass::GetFileTime is 0", none.GetFileTime() == 0);
	Check("FileClass::SetFileTime is false", !none.SetFileTime(0x2B3B5BC0u));

	// A fresh scratch file.
	WatchedFile file(ScratchName);
	file.DeleteFile();  // a leftover from an earlier run, if any
	file.Reports = 0;
	Check("scratch does not exist", !file.Exists() && file.Handle == -1);
	Check("missing file: size 0", file.GetFileSize() == 0 && file.FileSize == 0 && !file.HasHandle());
	file.FileSize = -1;
	Check("missing file: open fails", !file.Open(FileAccessMode::Read) && !file.HasHandle()
	    && file.FileAccess == FileAccessMode::Read);
	Check("missing file: read gives nothing", file.ReadBytes(nullptr, 10) == 0);
	Check("missing file: delete fails without a report", !file.DeleteFile() && file.Reports == 0);

	Check("create", file.CreateFile() && !file.HasHandle());
	Check("exists now", file.Exists() && !file.HasHandle());
	Check("exists, write-shared", file.Exists(true) && !file.HasHandle());
	Check("empty: size 0", file.GetFileSize() == 0 && file.FileSize == 0);
	file.FileSize = -1;

	// Writing with the file closed opens and closes it around the write.
	char const text[] = "Hello, world!";
	Check("write closed file", file.WriteBytes(text, 13) == 13 && !file.HasHandle());
	Check("size measured", file.GetFileSize() == 13 && file.FileSize == 13 && !file.HasHandle());

	// Reading within the measured size.
	char buffer[32] = {};
	Check("open read", file.Open(FileAccessMode::Read) && file.HasHandle() && file.FileAccess == FileAccessMode::Read);
	Check("read 5", file.ReadBytes(buffer, 5) == 5 && std::memcmp(buffer, "Hello", 5) == 0);
	Check("tell", file.Seek(0, FileSeekMode::Current) == 5);
	Check("seek from end", file.Seek(-1, FileSeekMode::End) == 12);
	Check("read stops at the size", file.ReadBytes(buffer, 10) == 1 && buffer[0] == '!');
	Check("read at the end", file.ReadBytes(buffer, 10) == 0);
	Check("seek past the size clamps", file.Seek(100, FileSeekMode::Set) == 13);
	file.Reports = 0;
	Check("seek before the start: reported, answers 0", file.Seek(-5, FileSeekMode::Set) == 0 && file.Reports == 1
	    && !file.LastRetry && file.LastName == ScratchName);
	// Quirk: the OS refused the move, so the file is still at its end; the
	// 0 answered was not where the file was.
	Check("position unchanged by the refused seek", file.Seek(0, FileSeekMode::Current) == 13
	    && file.ReadBytes(buffer, 2) == 0);
	file.Close();
	Check("closed", !file.HasHandle());
	file.Close();
	Check("closing twice is quiet", file.Reports == 1);

	// Without a measured size the OS answers seeks directly.
	file.FileSize = -1;
	file.Reports = 0;
	Check("seek on a closed file without a size: EBADF, 0", file.Seek(3, FileSeekMode::Set) == 0
	    && file.Reports == 1 && file.LastError == 9);
	file.Open(FileAccessMode::Read);
	Check("raw seek", file.Seek(20, FileSeekMode::Set) == 20 && file.Seek(-2, FileSeekMode::Current) == 18
	    && file.Seek(0, FileSeekMode::End) == 13);
	file.Close();

	// The bias window: bytes 7..9 look like the whole file.
	file.Bias(7, 3);
	Check("bias set", file.FilePointer == 7 && file.FileSize == 3);
	Check("read through the window", file.ReadBytes(buffer, 10) == 3 && std::memcmp(buffer, "wor", 3) == 0
	    && !file.HasHandle());
	file.Open(FileAccessMode::Read);
	Check("open seeks to the window", file.Seek(0, FileSeekMode::Current) == 0);
	Check("seek in the window", file.Seek(2, FileSeekMode::Set) == 2);
	Check("seek to the window's end", file.Seek(0, FileSeekMode::End) == 3);
	Check("seek past the window", file.Seek(5, FileSeekMode::Current) == 3);
	Check("seek before the window", file.Seek(-100, FileSeekMode::Current) == 0);
	Check("read the window", file.ReadBytes(buffer, 2) == 2 && std::memcmp(buffer, "wo", 2) == 0);
	Check("size is the window", file.GetFileSize() == 3);
	file.Close();
	file.Bias(0);
	Check("bias cleared", file.FilePointer == 0 && file.FileSize == -1);
	// Quirk: the start is not taken off the measured size, so a window
	// may reach past the file.
	file.Bias(20, 10);
	Check("bias past the end keeps its length", file.FileSize == 10 && file.FilePointer == 20);
	file.Bias(0);
	file.Bias(3, -7);
	Check("window below one byte is empty", file.FileSize == 0 && file.FilePointer == 3);
	file.Bias(0);
	file.Bias(2);
	Check("bias without a length keeps the measured size", file.FilePointer == 2 && file.FileSize == 13);
	file.Bias(0);

	// GetFileSize of a closed file with a start subtracts it twice.
	file.FilePointer = 5;
	Check("closed-file size quirk", file.GetFileSize() == 3 && !file.HasHandle());
	file.FilePointer = 0;
	file.FileSize = -1;

	// The whole file.
	void * whole = file.ReadWholeFile();
	Check("whole file", whole != nullptr && std::memcmp(whole, text, 13) == 0 && file.FileSize == 13);
	::operator delete(whole);

	// Writing past the measured size extends it.
	Check("open read-write", file.Open(FileAccessMode::ReadWrite) && file.HasHandle());
	Check("seek to the end", file.Seek(0, FileSeekMode::End) == 13);
	Check("append", file.WriteBytes("XYZ", 3) == 3);
	Check("size extended", file.FileSize == 16);
	file.Close();
	whole = file.ReadWholeFile();
	Check("whole file again", whole != nullptr && std::memcmp(whole, "Hello, world!XYZ", 16) == 0);
	::operator delete(whole);

	// File times, as DOS date and time: 2001-09-27 11:30:00.
	Check("time of a closed file", file.GetFileTime() == 0 && !file.SetFileTime(0x2B3B5BC0u));
	file.Open(FileAccessMode::Read);
	Check("set time", file.SetFileTime(0x2B3B5BC0u));
	Check("get time", file.GetFileTime() == 0x2B3B5BC0u);
	Check("set an impossible date", !file.SetFileTime(0x2BA15BC0u));
	file.Close();

	// The audio flag is cleared by a read.
	Unsorted::IsReadingAudioFile = true;
	Check("read clears the audio flag", file.ReadBytes(buffer, 1) == 1 && !Unsorted::IsReadingAudioFile);

	// An unknown access mode opens nothing but is recorded.
	Check("unknown mode", !file.Open(static_cast<FileAccessMode>(7)) && !file.HasHandle()
	    && file.FileAccess == static_cast<FileAccessMode>(7));

	// A second file through OpenEx, which copies the name.
	Check("open ex", file.OpenEx(SecondName, FileAccessMode::Write) && file.HasHandle());
	Check("name copied", file.FileNameAllocated && file.FileName != SecondName && std::strcmp(file.FileName, SecondName) == 0);
	Check("bias reset by the new name", file.FilePointer == 0 && file.FileSize == -1);
	file.Close();
	Check("second exists", file.Exists());
	Check("delete second", file.DeleteFile() && !file.Exists());
	Check("set a null name", file.SetFileName(nullptr) == nullptr && file.FileName == nullptr && !file.FileNameAllocated);
	file.Reports = 0;
	Check("nameless: exists is false", !file.Exists() && !file.Exists(true));
	Check("nameless: open reports ENOENT", !file.Open(FileAccessMode::Read) && file.Reports == 1
	    && file.LastError == 2 && file.LastName == nullptr);
	Check("nameless: delete reports ENOENT", !file.DeleteFile() && file.Reports == 2);
	Check("nameless: create fails", !file.CreateFile());

	// The write-shared Exists quirk: a file that cannot be opened exists.
	RawFileClass missing("rawfile_missing.tmp");
	Check("missing: exists false", !missing.Exists(false));
	Check("missing: write-shared exists is true (quirk)", missing.Exists(true) && !missing.HasHandle());

	// The destructor closes the file: the handle number is reused by the
	// next open.
	int reused = -1;
	{
		RawFileClass open(ScratchName);
		open.Open(FileAccessMode::Read);
		reused = open.Handle;
	}
	{
		RawFileClass again(ScratchName);
		again.Open(FileAccessMode::Read);
		Check("destructor closed the handle", again.Handle == reused);
	}

	// Clean up.
	RawFileClass scratch(ScratchName);
	Check("delete scratch", scratch.DeleteFile() && !scratch.Exists());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
