// VERIFIES 0x431BC0 (BufferIOFileClass::Cache), VERIFIES 0x431D90 (Free),
// VERIFIES 0x431F50 (OpenEx), VERIFIES 0x431F70 (Open), VERIFIES 0x432050
// (WriteBytes), VERIFIES 0x4322A0 (ReadBytes), VERIFIES 0x4324B0 (Seek),
// VERIFIES 0x4325C0 (Close), VERIFIES 0x47A9D0 and VERIFIES 0x47AA00
// (CDFileClass's two naming constructors), VERIFIES 0x47AAB0
// (CDFileClass::Open), VERIFIES 0x47AF10 (OpenEx), VERIFIES 0x47AD50
// (AddSearchPath), VERIFIES 0x47ADC0 (ClearSearchPaths), VERIFIES 0x47ADA0
// (SetDrive), VERIFIES 0x473A30 and VERIFIES 0x473A80 (CCFileClass's two
// constructors), VERIFIES 0x473D10 (CCFileClass::Open), VERIFIES 0x473B10
// (ReadBytes), VERIFIES 0x473BA0 (Seek), VERIFIES 0x473AE0 (WriteBytes),
// VERIFIES 0x473CE0 (Close), VERIFIES 0x473E50 (GetFileTime),
// VERIFIES 0x473F00 (SetFileTime) and VERIFIES 0x473AB0 (CDCheck, seen through the
// drive search: the label asked). Expected values worked out by hand from the
// pseudocode (the disassembly for Cache), exercised on scratch files the
// test makes in its working directory (the build tree) and deletes again;
// no game file is read.
#include "file/ccfileclass.h"

#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "file/cdfileclass.h"
#include "platform/cd.h"
#include "runtime/crc.h"
#include "runtime/wstring.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

int failures = 0;

// The CD check's drive search sees no drive: every label asked fails
// (ERROR_PATH_NOT_FOUND), the first root asked kept.
int LabelsAsked = 0;
std::string FirstRoot;
bool CountLabel(char const * root, char *, unsigned, unsigned * lastError)
{
	if (LabelsAsked++ == 0) {
		FirstRoot = root;
	}
	*lastError = 3;
	return false;
}
std::string DriveRoot(int drive)
{
	return std::string(1, static_cast<char>('A' + drive)) + ":\\";
}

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

// The scratch files' contents: byte i of every one of them.
unsigned char Pattern(int i)
{
	return static_cast<unsigned char>((i * 7 + 3) & 0xFF);
}

// `count` bytes at `data` are the pattern from file position `from`.
bool IsPattern(void const * data, int from, int count)
{
	unsigned char const * bytes = static_cast<unsigned char const *>(data);
	for (int i = 0; i < count; ++i) {
		if (bytes[i] != Pattern(from + i)) {
			return false;
		}
	}
	return true;
}

int Id(char const * upperName)
{
	CRCEngine crc;
	return static_cast<int>(crc(upperName, static_cast<int>(std::strlen(upperName))));
}

// A class that records what CDCheck was told.
template <typename Base>
class Watched : public Base
{
public:
	using Base::Base;
	void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) override
	{
		if (Reports == 0) {
			FirstError = errorCode;
			FirstName = fileName;
		}
		++Reports;
		LastError = errorCode;
		LastRetry = canRetry;
	}
	int Reports = 0;
	unsigned FirstError = 0;
	unsigned LastError = 0;
	bool LastRetry = true;
	char const * FirstName = nullptr;
};

char const * const SmallName = "filewave5b_small.tmp";  // 100 bytes
char const * const BigName = "filewave5b_big.tmp";      // 3,000 bytes
char const * const OutName = "filewave5b_out.tmp";      // written by the test
char const * const LooseName = "5b_small.tmp";          // SmallName without its first 8 letters

void MakeFile(char const * name, int size)
{
	unsigned char bytes[3000];
	for (int i = 0; i < size; ++i) {
		bytes[i] = Pattern(i);
	}
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, size);
	file.Close();
}

void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

// The CD check's dialog shows the cursor and pumps the input through the
// mouse and the input manager unchecked (null ones fault in the
// executable): a quiet mouse is lent.
struct QuietMouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	int GetRefCount() const override { return 0; }
	void ShowCursor() override {}
	void HideCursor() override {}
};

} // namespace

int main()
{
	MakeFile(SmallName, 100);
	MakeFile(BigName, 3000);
	RemoveFile(OutName);
	RemoveFile(LooseName);
	unsigned char got[3000];

	// Cache's refusals, and Free.
	{
		Watched<BufferIOFileClass> file;
		file.SetFileName("filewave5b_nothere.tmp");
		Check("a missing file and no size: nothing to buffer", !file.Cache(0, nullptr) && file.Buffer == nullptr && !file.UseBuffer);
		file.SetFileName(SmallName);
		void * block = ::operator new(1024);
		Check("the file's size cannot be put in a caller's block", !file.Cache(0, block) && file.Buffer == nullptr
			&& file.BufferSize == 100 && file.BufferedFileSize == 100);
		// A caller's block below 1,024 bytes is reported (errno 22) and
		// used as 1,024 bytes all the same; it is marked as the class's.
		Check("a small size is raised and reported", file.Cache(100, block) && file.Reports == 1 && file.FirstError == 22
			&& !file.LastRetry && file.FirstName == nullptr && file.Buffer == block && file.BufferSize == 1024);
		Check("the caller's block counts as the class's own", file.BufferAllocated);
		Check("the whole file was read into it", file.IsCached && file.UseBuffer && IsPattern(block, 0, 100)
			&& file.BufferedFileSize == 100 && file.TrueFileStart == 0 && file.Handle == -1);
		Check("buffered already: only the empty call is fine", file.Cache(0, nullptr) && !file.Cache(2048, nullptr)
			&& file.BufferSize == 1024);
		Check("a buffered file exists and is not open", file.Exists() && !file.HasHandle());
		file.IsOpen = true;
		file.IsChanged = true;
		file.Free(); // hands the block to operator delete
		Check("Free forgets everything", file.Buffer == nullptr && !file.BufferAllocated && file.BufferSize == 0 && !file.IsOpen
			&& !file.IsCached && !file.IsChanged && !file.UseBuffer);
		file.Free();
		Check("Free twice", file.Buffer == nullptr);
	}

	// A file that fits its buffer is never opened on disk.
	{
		BufferIOFileClass file;
		file.SetFileName(SmallName);
		Check("no buffer: OpenEx opens the OS file", file.OpenEx(SmallName, FileAccessMode::Read) && file.Handle != -1
			&& !file.IsOpen && Named(file, SmallName));
		file.Close();
		Check("no buffer: Close closes it", file.Handle == -1);
		Check("cache the whole file", file.Cache(0, nullptr) && file.BufferSize == 100 && file.BufferAllocated
			&& file.IsCached && file.UseBuffer && file.Handle == -1 && IsPattern(file.Buffer, 0, 100));
		Check("open for reading: buffer only", file.Open(FileAccessMode::Read) && file.IsOpen && !file.IsDiskOpen
			&& file.Handle == -1 && file.HasHandle() && file.BufferAccess == 1 && file.GetFileSize() == 100);
		Check("read 10", file.ReadBytes(got, 10) == 10 && IsPattern(got, 0, 10) && file.BufferPos == 10 && file.BufferFilePointer == 10);
		Check("seek from the start", file.Seek(50, FileSeekMode::Set) == 50 && file.BufferPos == 50);
		Check("seek from here", file.Seek(-10, FileSeekMode::Current) == 40 && file.BufferPos == 40);
		Check("read after the seek", file.ReadBytes(got, 20) == 20 && IsPattern(got, 40, 20));
		Check("seek from the end", file.Seek(-5, FileSeekMode::End) == 95);
		Check("seeks are clamped", file.Seek(1000, FileSeekMode::Set) == 100 && file.Seek(-1000, FileSeekMode::Current) == 0);
		// Writing to a file opened for reading is reported, not done.
		Watched<BufferIOFileClass> readOnly;
		readOnly.SetFileName(SmallName);
		readOnly.Cache(0, nullptr);
		readOnly.Open(FileAccessMode::Read);
		Check("write to a read-only buffer: errno 13", readOnly.WriteBytes("x", 1) == 0 && readOnly.Reports == 1
			&& readOnly.FirstError == 13 && !readOnly.IsChanged);
		readOnly.Close();
		file.Close();
		Check("closed", !file.IsOpen && !file.HasHandle() && file.UseBuffer);
	}

	// A file larger than its buffer.
	{
		BufferIOFileClass file;
		file.SetFileName(BigName);
		Check("cache the first 1,024 bytes", file.Cache(1024, nullptr) && file.BufferSize == 1024 && file.BufferedFileSize == 3000
			&& IsPattern(file.Buffer, 0, 1024) && file.Handle == -1);
		Check("open for reading: on disk too", file.Open(FileAccessMode::Read) && file.IsOpen && file.IsDiskOpen && file.Handle != -1);
		// 1,024 from the buffer, then the buffer moves on and gives 976.
		Check("read across the buffer's end", file.ReadBytes(got, 2000) == 2000 && IsPattern(got, 0, 2000)
			&& file.BufferFilePos == 1024 && file.BufferPos == 976 && file.BufferFilePointer == 2000);
		// Outside the buffered stretch: the cache is dropped; the position
		// in the buffer is left as it was until the next read.
		Check("seek outside the buffer", file.Seek(2990, FileSeekMode::Set) == 2990 && !file.IsCached && file.BufferPos == 976);
		Check("the read refills", file.ReadBytes(got, 10) == 10 && IsPattern(got, 2990, 10) && file.IsCached
			&& file.BufferFilePos == 2990 && file.BufferPos == 10 && file.BufferFilePointer == 3000);
		// Quirk: past the end of the file the buffer's stale bytes are
		// handed out (here what the refill left of the stretch from 1,024).
		Check("past the end: stale bytes, full count", file.ReadBytes(got, 4) == 4 && IsPattern(got, 1034, 4)
			&& file.BufferFilePointer == 3004);
		Check("seek inside the buffer keeps the cache", file.Seek(2992, FileSeekMode::Set) == 2992 && file.IsCached && file.BufferPos == 2);
		file.Close();
		Check("closed on disk", !file.IsOpen && !file.IsDiskOpen && file.Handle == -1);
	}

	// Writing through the buffer.
	{
		unsigned char source[1500];
		for (int i = 0; i < 1500; ++i) {
			source[i] = Pattern(i + 11);
		}
		Watched<BufferIOFileClass> file;
		file.SetFileName(OutName);
		Check("a size for a file not there yet", file.Cache(1024, nullptr) && file.UseBuffer && !file.IsCached && file.BufferedFileSize == 0);
		Check("open for writing: truncated, then read-write", file.Open(FileAccessMode::Write) && file.IsDiskOpen && file.Handle != -1
			&& file.BufferAccess == 2 && file.FileAccess == FileAccessMode::ReadWrite);
		Check("reading a write-only buffer: errno 13", file.ReadBytes(got, 4) == 0 && file.Reports == 1 && file.FirstError == 13);
		// The first 1,024 fill the buffer and are written out; 476 stay.
		Check("write across the buffer's end", file.WriteBytes(source, 1500) == 1500 && file.BufferFilePos == 1024 && file.BufferPos == 476
			&& file.BufferChangeBeg == 0 && file.BufferChangeEnd == 476 && file.IsChanged && file.BufferedFileSize == 1500
			&& file.GetFileSize() == 1500);
		{
			RawFileClass disk(OutName);
#ifdef _WIN32
			// Write opens the file for itself alone (CreateFileA, share 0),
			// as in the game: a second open is refused meanwhile.
			Check("only the full buffer is on disk yet: held, a second open refused", !disk.Open(FileAccessMode::Read));
#else
			Check("only the full buffer is on disk yet", disk.GetFileSize() == 1024);
#endif
		}
		file.Close();
		Check("Close writes the rest", !file.IsChanged && file.Handle == -1 && !file.IsOpen);
		{
			RawFileClass disk(OutName);
			Check("all of it on disk", disk.GetFileSize() == 1500 && disk.ReadBytes(got, 1500) == 1500 && std::memcmp(got, source, 1500) == 0);
		}

		// Changing three bytes in place.
		Check("open for both", file.Open(FileAccessMode::ReadWrite) && file.IsDiskOpen && file.BufferAccess == 3);
		Check("seek outside the buffer", file.Seek(1200, FileSeekMode::Set) == 1200 && !file.IsCached);
		Check("a short write loads the stretch first", file.WriteBytes("XYZ", 3) == 3 && file.IsCached && file.BufferFilePos == 1200
			&& file.BufferChangeBeg == 0 && file.BufferChangeEnd == 3 && file.BufferedFileSize == 1500);
		Check("read what follows", file.ReadBytes(got, 5) == 5 && std::memcmp(got, source + 1203, 5) == 0 && file.BufferFilePointer == 1208);
		file.Close();
		{
			RawFileClass disk(OutName);
			std::memcpy(source + 1200, "XYZ", 3);
			Check("three bytes changed on disk", disk.GetFileSize() == 1500 && disk.ReadBytes(got, 1500) == 1500
				&& std::memcmp(got, source, 1500) == 0);
		}
	}

	// Buffering a file that is already open: the position it had becomes
	// TrueFileStart, and the OS file is used through the vtable with the
	// buffer switched off.
	{
		BufferIOFileClass file;
		file.SetFileName(SmallName);
		file.Open(FileAccessMode::Read);
		file.Seek(40, FileSeekMode::Set);
		Check("cache an open file", file.Cache(0, nullptr) && file.TrueFileStart == 40 && file.BufferPos == 40
			&& file.BufferFilePointer == 40 && IsPattern(file.Buffer, 0, 100) && !file.IsOpen && file.HasHandle());
		Check("read from the position it had", file.ReadBytes(got, 10) == 10 && IsPattern(got, 40, 10) && file.BufferPos == 50);
		// Quirk: an offset at or past TrueFileStart has it taken off and
		// added back to the answer.
		Check("seek at or past the start position", file.Seek(60, FileSeekMode::Set) == 60 && file.BufferPos == 20);
		Check("seek before it", file.Seek(10, FileSeekMode::Set) == 10 && file.BufferPos == 10);
		Check("open again, through the vtable", file.Open(FileAccessMode::ReadWrite) && file.IsDiskOpen && file.IsOpen
			&& file.UseBuffer && file.Handle != -1 && file.FileAccess == FileAccessMode::ReadWrite);
		file.Close();
		Check("closed through the vtable", !file.IsDiskOpen && !file.IsOpen && file.UseBuffer && file.Handle == -1);
	}

	// CDFileClass.
	{
		CDFileClass named(SmallName);
		Check("the naming constructor", !named.IsDisabled && Named(named, SmallName) && named.Buffer == nullptr);
		Wstring text(BigName);
		CDFileClass fromString(text);
		Check("the Wstring constructor", !fromString.IsDisabled && Named(fromString, BigName));
		Check("Open is BufferIOFileClass's", named.Open(FileAccessMode::Read) && named.Handle != -1);
		named.Close();

		CDFileClass::AddSearchPath("nosuch5b_");
		CDFileClass::AddSearchPath("filewave");
		CDFileClass::SearchPath const * first = CDFileClass::First;
		Check("two search paths, in order", first != nullptr && std::strcmp(first->Path, "nosuch5b_") == 0 && first->Next != nullptr
			&& std::strcmp(first->Next->Path, "filewave") == 0 && first->Next->Next == nullptr);

		Watched<CDFileClass> file;
		Check("OpenEx searches when reading", file.OpenEx(LooseName, FileAccessMode::Read) && Named(file, SmallName) && file.Handle != -1);
		Check("OpenEx closes first and does not search when writing", file.OpenEx(LooseName, FileAccessMode::Write)
			&& Named(file, LooseName) && file.Handle != -1);
		file.Close();
		file.DeleteFile();
		file.IsDisabled = true;
		Check("OpenEx with the search off", !file.OpenEx(LooseName, FileAccessMode::Read) && Named(file, LooseName) && file.Handle == -1);
		file.IsDisabled = false;
		CDFileClass::ClearSearchPaths();
		Check("the search list is empty", CDFileClass::First == nullptr);
		CDFileClass::ClearSearchPaths();
		// A null name is reported (errno 2) and then used: RawFileClass's
		// Open reports the nameless file once more.
		file.Reports = 0;
		Check("OpenEx without a name", !file.OpenEx(nullptr, FileAccessMode::Read) && file.Reports == 2 && file.FirstError == 2
			&& file.GetFileName() == nullptr);

		CDFileClass::SetDrive(3);
		CDFileClass::SetDrive(5);
		Check("the drive and the one before", CDFileClass::CurrentDrive == 5 && CDFileClass::LastDrive == 3);
		CDFileClass::SetDrive(0);
		CDFileClass::SetDrive(0);
	}

	// CCFileClass: a file on disk, no archive.
	{
		CCFileClass none;
		Check("the default constructor", none.GetFileName() == nullptr && none.Buffer.Block == nullptr && none.Buffer.Size == 0
			&& none.Position == 0 && none.Availablility == 0 && !none.IsDisabled);
		Wstring text(SmallName);
		CCFileClass file(text);
		Check("the Wstring constructor", Named(file, SmallName) && file.Buffer.Block == nullptr && file.Position == 0
			&& file.Availablility == 0);
		Check("closed: no time, and none to set", file.GetFileTime() == 0 && !file.SetFileTime(0x2B3B5BC0u));
		Check("read opens and closes", file.ReadBytes(got, 10) == 10 && IsPattern(got, 0, 10) && !file.HasHandle());
		Check("open on disk", file.Open(FileAccessMode::ReadWrite) && file.HasHandle() && file.Buffer.Block == nullptr);
		Check("seek and read on disk", file.Seek(20, FileSeekMode::Set) == 20 && file.ReadBytes(got, 5) == 5 && IsPattern(got, 20, 5));
		// 2001-09-27 11:30:00 as a DOS date and time.
		Check("the time of an open file", file.SetFileTime(0x2B3B5BC0u) && file.GetFileTime() == 0x2B3B5BC0u);
		file.Close();
		Check("closed", !file.HasHandle());
		// CDCheck asks the CD check (CD::ForceAvailable, real since wave
		// 22a) for the CD the game needs, unless the file skips it: the
		// drive in use is asked for its label first (no drive answers
		// here, and the "insert the disc" dialog finds no template, so the
		// check gives up). The CD -2 (none needed) asks nothing.
		int const savedCD = Game::RequiredCD;
		Game::RequiredCD = 2;
		QuietMouse lentMouse;
		static InputManagerClass lentInput;
		WWMouseClass * const savedMouse = WWMouseClass::Instance;
		InputManagerClass * const savedInput = InputManagerClass::Instance;
		WWMouseClass::Instance = &lentMouse;
		InputManagerClass::Instance = &lentInput;
		LabelsAsked = 0;
		Platform::VolumeLabelHandler = CountLabel;
		file.SkipCDCheck = false;
		file.CCFileClass::CDCheck(5, true, SmallName);
		Check("CDCheck asks for the required CD", LabelsAsked >= 1 && FirstRoot == DriveRoot(CDFileClass::CurrentDrive));
		int const asked = LabelsAsked;
		file.SkipCDCheck = true;
		file.CCFileClass::CDCheck(5, true, SmallName);
		Check("CDCheck asks nothing when the file skips it", LabelsAsked == asked);
		file.SkipCDCheck = false;
		Game::RequiredCD = -2;
		file.CCFileClass::CDCheck(5, true, SmallName);
		Check("CDCheck asks nothing when no CD is needed", LabelsAsked == asked);
		Platform::VolumeLabelHandler = nullptr;
		WWMouseClass::Instance = savedMouse;
		InputManagerClass::Instance = savedInput;
		Game::RequiredCD = savedCD;
	}

	// CCFileClass: a member of an archive held in memory.
	{
		char body[64] = "0123456789abcdefghijklmnopqrstuvwxyz";
		MixHeaderData headers[1] = {{Id("MEMBER5B.BIN"), 10, 8}};
		MixFileClass memory;
		memory.FileName = "MEMORY5B.MIX";
		memory.CountFiles = 1;
		memory.Headers = headers;
		memory.Buffer = body;
		MixFileClass::MIXes.AddTail(&memory);

		Watched<CCFileClass> file("member5b.bin");
		Check("opened as a block", file.Open(FileAccessMode::Read) && file.Buffer.Block == body + 10 && file.Buffer.Size == 8
			&& !file.Buffer.IsAllocated && file.Position == 0 && file.HasHandle() && file.Handle == -1 && file.GetFileSize() == 8);
		Check("read from the block", file.ReadBytes(got, 4) == 4 && std::memcmp(got, "abcd", 4) == 0 && file.Position == 4);
		Check("seek from the block's end", file.Seek(-2, FileSeekMode::End) == 6 && file.Position == 6);
		Check("a read stops at the block's end", file.ReadBytes(got, 10) == 2 && std::memcmp(got, "gh", 2) == 0 && file.Position == 8);
		Check("nothing left", file.ReadBytes(got, 10) == 0);
		Check("seeks are clamped to the block", file.Seek(-100, FileSeekMode::Current) == 0 && file.Seek(100, FileSeekMode::Set) == 8
			&& file.Seek(-3, FileSeekMode::Current) == 5);
		// Quirk: reported (errno 13, with the name), then written through
		// BufferIOFileClass all the same, which fails on the closed handle.
		Check("a write to a block is reported", file.WriteBytes("x", 1) == 0 && file.Reports >= 1 && file.FirstError == 13
			&& file.FirstName == file.GetFileName());
		Check("no time: the archive's file is never opened", file.GetFileTime() == 0 && !file.SetFileTime(0x2B3B5BC0u));
		file.Close();
		Check("Close forgets the block", file.Buffer.Block == nullptr && file.Buffer.Size == 0 && file.Position == 0 && !file.HasHandle());
		// Quirk: a read on a closed file opens, reads and closes, and Close
		// forgets the position: every such read starts at the beginning.
		Check("read opens and closes", file.ReadBytes(got, 3) == 3 && std::memcmp(got, "abc", 3) == 0 && !file.HasHandle());
		Check("and starts over", file.ReadBytes(got, 3) == 3 && std::memcmp(got, "abc", 3) == 0);
		memory.Unlink();
		// The MixFileClass destructor (0x5B4630, wave 12b) frees the name
		// and the directory: these are the test's own.
		memory.FileName = nullptr;
		memory.Headers = nullptr;
		memory.Buffer = nullptr;
	}

	// CCFileClass: a member of an archive on disk (the big scratch file,
	// its body starting at 1,000; the member 50 bytes at 200 of the body).
	{
		MixHeaderData headers[1] = {{Id("ONDISK5B.BIN"), 200, 50}};
		MixFileClass disk;
		disk.FileName = BigName;
		disk.CountFiles = 1;
		disk.Headers = headers;
		disk.Buffer = nullptr;
		disk.FileStartOffset = 1000;
		MixFileClass::MIXes.AddTail(&disk);

		CCFileClass file("ondisk5b.bin");
		Check("opened as a stretch of the archive", file.Open(FileAccessMode::Read) && file.Buffer.Block == nullptr && file.Handle != -1
			&& file.FilePointer == 1200 && file.FileSize == 50 && !file.IsDisabled);
		// Quirk: the file now goes by the archive's name.
		Check("named as the archive", Named(file, BigName));
		Check("the member's size", file.GetFileSize() == 50);
		Check("a read stops at the member's end", file.ReadBytes(got, 100) == 50 && IsPattern(got, 1200, 50));
		Check("seek within the member", file.Seek(10, FileSeekMode::Set) == 10 && file.ReadBytes(got, 5) == 5 && IsPattern(got, 1210, 5));
		file.Close();
		Check("closed", file.Handle == -1 && !file.HasHandle());
		disk.Unlink();
		disk.FileName = nullptr;
		disk.Headers = nullptr;

		CCFileClass missing("nothere5b.bin");
		Check("in no archive and not on disk", !missing.Open(FileAccessMode::Read) && !missing.HasHandle());
	}

	RemoveFile(SmallName);
	RemoveFile(BigName);
	RemoveFile(OutName);
	RemoveFile(LooseName);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
