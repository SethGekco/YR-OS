// The saved game's summary in its structured storage (wave 15b, upper
// range): SavegameInformation::Write, Read, ReadFromFile, the property and
// stream helpers, the stream names and the held pointers, on the in-memory
// storage of tests/w15u_memstorage.h. Expected values by hand from the
// disassembly (the order of the values, the modes, the buffer sizes and
// where an overlong text runs to).
// VERIFIES 0x6812E0
// VERIFIES 0x681840
// VERIFIES 0x67FD20
// VERIFIES 0x683000
// VERIFIES 0x683030
// VERIFIES 0x683050
// VERIFIES 0x683060
// VERIFIES 0x6829A0
// VERIFIES 0x682880
// VERIFIES 0x682B80
// VERIFIES 0x682F00
// VERIFIES 0x6823D0
// VERIFIES 0x6822F0
// VERIFIES 0x682570
// VERIFIES 0x682D30
// VERIFIES 0x682780
// VERIFIES 0x682640
// VERIFIES 0x682A90
// VERIFIES 0x682E10
// VERIFIES 0x682240
// VERIFIES 0x682150
// VERIFIES 0x6824B0
#include "runtime/fixes.h"
#include "scenario/savegameinformation.h"

#include "platform/storage.h"
#include "w15u_memstorage.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using W15uStorage::MemoryStorage;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool SameWide(WideChar const * text, std::u16string const & expected)
{
	return std::u16string(text) == expected;
}

std::vector<unsigned char> WideBytes(std::u16string const & text)
{
	std::vector<unsigned char> bytes((text.size() + 1) * 2);
	std::memcpy(bytes.data(), text.c_str(), bytes.size());
	return bytes;
}

std::vector<unsigned char> LongBytes(int value)
{
	std::vector<unsigned char> bytes(4);
	std::memcpy(bytes.data(), &value, 4);
	return bytes;
}

// The summary the round trips write.
void Fill(SavegameInformation & info)
{
	info.SetVersion(1);
	info.SetInternalVersion(0x12345);
	info.SetScenarioDescription(u"Operation Tide");
	info.SetPlayerHouse(u"Soviets");
	unsigned const start[2] = {0x11, 0x22};
	unsigned const play[2] = {0x33, 0x44};
	unsigned const last[2] = {0x55, 0x66};
	info.SetStartTime(start);
	info.SetPlayTime(play);
	info.SetLastSaveTime(last);
	info.SetExecutableName("gamemd.exe");
	info.SetPlayerName("Commander");
	info.SetScenarioNumber(7);
	info.SetCampaign(2);
	info.SetGameType(3);
	info.SetUnknown190("not saved");
}

bool Matches(SavegameInformation const & info)
{
	unsigned time[2];
	info.GetStartTime(time);
	bool ok = time[0] == 0x11 && time[1] == 0x22;
	info.GetPlayTime(time);
	ok = ok && time[0] == 0x33 && time[1] == 0x44;
	info.GetLastSaveTime(time);
	ok = ok && time[0] == 0x55 && time[1] == 0x66;
	return ok && info.GetVersion() == 1 && info.GetInternalVersion() == 0x12345
		&& SameWide(info.GetScenarioDescription(), u"Operation Tide") && SameWide(info.GetPlayerHouse(), u"Soviets")
		&& std::strcmp(info.GetExecutableName(), "gamemd.exe") == 0 && std::strcmp(info.GetPlayerName(), "Commander") == 0
		&& info.GetScenarioNumber() == 7 && info.GetCampaign() == 2 && info.GetGameType() == 3;
}

std::vector<std::u16string> const AllNames = {u"Scenario Description", u"Player House", u"Version", u"Internal Version",
	u"Start Time", u"Last Save Time", u"Play Time", u"Executable Name", u"Player Name", u"Player Name2",
	u"Scenario Number", u"Campaign", u"GameType"};

void TestNames()
{
	Check("name 2", SameWide(SavegameInformation::StreamName(2), u"Scenario Description"));
	Check("name 8", SameWide(SavegameInformation::StreamName(8), u"Player Name2"));
	Check("name 102", SameWide(SavegameInformation::StreamName(102), u"GameType"));
	Check("name 16", SameWide(SavegameInformation::StreamName(0x10), u"Internal Version"));
	Check("no name for 5", SavegameInformation::StreamName(5) == nullptr);
	Check("no name for 0", SavegameInformation::StreamName(0) == nullptr);
}

void TestHeld()
{
	MemoryStorage storage;
	storage.Streams[u"Version"] = LongBytes(4);
	SavegameInformation::HeldStream held;
	held.Release(); // nothing held: nothing
	if constexpr (Fixes::Enabled) {
		// FIX SavegameEmptyHolder: the executable raises the COM error.
		Check("held: none", held.Get() == nullptr);
	}
	storage.OpenStream(u"Version", nullptr, 0x10, 0, &held.Pointer);
	Check("held: the stream", held.Get() == held.Pointer && storage.LiveStreams == 1);
	held.Release();
	Check("held: let go, the pointer kept", storage.LiveStreams == 0 && held.Pointer != nullptr);

	SavegameInformation::HeldSets sets;
	sets.Release();
	storage.QueryInterface(Platform::PropertySetStorageId, reinterpret_cast<void **>(&sets.Pointer));
	Check("held sets: one reference", storage.References == 1);
	sets.Release();
	Check("held sets: given back", storage.References == 0 && sets.Pointer != nullptr);
}

void TestRoundTrip()
{
	MemoryStorage storage;
	SavegameInformation info;
	Fill(info);
	Check("write: S_OK", info.Write(&storage) == 0);
	Check("write: the properties in order", storage.Summary.Order
		== std::vector<unsigned long>{2, 3, 9, 16, 12, 13, 10, 18, 4, 8, 100, 101, 102});
	// The first writer finds no set and creates it; every writer opens it.
	Check("write: created once, opened by each", storage.SetsCreated == 1 && storage.SetsOpened == 13
		&& storage.CreateClassNull && storage.CreateFlags == 0 && storage.CreateMode == 0x1012
		&& storage.OpenMode == 0x12 && storage.Summary.LastFirstId == 2);
	auto const & values = storage.Summary.Values;
	Check("write: the texts wide", values.at(2).Type == 0x1F && values.at(2).Text == u"Operation Tide"
		&& values.at(3).Text == u"Soviets" && values.at(18).Type == 0x1F && values.at(18).Text == u"gamemd.exe"
		&& values.at(4).Text == u"Commander" && values.at(8).Text == u"Commander");
	Check("write: the numbers VT_I4", values.at(9).Type == 3 && values.at(9).Long == 1 && values.at(16).Long == 0x12345
		&& values.at(100).Long == 7 && values.at(101).Long == 2 && values.at(102).Type == 3 && values.at(102).Long == 3);
	Check("write: the times VT_FILETIME", values.at(12).Type == 0x40 && values.at(12).FileTime[0] == 0x11
		&& values.at(13).FileTime[0] == 0x55 && values.at(10).FileTime[1] == 0x44);
	// Then the streams too, in the same order, each made without
	// STGM_CREATE and committed.
	Check("write: the streams in order", storage.Asked == AllNames && storage.Commits == 13);
	bool modes = true;
	for (unsigned long mode : storage.Modes) {
		modes = modes && mode == 0x12;
	}
	Check("write: the streams read-write, exclusive", modes);
	Check("write: a wide text with its terminator", storage.Bytes(u"Scenario Description") == WideBytes(u"Operation Tide")
		&& storage.Bytes(u"Player Name") == WideBytes(u"Commander") && storage.Bytes(u"Player Name2") == WideBytes(u"Commander")
		&& storage.Bytes(u"Executable Name") == WideBytes(u"gamemd.exe"));
	Check("write: a number in 4 bytes, a time in 8", storage.Bytes(u"Version") == LongBytes(1)
		&& storage.Bytes(u"GameType") == LongBytes(3) && storage.Bytes(u"Start Time").size() == 8
		&& storage.Bytes(u"Last Save Time")[0] == 0x55);
	Check("write: everything given back", storage.References == 0 && storage.Summary.References == 0
		&& storage.LiveStreams == 0);

	// Read back: from the property set (12 reads; Player Name2 is not
	// read), no stream opened.
	SavegameInformation back;
	back.SetUnknown190("kept");
	std::size_t const asked = storage.Asked.size();
	Check("read: S_OK", back.Read(&storage) == 0);
	Check("read: the summary", Matches(back) && std::strcmp(back.GetUnknown190(), "kept") == 0);
	Check("read: from the property set", storage.Summary.Reads == 12 && storage.Asked.size() == asked);
	Check("read: everything given back", storage.References == 0 && storage.Summary.References == 0);

	// A property the set lacks: cleared, the rest read.
	storage.Summary.Values.erase(9);
	SavegameInformation lacking;
	lacking.SetVersion(5);
	Check("read, a property missing: S_OK", lacking.Read(&storage) == 0);
	Check("read, a property missing: cleared", lacking.GetVersion() == 0 && lacking.GetInternalVersion() == 0x12345);
	// A property of another type is not taken.
	storage.Summary.Values[100].Type = 0x1F;
	SavegameInformation other;
	other.Read(&storage);
	Check("read, another type: 0", other.GetScenarioNumber() == 0 && other.GetCampaign() == 2);

	// Writing again into the same storage: the property set is replaced
	// value by value, but the first stream is there already (no
	// STGM_CREATE): STG_E_FILEALREADYEXISTS.
	Check("write again: the stream is there", info.Write(&storage) == Platform::StorageFileAlreadyExists
		&& storage.References == 0 && storage.LiveStreams == 0);
	Check("no storage: E_POINTER", info.Write(nullptr) == Platform::StoragePointer
		&& back.Read(nullptr) == Platform::StoragePointer);
}

void TestStreamsOnly()
{
	MemoryStorage storage;
	storage.HasPropertySets = false;
	SavegameInformation info;
	Fill(info);
	Check("streams only: S_OK", info.Write(&storage) == 0);
	Check("streams only: no property set", storage.SetsCreated == 0 && storage.SetsOpened == 0
		&& storage.Summary.Values.empty() && storage.Asked == AllNames);

	storage.Asked.clear();
	storage.Modes.clear();
	SavegameInformation back;
	Check("streams only: read", back.Read(&storage) == 0 && Matches(back));
	std::vector<std::u16string> readNames = AllNames;
	readNames.erase(readNames.begin() + 9); // Player Name2 is not read
	Check("streams only: the streams read in order", storage.Asked == readNames);
	bool modes = true;
	for (unsigned long mode : storage.Modes) {
		modes = modes && mode == 0x10;
	}
	Check("streams only: read, exclusive", modes && storage.LiveStreams == 0 && storage.References == 0);

	// A stream missing: the error; what was read before kept, the number
	// asked for cleared, the rest untouched.
	storage.Streams.erase(u"Campaign");
	SavegameInformation part;
	part.SetCampaign(9);
	part.SetGameType(8);
	Check("streams only, one missing: its error", part.Read(&storage) == Platform::StorageFileNotFound);
	Check("streams only, one missing: the fields", part.GetScenarioNumber() == 7 && part.GetCampaign() == 0
		&& part.GetGameType() == 8 && SameWide(part.GetPlayerHouse(), u"Soviets"));
	Check("streams only, one missing: given back", storage.LiveStreams == 0 && storage.References == 0);

	// Property sets without the summary: the description is not there, so
	// the streams are read; the property sets are held until the end.
	MemoryStorage both;
	both.HasPropertySets = false;
	info.Write(&both);
	both.HasPropertySets = true;
	SavegameInformation fallback;
	Check("no summary: from the streams", fallback.Read(&both) == 0 && Matches(fallback) && both.SetsOpened == 1
		&& both.References == 0);
}

void TestWriteFailures()
{
	// A property that cannot be written: its HRESULT, nothing after it,
	// no stream.
	MemoryStorage storage;
	storage.Summary.FailId = 13;
	SavegameInformation info;
	Fill(info);
	Check("property fails: its error", info.Write(&storage) == storage.Summary.FailWith);
	Check("property fails: the ones before only", storage.Summary.Order == std::vector<unsigned long>{2, 3, 9, 16, 12}
		&& storage.Asked.empty() && storage.References == 0 && storage.Summary.References == 0);

	// A stream that cannot be made: its HRESULT, the streams before it
	// written.
	MemoryStorage streams;
	streams.CreateFailures[u"Play Time"] = static_cast<long>(0x80030070u); // STG_E_MEDIUMFULL
	Check("stream fails: its error", info.Write(&streams) == static_cast<long>(0x80030070u));
	Check("stream fails: the ones before", streams.Has(u"Last Save Time") && !streams.Has(u"Play Time")
		&& !streams.Has(u"Executable Name") && streams.References == 0 && streams.LiveStreams == 0);
}

void TestLongTexts()
{
	// A description of 130 units in the property set: wcsncpy takes 128,
	// unterminated; the copy (with the cleared buffer, FIX
	// SavegameReadBuffersCleared) ends there, its terminator in the house's
	// first unit, which the house then covers. The default build reads on
	// into what the stack held, so it gets 100 units there.
	MemoryStorage storage;
	SavegameInformation info;
	Fill(info);
	info.Write(&storage);
	storage.Summary.Values[2].Text = std::u16string(Fixes::Enabled ? 130 : 100, u'A');
	// A house of 100 units runs past its 64 into the campaign, the
	// scenario number and unknown_190 (read later or never).
	std::u16string house(100, u'B');
	house[68] = u'C'; // (0x190 - 0x108) / 2: the first unit over unknown_190
	storage.Summary.Values[3].Text = house;
	// A player's name of 100 bytes runs past its 64 into the executable's
	// name, read before it.
	std::u16string name;
	for (int i = 0; i < 100; ++i) {
		name += static_cast<char16_t>(u'a' + i % 26);
	}
	storage.Summary.Values[4].Text = name;
	SavegameInformation back;
	back.SetUnknown190("xyz");
	Check("long texts: read", back.Read(&storage) == 0);
	if constexpr (Fixes::Enabled) {
		Check("long description: 128 units, no terminator in the field", back.ScenarioDescription[0] == u'A'
			&& back.ScenarioDescription[127] == u'A');
	} else {
		Check("description of 100 units", back.ScenarioDescription[99] == u'A' && back.ScenarioDescription[100] == 0);
	}
	Check("long house: its 100 units from the field on", back.PlayerHouse[0] == u'B' && back.PlayerHouse[63] == u'B');
	Check("long house: over unknown_190", static_cast<unsigned char>(back.unknown_190[0]) == u'C'
		&& back.unknown_190[1] == 0 && back.unknown_190[2] == 'B');
	Check("long house: the numbers read after it", back.GetCampaign() == 2 && back.GetScenarioNumber() == 7);
	// Bytes 64 to 99 of the name ('m' + ...) then its terminator.
	std::string const tail = std::string(name.begin() + 64, name.end());
	Check("long name: its tail in the executable's name", std::strcmp(back.GetExecutableName(), tail.c_str()) == 0
		&& back.PlayerName[0] == 'a' && back.PlayerName[63] == static_cast<char>('a' + 63 % 26));

	// The stream readers (FIX SavegameStreamTextBound): a wide text stops
	// at 255 units, a narrow one at 127 units, narrowed into 127 bytes: too
	// many for the terminator, so the 127 written are ended by the
	// caller's cleared buffer. The default build reads on past the buffers.
	MemoryStorage streams;
	if constexpr (Fixes::Enabled) {
		streams.Streams[u"Scenario Description"] = std::vector<unsigned char>(600, 'D');
		WideChar wide[0x100] = {};
		Check("wide stream: read", SavegameInformation::ReadWideStream(&streams, 2, wide) == 0);
		Check("wide stream: 255 units", wide[254] == 0x4444 && wide[255] == 0);
		streams.Streams[u"Player Name"] = std::vector<unsigned char>(400, 'E');
		char text[0x100] = {};
		Check("narrow stream: read", SavegameInformation::ReadTextStream(&streams, 4, text) == 0);
		Check("narrow stream: 127 bytes", std::strlen(text) == 127 && static_cast<unsigned char>(text[0]) == 0x45);
	}
	// A text that ends with the stream: the unit past the end is left as
	// it was (here the earlier text's).
	streams.Streams[u"Player House"] = WideBytes(u"XY");
	streams.Streams[u"Player House"].resize(4); // no terminator
	WideChar stale[0x100] = {u'1', u'2', u'3', u'4', 0};
	SavegameInformation::ReadWideStream(&streams, 3, stale);
	Check("wide stream, cut short: the stale units after it", SameWide(stale, u"XY34"));
	Check("stream readers: given back", streams.LiveStreams == 0);

	// A missing stream: its error, the result cleared.
	int number = 5;
	Check("number stream missing: error, cleared", SavegameInformation::ReadLongStream(&streams, 102, &number)
		== Platform::StorageFileNotFound && number == 0);

	// The narrow writers widen into 128 units: a longer text is cut there
	// (FIX SavegameWidenedTextEnd; the default build hands on the
	// unterminated units).
	if constexpr (Fixes::Enabled) {
		MemoryStorage cut;
		std::string const longText(200, 'F');
		Check("narrow writer: written", SavegameInformation::WriteTextStream(&cut, 0x12, longText.c_str()) == 0
			&& cut.Bytes(u"Executable Name").size() == 129 * 2 && cut.Bytes(u"Executable Name")[254] == 'F'
			&& cut.Bytes(u"Executable Name")[256] == 0);
		Check("narrow property writer: cut", SavegameInformation::WriteTextProperty(&cut, 0x12, longText.c_str()) == 0
			&& cut.Summary.Values[18].Text == std::u16string(128, u'F'));
	}
}

void TestPropertyHelpers()
{
	MemoryStorage storage;
	// A reader without the set: its error, the result cleared.
	int number = 3;
	unsigned time[2] = {1, 2};
	WideChar wide[0x100] = {u'q', 0};
	char text[0x100] = {'q', 0};
	Check("readers without a set", SavegameInformation::ReadLongProperty(&storage, 9, &number)
		== Platform::StorageFileNotFound && number == 0
		&& SavegameInformation::ReadTimeProperty(&storage, 12, time) == Platform::StorageFileNotFound
		&& time[0] == 0 && time[1] == 0
		&& SavegameInformation::ReadWideProperty(&storage, 2, wide) == Platform::StorageFileNotFound && wide[0] == 0
		&& SavegameInformation::ReadTextProperty(&storage, 4, text) == Platform::StorageFileNotFound && text[0] == 0);
	Check("readers do not create", storage.SetsCreated == 0);
	// A writer creates it; a reader of a missing property answers S_FALSE.
	unsigned const when[2] = {7, 8};
	Check("time writer", SavegameInformation::WriteTimeProperty(&storage, 12, when) == 0 && storage.SetsCreated == 1);
	Check("time reader", SavegameInformation::ReadTimeProperty(&storage, 12, time) == 0 && time[0] == 7 && time[1] == 8);
	Check("missing: S_FALSE", SavegameInformation::ReadLongProperty(&storage, 9, &number) == Platform::StorageFalse
		&& number == 0);
	Check("long writer and reader", SavegameInformation::WriteLongProperty(&storage, 9, -4) == 0
		&& SavegameInformation::ReadLongProperty(&storage, 9, &number) == 0 && number == -4);
	Check("wide writer and reader", SavegameInformation::WriteWideProperty(&storage, 3, u"Allies") == 0
		&& SavegameInformation::ReadWideProperty(&storage, 3, wide) == 0 && SameWide(wide, u"Allies"));
	Check("narrow writer and reader", SavegameInformation::WriteTextProperty(&storage, 4, "Name") == 0
		&& SavegameInformation::ReadTextProperty(&storage, 4, text) == 0 && std::strcmp(text, "Name") == 0);
	Check("helpers give back", storage.Summary.References == 0 && storage.SetsCreated == 1);

	// The stream helpers: a number and a time.
	Check("long stream", SavegameInformation::WriteLongStream(&storage, 100, 42) == 0
		&& SavegameInformation::ReadLongStream(&storage, 100, &number) == 0 && number == 42);
	Check("time stream", SavegameInformation::WriteTimeStream(&storage, 10, when) == 0
		&& storage.Bytes(u"Play Time").size() == 8 && storage.Bytes(u"Play Time")[4] == 8);
	Check("wide stream", SavegameInformation::WriteWideStream(&storage, 2, u"Tide") == 0
		&& SavegameInformation::ReadWideStream(&storage, 2, wide) == 0 && SameWide(wide, u"Tide"));
	Check("narrow stream", SavegameInformation::WriteTextStream(&storage, 4, "Abc") == 0
		&& SavegameInformation::ReadTextStream(&storage, 4, text) == 0 && std::strcmp(text, "Abc") == 0);
	Check("stream helpers give back", storage.LiveStreams == 0 && storage.Commits == 4);
}

MemoryStorage * fileStorage = nullptr;
std::u16string openedName;
unsigned long openedMode = 0;
int opens = 0;

long OpenFile(WideChar const * name, unsigned long mode, Platform::Storage ** out)
{
	++opens;
	openedName = name;
	openedMode = mode;
	*out = nullptr;
	if (fileStorage == nullptr || openedName != u"SAVE0001.SAV") {
		return Platform::StorageFileNotFound;
	}
	fileStorage->AddRef();
	*out = fileStorage;
	return Platform::StorageOk;
}

void TestReadFromFile()
{
	MemoryStorage storage;
	SavegameInformation info;
	Fill(info);
	info.Write(&storage);
	fileStorage = &storage;
	Platform::StgOpenStorageHandler = &OpenFile;

	SavegameInformation read;
	Check("file: read", SavegameInformation::ReadFromFile("SAVE0001.SAV", &read) && Matches(read));
	Check("file: opened read-write, exclusive", opens == 1 && openedName == u"SAVE0001.SAV" && openedMode == 0x12
		&& storage.References == 0);
	SavegameInformation none;
	Check("file: no such file", !SavegameInformation::ReadFromFile("SAVE0002.SAV", &none) && opens == 2);
	// A name of 64 bytes does not fit the 64 units: nothing opened (FIX
	// ReadFromFileNameBound; the default build opens the unterminated
	// units).
	int opened = 2;
	if constexpr (Fixes::Enabled) {
		std::string const longName(64, 'S');
		Check("file: a name too long", !SavegameInformation::ReadFromFile(longName.c_str(), &none) && opens == 2);
	}
	std::string const fits(63, 'S');
	SavegameInformation::ReadFromFile(fits.c_str(), &none);
	Check("file: 63 bytes fit", opens == ++opened && openedName.size() == 63);
	// A file whose summary cannot be read: false, the storage let go.
	MemoryStorage empty;
	empty.HasPropertySets = false;
	fileStorage = &empty;
	Check("file: unreadable", !SavegameInformation::ReadFromFile("SAVE0001.SAV", &none) && empty.References == 0);

	Platform::StgOpenStorageHandler = nullptr;
	fileStorage = nullptr;
	Check("file: no files without a handler", !SavegameInformation::ReadFromFile("SAVE0001.SAV", &none));
}

} // namespace

int main()
{
	TestNames();
	TestHeld();
	TestRoundTrip();
	TestStreamsOnly();
	TestWriteFailures();
	TestLongTexts();
	TestPropertyHelpers();
	TestReadFromFile();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w15u_savegameinfo: all passed\n");
	return 0;
}
