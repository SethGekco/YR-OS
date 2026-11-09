// VERIFIES 0x65C250 (RAMFileClass::RAMFileClass)
// VERIFIES 0x65C2A0 (RAMFileClass::~RAMFileClass)
// VERIFIES 0x65C5A0 (RAMFileClass deleting destructor)
// VERIFIES 0x65C550 (RAMFileClass::GetFileName)
// VERIFIES 0x65C560 (RAMFileClass::SetFileName)
// VERIFIES 0x65C2E0 (RAMFileClass::CreateFile)
// VERIFIES 0x65C300 (RAMFileClass::DeleteFile)
// VERIFIES 0x65C320 (RAMFileClass::Exists)
// VERIFIES 0x65C330 (RAMFileClass::HasHandle)
// VERIFIES 0x65C350 (RAMFileClass::Open)
// VERIFIES 0x65C340 (RAMFileClass::OpenEx)
// VERIFIES 0x65C3A0 (RAMFileClass::ReadBytes)
// VERIFIES 0x65C420 (RAMFileClass::Seek)
// VERIFIES 0x65C4A0 (RAMFileClass::GetFileSize)
// VERIFIES 0x65C4B0 (RAMFileClass::WriteBytes)
// VERIFIES 0x65C540 (RAMFileClass::Close)
// VERIFIES 0x65C570 (RAMFileClass::GetFileTime)
// VERIFIES 0x65C580 (RAMFileClass::SetFileTime)
// VERIFIES 0x65C590 (RAMFileClass::CDCheck)
// VERIFIES 0x65C610 (FileClass deleting destructor)
// Expected values by hand from the pseudocode: offsets, lengths and the
// bytes moved for each call.
#include "file/ramfileclass.h"

#include <cstdio>
#include <cstring>

namespace
{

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
	// A file over the caller's block.
	{
		char block[8] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'};
		RAMFileClass ram(block, 8);
		FileClass & file = ram;
		Check("ctor fields", ram.Buffer == block && ram.MaxLength == 8 && ram.Length == 8 && ram.Offset == 0
			&& ram.Access == FileAccessMode::Read && !ram.IsOpen && !ram.IsAllocated && !ram.SkipCDCheck);
		Check("name", std::strcmp(file.GetFileName(), "UNKNOWN") == 0);
		Check("set name keeps none", std::strcmp(file.SetFileName("other.bin"), "UNKNOWN") == 0
			&& std::strcmp(file.GetFileName(), "UNKNOWN") == 0);
		Check("exists", file.Exists() && file.Exists(true));
		Check("closed", !file.HasHandle());
		Check("size", file.GetFileSize() == 8);
		Check("time", file.GetFileTime() == 0 && file.SetFileTime(0x12345678) && file.GetFileTime() == 0);
		file.CDCheck(5, true, "x");

		// Reading a closed file opens it for the call: from offset 0.
		char out[8] = {};
		Check("closed read", file.ReadBytes(out, 3) == 3 && std::memcmp(out, "abc", 3) == 0);
		Check("closed read closes again", !file.HasHandle() && ram.Offset == 3);
		Check("closed read restarts", file.ReadBytes(out, 2) == 2 && std::memcmp(out, "ab", 2) == 0);
		Check("no buffer or no count", file.ReadBytes(nullptr, 3) == 0 && file.ReadBytes(out, 0) == 0);
		// Seeking a closed file answers the offset and moves nothing.
		Check("closed seek", file.Seek(5, FileSeekMode::Set) == 2 && ram.Offset == 2);

		// Open for reading.
		Check("open", file.Open(FileAccessMode::Read) && file.HasHandle() && ram.Offset == 0 && ram.Length == 8);
		Check("open twice", !file.Open(FileAccessMode::Read));
		Check("create while open", !file.CreateFile() && !file.DeleteFile() && ram.Length == 8);
		Check("read", file.ReadBytes(out, 5) == 5 && std::memcmp(out, "abcde", 5) == 0 && ram.Offset == 5);
		Check("read to the end", file.ReadBytes(out, 100) == 3 && std::memcmp(out, "fgh", 3) == 0 && ram.Offset == 8);
		Check("read at the end", file.ReadBytes(out, 4) == 0);
		Check("write needs the Write bit", file.WriteBytes("zz", 2) == 0 && block[0] == 'a');
		Check("seek set", file.Seek(2, FileSeekMode::Set) == 2);
		Check("seek current", file.Seek(3, FileSeekMode::Current) == 5);
		Check("seek end", file.Seek(-1, FileSeekMode::End) == 7);
		Check("seek clamps low", file.Seek(-100, FileSeekMode::Current) == 0);
		Check("seek clamps to the length", file.Seek(100, FileSeekMode::Set) == 8);
		file.Close();
		Check("close", !file.HasHandle());

		// Open for writing alone empties the file; the limit is MaxLength.
		Check("open ex", file.OpenEx("ignored", FileAccessMode::Write) && ram.Length == 0 && ram.Offset == 0
			&& ram.Access == FileAccessMode::Write);
		Check("read needs the Read bit", file.ReadBytes(out, 2) == 0);
		Check("write", file.WriteBytes("XYZ", 3) == 3 && std::memcmp(block, "XYZdefgh", 8) == 0
			&& ram.Offset == 3 && ram.Length == 3);
		Check("seek past the length grows it", file.Seek(6, FileSeekMode::Set) == 6 && ram.Length == 6);
		Check("seek end counts from MaxLength", file.Seek(-1, FileSeekMode::End) == 7 && ram.Length == 7);
		Check("write clamps to MaxLength", file.WriteBytes("123", 3) == 1 && block[7] == '1'
			&& ram.Offset == 8 && ram.Length == 8);
		Check("write when full", file.WriteBytes("9", 1) == 0);
		file.Close();

		// Read and write.
		Check("open read-write keeps the length", file.Open(FileAccessMode::ReadWrite) && ram.Length == 8);
		Check("read-write", file.WriteBytes("pq", 2) == 2 && file.Seek(0, FileSeekMode::Set) == 0
			&& file.ReadBytes(out, 3) == 3 && std::memcmp(out, "pqZ", 3) == 0);
		file.Close();

		// Writing a closed file opens it for Write: emptied, then written.
		Check("closed write", file.WriteBytes("mn", 2) == 2 && std::memcmp(block, "mn", 2) == 0
			&& ram.Length == 2 && ram.Offset == 2 && !file.HasHandle());
		Check("create empties", file.CreateFile() && ram.Length == 0);
		ram.Length = 5;
		Check("delete empties", file.DeleteFile() && ram.Length == 0);
	}

	// A block of the file's own.
	{
		FileClass * const file = new RAMFileClass(nullptr, 16);
		RAMFileClass * const ram = static_cast<RAMFileClass *>(file);
		Check("allocated", ram->Buffer != nullptr && ram->IsAllocated && ram->MaxLength == 16 && ram->Length == 16);
		Check("allocated write", file->WriteBytes("hello", 5) == 5 && ram->Length == 5);
		char out[8] = {};
		Check("allocated read", file->ReadBytes(out, 8) == 5 && std::memcmp(out, "hello", 5) == 0);
		delete file;  // the deleting destructor frees the block (run under a sanitizer or valgrind to see it)
	}

	// No block at all: nothing opens, reads or writes.
	{
		RAMFileClass ram(nullptr, 0);
		char out[4] = {};
		Check("no block", ram.Buffer == nullptr && !ram.IsAllocated && !ram.Open(FileAccessMode::Read)
			&& ram.ReadBytes(out, 2) == 0 && ram.WriteBytes("ab", 2) == 0
			&& ram.Seek(3, FileSeekMode::Set) == 0);
		RAMFileClass negative(nullptr, -4);
		Check("negative length allocates nothing", negative.Buffer == nullptr && negative.MaxLength == -4);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
