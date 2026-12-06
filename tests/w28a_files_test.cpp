// The file system shims' Windows paths (wave 28a): the drives and their
// free space (platform/disk.h), CreateDirectoryA and CopyFileA
// (platform/dircopy.h), FindFirstFileA / FindNextFileA / FindClose
// (platform/findfile.h), GetWindowsDirectoryA and GetTempFileNameA
// (platform/tempfile.h) and the C runtime's descriptor calls
// (platform/crtfile.h). On Windows each default (no handler) is checked
// against what the API answers directly or the files it leaves, all in a
// fresh temporary directory removed at the end; on the host the host's
// answers, in a fresh directory beside the test. Expected values by hand.
#include "platform/crtfile.h"
#include "platform/dircopy.h"
#include "platform/disk.h"
#include "platform/findfile.h"
#include "platform/tempfile.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <io.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string directory; // the fresh directory, without a trailing separator

void Write_File(std::string const & name, char const * bytes, std::size_t size)
{
	std::FILE * const file = std::fopen(name.c_str(), "wb");
	std::fwrite(bytes, 1, size, file);
	std::fclose(file);
}

std::string Read_File(std::string const & name)
{
	std::string bytes;
	std::FILE * const file = std::fopen(name.c_str(), "rb");
	if (file == nullptr) {
		return "<none>";
	}
	char buffer[256];
	std::size_t got;
	while ((got = std::fread(buffer, 1, sizeof buffer, file)) != 0) {
		bytes.append(buffer, got);
	}
	std::fclose(file);
	return bytes;
}

bool Exists(std::string const & name)
{
#ifdef _WIN32
	return ::GetFileAttributesA(name.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
	struct stat status;
	return ::stat(name.c_str(), &status) == 0;
#endif
}

unsigned Fake_Drives(unsigned, char *)
{
	return 99;
}

void TestHandlersFirst()
{
	Platform::LogicalDriveStringsHandler = Fake_Drives;
	Check("disk: the handler first", Platform::Logical_Drive_Strings(0, nullptr) == 99);
	Platform::LogicalDriveStringsHandler = nullptr;
}

// A CRLF and a Ctrl-Z, which a text-mode read would change.
char const Bytes[] = "a\r\nb\x1a" "cd";
std::size_t const ByteCount = sizeof Bytes - 1;

void TestCrt(std::string const & name)
{
	Write_File(name, Bytes, ByteCount);
	int const fd = Platform::Crt_Open(name.c_str(), Platform::CrtOpenBinary);
	Check("crt: opened", fd >= 0);
	Check("crt: its length", Platform::Crt_FileLength(fd) == static_cast<long>(ByteCount));
	char buffer[32] = {};
	Check("crt: every byte read as it is", Platform::Crt_Read(fd, buffer, sizeof buffer) == static_cast<int>(ByteCount)
		&& std::memcmp(buffer, Bytes, ByteCount) == 0);
	Check("crt: at the end", Platform::Crt_Read(fd, buffer, sizeof buffer) == 0);
	Check("crt: seek", Platform::Crt_Lseek(fd, 1, SEEK_SET) == 1);
	Check("crt: the carriage return", Platform::Crt_Read(fd, buffer, 1) == 1 && buffer[0] == '\r');
	Check("crt: seek from the end", Platform::Crt_Lseek(fd, -2, SEEK_END) == static_cast<long>(ByteCount) - 2);
	Check("crt: closed", Platform::Crt_Close(fd) == 0);
	Check("crt: closed twice", Platform::Crt_Close(fd) == -1);
	Check("crt: a file not there", Platform::Crt_Open((name + ".none").c_str(), Platform::CrtOpenBinary) == -1);
	char16_t const line[] = u"w28a: a wide line";
	int const shim = Platform::Crt_Put_Wide_Line(line);
	std::fflush(stdout);
#ifdef _WIN32
	int const direct = ::_putws(L"w28a: a wide line");
	std::fflush(stdout);
	Check("crt: _putws's answer", shim == direct && shim >= 0);
#else
	Check("crt: the line written", shim == 0);
#endif
	std::remove(name.c_str());
}

#ifdef _WIN32

void Make_Directory()
{
	char temp[MAX_PATH];
	::GetTempPathA(sizeof temp, temp);
	char name[MAX_PATH];
	std::snprintf(name, sizeof name, "%sopenyr-w28a-files-%lu-%lu", temp, ::GetCurrentProcessId(), ::GetTickCount());
	directory = name;
	Check("files: the fresh directory made", ::CreateDirectoryA(directory.c_str(), nullptr) != 0);
}

void TestDisk()
{
	char shim[512] = {};
	char direct[512] = {};
	unsigned const length = Platform::Logical_Drive_Strings(sizeof shim, shim);
	DWORD const directLength = ::GetLogicalDriveStringsA(sizeof direct, direct);
	Check("disk: GetLogicalDriveStringsA's drives", length == directLength && length != 0
		&& std::memcmp(shim, direct, length + 1) == 0);
	Check("disk: too small", Platform::Logical_Drive_Strings(2, shim) == directLength + 1);

	unsigned sectors = 0;
	unsigned bytes = 0;
	unsigned freeClusters = 0;
	unsigned totalClusters = 0;
	DWORD dSectors = 0;
	DWORD dBytes = 0;
	DWORD dFree = 0;
	DWORD dTotal = 0;
	Check("disk: the current drive", Platform::Disk_Free_Space(nullptr, &sectors, &bytes, &freeClusters, &totalClusters));
	::GetDiskFreeSpaceA(nullptr, &dSectors, &dBytes, &dFree, &dTotal);
	Check("disk: GetDiskFreeSpaceA's clusters", sectors == dSectors && bytes == dBytes && totalClusters == dTotal
		&& sectors != 0);
	Check("disk: a drive not there", !Platform::Disk_Free_Space("q:\\nowhere\\", &sectors, &bytes, &freeClusters,
		&totalClusters));

	Check("disk: GetDiskFreeSpaceExA found", Platform::DiskFreeSpaceExFound);
	unsigned long long available = 0;
	unsigned long long total = 0;
	unsigned long long totalFree = 0;
	ULARGE_INTEGER dAvailable;
	ULARGE_INTEGER dTotalBytes;
	ULARGE_INTEGER dTotalFree;
	Check("disk: the bytes", Platform::Disk_Free_Space_Ex(directory.c_str(), &available, &total, &totalFree));
	::GetDiskFreeSpaceExA(directory.c_str(), &dAvailable, &dTotalBytes, &dTotalFree);
	Check("disk: GetDiskFreeSpaceExA's size", total == dTotalBytes.QuadPart && total != 0 && available <= total);
}

void TestDirCopy()
{
	std::string const sub = directory + "\\made";
	Check("dircopy: made", Platform::Create_Directory(sub.c_str()) != 0);
	DWORD const attributes = ::GetFileAttributesA(sub.c_str());
	Check("dircopy: a directory", attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
	Check("dircopy: made twice refused", Platform::Create_Directory(sub.c_str()) == 0
		&& ::GetLastError() == ERROR_ALREADY_EXISTS);

	std::string const from = directory + "\\from.bin";
	std::string const to = sub + "\\to.bin";
	Write_File(from, "copied", 6);
	Check("dircopy: copied", Platform::Copy_File(from.c_str(), to.c_str(), 1) != 0);
	Check("dircopy: the bytes", Read_File(to) == "copied");
	Write_File(from, "second", 6);
	Check("dircopy: not over an existing file", Platform::Copy_File(from.c_str(), to.c_str(), 1) == 0
		&& Read_File(to) == "copied");
	Check("dircopy: over it when asked", Platform::Copy_File(from.c_str(), to.c_str(), 0) != 0
		&& Read_File(to) == "second");
	Check("dircopy: a file not there", Platform::Copy_File((from + ".none").c_str(), to.c_str(), 0) == 0);
	::DeleteFileA(to.c_str());
	::DeleteFileA(from.c_str());
	::RemoveDirectoryA(sub.c_str());
}

void TestFind()
{
	Write_File(directory + "\\one.txt", "abc", 3);
	Write_File(directory + "\\two.txt", "abcde", 5);
	Write_File(directory + "\\three.dat", "x", 1);
	Platform::FindData data;
	void * const handle = Platform::Find_First((directory + "\\*.txt").c_str(), &data);
	Check("find: a match", handle != Platform::Find_Invalid());
	std::set<std::string> names;
	unsigned sizes = 0;
	if (handle != Platform::Find_Invalid()) {
		do {
			names.insert(data.FileName);
			sizes += data.FileSizeLow;
		} while (Platform::Find_Next(handle, &data) != 0);
		Check("find: the end", ::GetLastError() == ERROR_NO_MORE_FILES);
		Check("find: closed", Platform::Find_Close(handle) != 0);
	}
	Check("find: both texts, by wildcard", names == std::set<std::string>{"one.txt", "two.txt"} && sizes == 8);

	void * const one = Platform::Find_First((directory + "\\one.txt").c_str(), &data);
	WIN32_FILE_ATTRIBUTE_DATA direct;
	::GetFileAttributesExA((directory + "\\one.txt").c_str(), GetFileExInfoStandard, &direct);
	Check("find: the file's times", data.LastWriteTime[0] == direct.ftLastWriteTime.dwLowDateTime
		&& data.LastWriteTime[1] == direct.ftLastWriteTime.dwHighDateTime
		&& data.CreationTime[1] == direct.ftCreationTime.dwHighDateTime);
	Check("find: its attributes", data.Attributes == direct.dwFileAttributes && data.FileSizeLow == 3);
	Platform::Find_Close(one);
	void * const self = Platform::Find_First(directory.c_str(), &data);
	Check("find: a directory", self != Platform::Find_Invalid() && (data.Attributes & 0x10) != 0);
	Platform::Find_Close(self);
	Check("find: nothing", Platform::Find_First((directory + "\\*.none").c_str(), &data) == Platform::Find_Invalid());
	::DeleteFileA((directory + "\\one.txt").c_str());
	::DeleteFileA((directory + "\\two.txt").c_str());
	::DeleteFileA((directory + "\\three.dat").c_str());
}

void TestTemp()
{
	char shim[MAX_PATH] = {};
	char direct[MAX_PATH] = {};
	unsigned const length = Platform::Windows_Directory(shim, sizeof shim);
	Check("temp: GetWindowsDirectoryA's", length == ::GetWindowsDirectoryA(direct, sizeof direct) && length != 0
		&& std::strcmp(shim, direct) == 0);

	char name[MAX_PATH] = {};
	unsigned const number = Platform::Temp_File_Name(directory.c_str(), "w28", 0, name);
	char expected[MAX_PATH];
	std::snprintf(expected, sizeof expected, "%s\\w28%X.tmp", directory.c_str(), number);
	Check("temp: a number", number != 0);
	Check("temp: the name", ::lstrcmpiA(name, expected) == 0);
	Check("temp: the file made", Exists(name) && Read_File(name).empty());
	::DeleteFileA(name);
	unsigned const given = Platform::Temp_File_Name(directory.c_str(), "w28", 0x1A, name);
	std::snprintf(expected, sizeof expected, "%s\\w281A.tmp", directory.c_str());
	Check("temp: a number given, no file", given == 0x1A && ::lstrcmpiA(name, expected) == 0 && !Exists(name));
}

void Remove_Directory()
{
	Check("files: the directory removed", ::RemoveDirectoryA(directory.c_str()) != 0);
}

#else

void Make_Directory()
{
	char name[] = "w28a_files_test.XXXXXX";
	Check("files: the fresh directory made", ::mkdtemp(name) != nullptr);
	directory = name;
}

void TestHost()
{
	char drives[8] = {};
	Check("host: no drives", Platform::Logical_Drive_Strings(sizeof drives, drives) == 0);
	unsigned word = 0;
	Check("host: no cluster answer", !Platform::Disk_Free_Space(nullptr, &word, &word, &word, &word));
	unsigned long long available = 0;
	unsigned long long total = 0;
	unsigned long long totalFree = 0;
	Check("host: the file system's space", Platform::Disk_Free_Space_Ex(directory.c_str(), &available, &total,
		&totalFree) && total != 0);
	std::string const sub = directory + "\\made";
	Check("host: a directory, backslashes", Platform::Create_Directory(sub.c_str()) == 1
		&& Exists(directory + "/made"));
	Write_File(directory + "/from.bin", "copied", 6);
	Check("host: copied", Platform::Copy_File((directory + "\\from.bin").c_str(), (sub + "\\to.bin").c_str(), 1) == 1
		&& Read_File(directory + "/made/to.bin") == "copied");
	Platform::FindData data;
	void * const handle = Platform::Find_First((directory + "\\from.bin").c_str(), &data);
	Check("host: found", handle != Platform::Find_Invalid() && data.FileSizeLow == 6
		&& std::strcmp(data.FileName, "from.bin") == 0);
	Check("host: one match", Platform::Find_Next(handle, &data) == 0 && Platform::Find_Close(handle) == 1);
	char name[260] = {};
	unsigned const number = Platform::Temp_File_Name(directory.c_str(), "w28", 0, name);
	Check("host: a temporary file", number != 0 && Exists(name));
	std::remove(name);
	std::remove((directory + "/made/to.bin").c_str());
	std::remove((directory + "/from.bin").c_str());
	::rmdir((directory + "/made").c_str());
}

void Remove_Directory()
{
	Check("files: the directory removed", ::rmdir(directory.c_str()) == 0);
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
	Make_Directory();
#ifdef _WIN32
	TestDisk();
	TestDirCopy();
	TestFind();
	TestTemp();
	TestCrt(directory + "\\crt.bin");
#else
	TestHost();
	TestCrt(directory + "/crt.bin");
#endif
	Remove_Directory();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
