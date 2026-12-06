// The structured storage shim's Windows path (wave 28d,
// platform/storage.h). On Windows a compound file is written through the
// shim's interfaces in a fresh temporary directory (a stream and a
// summary property), checked to be a real compound file (its signature
// D0 CF 11 E0 A1 B1 1A E1), reopened and read back; CoFileTimeNow and
// WideCharToMultiByte are checked against the API. On the host the
// stand-ins' answers. Expected values by hand.
#include "platform/storage.h"
#include "w28d_common.h"

#include <cstdio>
#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

using W28d::Check;
using W28d::Mutate;
using namespace Platform;

namespace {

bool Same_Text(WideChar const * left, WideChar const * right)
{
	while (*left != 0 && *left == *right) {
		++left;
		++right;
	}
	return *left == *right;
}

#ifdef _WIN32

std::u16string Widen(std::string const & text)
{
	return std::u16string(text.begin(), text.end());
}

void TestCompoundFile()
{
	char temp[MAX_PATH];
	::GetTempPathA(sizeof temp, temp);
	char directory[MAX_PATH];
	std::snprintf(directory, sizeof directory, "%sopenyr-w28d-storage-%lu-%lu", temp, ::GetCurrentProcessId(), ::GetTickCount());
	::CreateDirectoryA(directory, nullptr);
	std::string const path = std::string(directory) + "\\save.sav";
	std::u16string const name = Widen(path);

	Storage * storage = nullptr;
	Check("create: StgCreateDocfile", Stg_Create_Docfile(name.c_str(), StorageCreateExclusive, &storage) == StorageOk
		&& storage != nullptr);
	if (storage == nullptr) {
		::RemoveDirectoryA(directory);
		return;
	}
	StorageStream * stream = nullptr;
	Check("create: a stream", storage->CreateStream(u"Data", StorageCreateExclusive, 0, 0, &stream) == StorageOk
		&& stream != nullptr);
	unsigned long written = 0;
	unsigned long long position = 99;
	Check("stream: written", stream->Write("w28d!", 5, &written) == StorageOk && written == 5
		&& stream->Seek(0, 1, &position) == StorageOk && position == 5);
	Check("stream: released", stream->Release() == 0);
	void * found = nullptr;
	Check("create: the property sets", storage->QueryInterface(PropertySetStorageId, &found) == StorageOk && found != nullptr);
	PropertySetStorage * const sets = static_cast<PropertySetStorage *>(found);
	PropertyStorage * properties = nullptr;
	Check("create: the summary", sets->Create(SummaryInformationId, nullptr, 0, StorageCreateExclusive, &properties)
		== StorageOk && properties != nullptr);
	PropertySpec const title{1, 2}; // PRSPEC_PROPID, PIDSI_TITLE
	PropertyVariant value;
	value.Type = PropertyWideText;
	value.Value.WideText = u"Title";
	Check("summary: written", properties->WriteMultiple(1, &title, &value, 2) == StorageOk);
	properties->Release();
	sets->Release();
	Check("create: committed and closed", storage->Commit(0) == StorageOk && storage->Release() == 0);

	unsigned char signature[8] = {};
	if (std::FILE * const file = std::fopen(path.c_str(), "rb")) {
		std::fread(signature, 1, sizeof signature, file);
		std::fclose(file);
	}
	unsigned char const compound[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, static_cast<unsigned char>(0xE1 + Mutate)};
	Check("file: a compound file", std::memcmp(signature, compound, 8) == 0);

	storage = nullptr;
	Check("open: StgOpenStorage", Stg_Open_Storage(name.c_str(), StorageRead | StorageShareExclusive, &storage) == StorageOk
		&& storage != nullptr);
	if (storage == nullptr) {
		::DeleteFileA(path.c_str());
		::RemoveDirectoryA(directory);
		return;
	}
	Check("open: no such stream", storage->OpenStream(u"Nope", nullptr, StorageShareExclusive, 0, &stream) == StorageFileNotFound
		&& stream == nullptr);
	Check("open: the stream", storage->OpenStream(u"Data", nullptr, StorageShareExclusive, 0, &stream) == StorageOk
		&& stream != nullptr);
	char back[8] = {};
	unsigned long read = 0;
	Check("stream: read back", stream->Read(back, 5, &read) == StorageOk && read == 5 && std::memcmp(back, "w28d!", 5) == 0);
	Check("stream: past the end, S_OK and nothing", stream->Read(back, 5, &read) == StorageOk && read == 0);
	unsigned char statistics[0x48] = {};
	long const stat = stream->Stat(statistics, 1); // STATFLAG_NONAME
	unsigned long long size = 0;
	std::memcpy(&size, statistics + 8, 8); // STATSTG::cbSize
	Check("stream: Stat", stat == StorageOk && size == 5);
	stream->Release();
	found = nullptr;
	storage->QueryInterface(PropertySetStorageId, &found);
	PropertySetStorage * const again = static_cast<PropertySetStorage *>(found);
	properties = nullptr;
	Check("open: the summary", again != nullptr
		&& again->Open(SummaryInformationId, StorageRead | StorageShareExclusive, &properties) == StorageOk);
	PropertyVariant got;
	Check("summary: read back", properties != nullptr && properties->ReadMultiple(1, &title, &got) == StorageOk
		&& got.Type == PropertyWideText && Same_Text(got.Value.WideText, u"Title"));
	if (properties != nullptr) {
		properties->Release();
	}
	if (again != nullptr) {
		again->Release();
	}
	storage->Release();

	Storage * missing = reinterpret_cast<Storage *>(1);
	std::u16string const nowhere = Widen(std::string(directory) + "\\missing.sav");
	Check("open: a missing file", Stg_Open_Storage(nowhere.c_str(), StorageRead | StorageShareExclusive, &missing)
		== StorageFileNotFound && missing == nullptr);
	::DeleteFileA(path.c_str());
	::RemoveDirectoryA(directory);
}

void TestConversions()
{
	FILETIME before;
	::GetSystemTimeAsFileTime(&before);
	unsigned now[2] = {};
	Check("CoFileTimeNow: S_OK", File_Time_Now(now) == StorageOk);
	unsigned long long const shim = static_cast<unsigned long long>(now[1]) << 32 | now[0];
	unsigned long long const system = static_cast<unsigned long long>(before.dwHighDateTime) << 32 | before.dwLowDateTime;
	Check("CoFileTimeNow: the system's clock", shim + 10000000ull >= system && shim <= system + 100000000ull);
	char out[8] = {};
	Check("WideCharToMultiByte: with the terminator", Wide_To_Multi_Byte(u"abc", -1, out, sizeof out) == 4
		&& std::strcmp(out, "abc") == 0);
	Check("WideCharToMultiByte: counted", Wide_To_Multi_Byte(u"abcd", 4, nullptr, 0)
		== ::WideCharToMultiByte(CP_ACP, 0, L"abcd", 4, nullptr, 0, nullptr, nullptr));
}

#else

void TestHost()
{
	Storage * storage = reinterpret_cast<Storage *>(1);
	Check("host: no compound files", Stg_Open_Storage(u"x.sav", StorageRead, &storage) == StorageFileNotFound
		&& storage == nullptr);
	storage = reinterpret_cast<Storage *>(1);
	Check("host: none made", Stg_Create_Docfile(u"x.sav", StorageCreateExclusive, &storage) == StoragePathNotFound
		&& storage == nullptr);
	unsigned now[2] = {};
	Check("host: the clock after 2020", File_Time_Now(now) == StorageOk && now[1] > 0x01D5C000u);
	char out[8] = {};
	Check("host: low bytes", Wide_To_Multi_Byte(u"abc", -1, out, sizeof out) == 4 + Mutate && std::strcmp(out, "abc") == 0);
	(void)&Same_Text;
}

#endif

} // namespace

int main()
{
#ifdef _WIN32
	TestCompoundFile();
	TestConversions();
#else
	TestHost();
#endif
	return W28d::Result("w28d_storage_test");
}
