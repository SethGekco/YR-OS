// VERIFIES 0x7BA530
// VERIFIES 0x7BA590
// VERIFIES 0x7BA420
// VERIFIES 0x7BA450
// VERIFIES 0x7BA480
// VERIFIES 0x7BA530 (FileStraw::Get), 0x7BA590 (FileStraw::~FileStraw),
// 0x7BA420 (FilePipe::~FilePipe), 0x7BA450 (FilePipe::End), 0x7BA480
// (FilePipe::Put) on an in-memory FileClass. Expected values worked out by
// hand from the pseudocode.
#include "file/fileclass.h"
#include "file/filepipe.h"
#include "file/filestraw.h"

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

// A file held in memory that records the calls made on it.
class MemoryFile : public FileClass
{
public:
	char const * GetFileName() const override { return "memory"; }
	char const * SetFileName(char const * name) override { return name; }
	bool CreateFile() override { return true; }
	bool DeleteFile() override { return true; }
	bool Exists(bool) override { ++ExistsCalls; return Present; }
	bool HasHandle() const override { return IsOpen; }
	bool Open(FileAccessMode mode) override
	{
		++OpenCalls;
		LastMode = mode;
		if (!Present || !CanOpen) {
			return false;
		}
		IsOpen = true;
		Position = 0;
		return true;
	}
	bool OpenEx(char const *, FileAccessMode mode) override { return Open(mode); }
	int ReadBytes(void * buffer, int count) override
	{
		++ReadCalls;
		if (!IsOpen) {
			return 0;
		}
		int n = Size - Position;
		if (n > count) {
			n = count;
		}
		std::memcpy(buffer, Data + Position, static_cast<std::size_t>(n));
		Position += n;
		return n;
	}
	int Seek(int, FileSeekMode) override { return Position; }
	int GetFileSize() override { return Size; }
	int WriteBytes(void const * buffer, int count) override
	{
		++WriteCalls;
		if (!IsOpen) {
			return 0;
		}
		std::memcpy(Data + Position, buffer, static_cast<std::size_t>(count));
		Position += count;
		if (Position > Size) {
			Size = Position;
		}
		return count;
	}
	void Close() override { ++CloseCalls; IsOpen = false; }
	void CDCheck(unsigned, bool, char const *) override {}

	char Data[64] = {};
	int Size = 0;
	int Position = 0;
	bool Present = true;
	bool CanOpen = true;
	bool IsOpen = false;
	FileAccessMode LastMode = FileAccessMode::None;
	int ExistsCalls = 0;
	int OpenCalls = 0;
	int ReadCalls = 0;
	int WriteCalls = 0;
	int CloseCalls = 0;
};

// A pipe that counts flushes, for the chain below a FilePipe.
class CountingPipe : public Pipe
{
public:
	int Flush() override { ++Flushes; return 3; }
	int End() override { return 0; }
	int Flushes = 0;
};

} // namespace

int main()
{
	// --- FileStraw ---
	{
		MemoryFile file;
		std::memcpy(file.Data, "hello world", 11);
		file.Size = 11;
		char buffer[16] = {};
		{
			FileStraw straw(&file);
			Check("straw starts closed", straw.File == &file && !straw.HasOpened);
			Check("straw refuses null buffer", straw.Get(nullptr, 4) == 0 && file.OpenCalls == 0);
			Check("straw refuses zero length", straw.Get(buffer, 0) == 0 && file.OpenCalls == 0);
			Check("straw reads, opening the file", straw.Get(buffer, 5) == 5 && std::memcmp(buffer, "hello", 5) == 0);
			Check("straw opened for reading", file.OpenCalls == 1 && file.ExistsCalls == 1 && file.LastMode == FileAccessMode::Read && straw.HasOpened);
			Check("straw second read does not reopen", straw.Get(buffer, 6) == 6 && file.OpenCalls == 1 && std::memcmp(buffer, " world", 6) == 0);
			Check("straw at end reads 0", straw.Get(buffer, 4) == 0);
			Check("straw has not closed", file.CloseCalls == 0);
		}
		Check("straw dtor closes the file it opened", file.CloseCalls == 1 && !file.IsOpen);
	}
	{
		// An already open file is read without opening and left open.
		MemoryFile file;
		file.Size = 3;
		file.IsOpen = true;
		char buffer[4];
		{
			FileStraw straw(&file);
			Check("straw reads an open file", straw.Get(buffer, 3) == 3 && file.OpenCalls == 0 && !straw.HasOpened);
		}
		Check("straw leaves a file it did not open", file.CloseCalls == 0 && file.IsOpen);
	}
	{
		// A missing file: Exists fails, nothing is read, but HasOpened is set
		// (quirk) so the destructor still closes.
		MemoryFile file;
		file.Present = false;
		char buffer[4];
		{
			FileStraw straw(&file);
			Check("straw on a missing file reads 0", straw.Get(buffer, 4) == 0 && file.OpenCalls == 0 && file.ReadCalls == 0);
			Check("straw flags the failed attempt", straw.HasOpened);
		}
		Check("straw dtor closes after a failed open", file.CloseCalls == 1);
	}
	{
		// Exists but Open fails.
		MemoryFile file;
		file.CanOpen = false;
		char buffer[4];
		FileStraw straw(&file);
		Check("straw on an unopenable file reads 0", straw.Get(buffer, 4) == 0 && file.OpenCalls == 1 && file.ReadCalls == 0);
	}
	{
		FileStraw straw;
		char buffer[4];
		Check("straw without a file reads 0", straw.Get(buffer, 4) == 0);
	}

	// --- FilePipe ---
	{
		MemoryFile file;
		CountingPipe sink;
		{
			FilePipe pipe(&file);
			pipe.Put_To(&sink);
			Check("pipe refuses null source", pipe.Put(nullptr, 3) == 0 && file.OpenCalls == 0);
			Check("pipe refuses zero length", pipe.Put("abc", 0) == 0 && file.OpenCalls == 0);
			Check("pipe writes, opening for writing", pipe.Put("abc", 3) == 3 && file.OpenCalls == 1 && file.LastMode == FileAccessMode::Write && pipe.HasOpened);
			Check("pipe second write does not reopen", pipe.Put("de", 2) == 2 && file.OpenCalls == 1);
			Check("pipe wrote the bytes", file.Size == 5 && std::memcmp(file.Data, "abcde", 5) == 0);
			Check("pipe End flushes and closes", pipe.End() == 3 && sink.Flushes == 1 && file.CloseCalls == 1 && !pipe.HasOpened);
			Check("pipe End again only flushes", pipe.End() == 3 && sink.Flushes == 2 && file.CloseCalls == 1);
			// Writing again reopens.
			Check("pipe reopens after End", pipe.Put("f", 1) == 1 && file.OpenCalls == 2 && pipe.HasOpened);
		}
		Check("pipe dtor closes the file it opened", file.CloseCalls == 2);
		Check("pipe dtor flushed nothing more", sink.Flushes == 2);
	}
	{
		// An unopenable file: Open's failure is ignored, WriteBytes answers 0.
		MemoryFile file;
		file.CanOpen = false;
		FilePipe pipe(&file);
		Check("pipe on an unopenable file writes 0", pipe.Put("abc", 3) == 0 && file.OpenCalls == 1 && file.WriteCalls == 1 && pipe.HasOpened);
	}
	{
		// An already open file is written without opening and left open.
		MemoryFile file;
		file.IsOpen = true;
		{
			FilePipe pipe(&file);
			Check("pipe writes an open file", pipe.Put("xy", 2) == 2 && file.OpenCalls == 0 && !pipe.HasOpened);
			Check("pipe End leaves a file it did not open", pipe.End() == 0 && file.CloseCalls == 0);
		}
		Check("pipe dtor leaves a file it did not open", file.CloseCalls == 0 && file.IsOpen);
	}
	{
		FilePipe pipe;
		Check("pipe without a file writes 0", pipe.Put("abc", 3) == 0);
		Check("pipe without a file ends with 0", pipe.End() == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
