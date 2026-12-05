// The saved game's summary in its structured storage (wave 15b, upper
// range): SavegameInformation::Write and Read, their property and stream
// helpers, the stream names and the file reader. See
// scenario/savegameinformation.h; the storage is platform/storage.h.
#include "scenario/savegameinformation.h"

#include "platform/ime.h"
#include "platform/storage.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"

#include <cstddef>
#include <cstring>

using Platform::PropertySetStorage;
using Platform::PropertySpec;
using Platform::PropertyStorage;
using Platform::PropertyVariant;
using Platform::Storage;
using Platform::StorageStream;

namespace {
bool Failed(long result)
{
	return Platform::Storage_Failed(result);
}

// The inline _com_ptr_t operator-> each helper below goes through before
// it calls the stream or property set: as HeldStream::Get (0x683030), an
// empty holder raises the COM error (see FIX SavegameEmptyHolder). True
// when the interface is there.
bool Held(void const * pointer)
{
	if (pointer != nullptr) {
		return true;
	}
	if constexpr (!Fixes::Enabled) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return false;
}
} // namespace

namespace {

struct StreamNameEntry
{
	int Id;
	WideChar const * Name;
};

// 0x83D658 to 0x83D6C0: thirteen (id, name) pairs; the names are at
// 0x83D6C0 to 0x83D7F8.
StreamNameEntry const StreamNames[13] = {
	{2, u"Scenario Description"},
	{3, u"Player House"},
	{9, u"Version"},
	{0x10, u"Internal Version"},
	{0xC, u"Start Time"},
	{0xD, u"Last Save Time"},
	{0xA, u"Play Time"},
	{0x12, u"Executable Name"},
	{4, u"Player Name"},
	{8, u"Player Name2"},
	{100, u"Scenario Number"},
	{101, u"Campaign"},
	{102, u"GameType"},
};

constexpr unsigned long OpenMode = Platform::StorageReadWrite | Platform::StorageShareExclusive;   // 0x12
constexpr unsigned long CreateMode = OpenMode | Platform::StorageCreate;                            // 0x1012
constexpr unsigned long ReadMode = Platform::StorageRead | Platform::StorageShareExclusive;         // 0x10
constexpr unsigned long FirstUsableId = 2;                                                          // PID_FIRST_USABLE

// wcslen (0x7CA405).
std::size_t WideLength(WideChar const * text)
{
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcsncpy (0x7CA422): at most `count` units, the rest of the count filled
// with zeros when the text is shorter.
void WideCopyN(WideChar * dest, WideChar const * source, int count)
{
	int i = 0;
	for (; i < count && source[i] != 0; ++i) {
		dest[i] = source[i];
	}
	for (; i < count; ++i) {
		dest[i] = 0;
	}
}

// wcscpy (0x7CA489) of `text` to the field at `offset` of `info`, into the
// object's bytes: a text longer than the field runs on into the fields
// after it, as in the original (never past the object: Read's texts are at
// most 255 units and its last wide field ends 0x2EC bytes before the end).
void CopyWideInto(SavegameInformation * info, std::size_t offset, WideChar const * text)
{
	unsigned char * const bytes = reinterpret_cast<unsigned char *>(info) + offset;
	std::size_t i = 0;
	do {
		std::memcpy(bytes + i * sizeof(WideChar), &text[i], sizeof(WideChar));
	} while (text[i++] != 0);
}

// strcpy (inline, rep movs) of `text` to the field at `offset` of `info`,
// the same way (at most 255 bytes; the last narrow field ends 0x120 bytes
// before the end).
void CopyTextInto(SavegameInformation * info, std::size_t offset, char const * text)
{
	std::size_t const length = std::strlen(text) + 1;
	std::memcpy(reinterpret_cast<unsigned char *>(info) + offset, text, length);
}

// The summary property set opened for writing (read and write, exclusive);
// created (STGM_CREATE, no class id, default flags) when it cannot be
// opened. The first half of each property writer, the same inline in each.
long OpenSummaryToWrite(PropertySetStorage * sets, PropertyStorage ** set)
{
	*set = nullptr;
	if (!Failed(sets->Open(Platform::SummaryInformationId, OpenMode, set))) { // +0x10
		return Platform::StorageOk;
	}
	if (*set != nullptr) {
		(*set)->Release(); // +0x08
	}
	*set = nullptr;
	long const created = sets->Create(Platform::SummaryInformationId, nullptr, 0, CreateMode, set); // +0x0C
	if (Failed(created) && *set != nullptr) {
		(*set)->Release();
	}
	return created;
}

// The second half of each property writer: `value` written under `id`, the
// set let go.
long WriteProperty(PropertyStorage * set, int id, PropertyVariant const & value)
{
	if (!Held(set)) {
		return Platform::StoragePointer; // (see FIX SavegameEmptyHolder)
	}
	PropertySpec const spec{1, static_cast<unsigned long>(id)}; // PRSPEC_PROPID
	long const written = set->WriteMultiple(1, &spec, &value, FirstUsableId); // +0x10
	set->Release();
	return written;
}

// The first half of each property reader: the summary property set opened
// (read and write, exclusive) and property `id` read into `value`. On a
// failure the set is let go and the HRESULT answered; otherwise the set is
// left to the caller (*set).
long ReadProperty(PropertySetStorage * sets, int id, PropertyStorage ** set, PropertyVariant * value)
{
	*set = nullptr;
	long const opened = sets->Open(Platform::SummaryInformationId, OpenMode, set); // +0x10
	if (Failed(opened)) {
		if (*set != nullptr) {
			(*set)->Release();
		}
		*set = nullptr;
		return opened;
	}
	if (!Held(*set)) {
		return Platform::StoragePointer; // (see FIX SavegameEmptyHolder)
	}
	PropertySpec const spec{1, static_cast<unsigned long>(id)};
	long const read = (*set)->ReadMultiple(1, &spec, value); // +0x0C
	if (Failed(read)) {
		(*set)->Release();
		*set = nullptr;
	}
	return read;
}

// Each stream writer: the stream named after `id` created (read and write,
// exclusive), `count` bytes of `data` written, committed and let go.
long WriteStream(Storage * storage, int id, void const * data, unsigned long count)
{
	StorageStream * stream = nullptr;
	long result = storage->CreateStream(SavegameInformation::StreamName(id), OpenMode, 0, 0, &stream); // +0x0C
	if (Failed(result)) {
		if (stream != nullptr) {
			stream->Release();
		}
		return result;
	}
	if (!Held(stream)) {
		return Platform::StoragePointer; // (see FIX SavegameEmptyHolder)
	}
	result = stream->Write(data, count, nullptr); // +0x10
	if (!Failed(result)) {
		result = stream->Commit(0); // +0x20
	}
	stream->Release();
	return result;
}

// Opens the stream named after `id` for reading (exclusive). On a failure
// the stream is let go and null left in *stream.
long OpenStreamToRead(Storage * storage, int id, StorageStream ** stream)
{
	*stream = nullptr;
	long const opened = storage->OpenStream(SavegameInformation::StreamName(id), nullptr, ReadMode, 0, stream); // +0x10
	if (Failed(opened) && *stream != nullptr) {
		(*stream)->Release();
		*stream = nullptr;
	}
	return opened;
}

// Reads a text unit by unit into `text` up to its terminator (each unit a
// Read of 2 bytes, +0x0C), on past the `capacity` units of the buffer when
// there is none (see FIX SavegameStreamTextBound). A unit past the end of
// the stream is left as it was.
long ReadUnits(StorageStream * stream, WideChar * text, int capacity)
{
	long read = Platform::StorageOk;
	for (int i = 0;; ++i) {
		if constexpr (Fixes::Enabled) {
			if (i == capacity - 1) {
				text[i] = 0;
				break;
			}
		}
		read = stream->Read(&text[i], sizeof(WideChar), nullptr);
		if (Failed(read) || text[i] == 0) {
			break;
		}
	}
	return read;
}

// Read's inline reader of a number or a time: `size` bytes of the stream
// named after `id` into `field` (cleared first), the held stream let go.
long ReadFixedStream(Storage * storage, int id, void * field, unsigned long size)
{
	std::memset(field, 0, size);
	SavegameInformation::HeldStream held;
	held.Release(); // 0x683060, holding nothing yet
	held.Pointer = nullptr;
	long result = storage->OpenStream(SavegameInformation::StreamName(id), nullptr, ReadMode, 0, &held.Pointer); // +0x10
	if (!Failed(result)) {
		StorageStream * const stream = held.Get(); // 0x683030 (inline for ids 13 and 10; see FIX SavegameEmptyHolder)
		result = stream != nullptr ? stream->Read(field, size, nullptr) : Platform::StoragePointer;
	}
	held.Release(); // 0x683060
	return result;
}

} // namespace

// gamemd 0x683000 SavegameInformation::StreamName(int) (?)
WideChar const * SavegameInformation::StreamName(int id)
{
	for (StreamNameEntry const & entry : StreamNames) {
		if (entry.Id == id) {
			return entry.Name;
		}
	}
	return nullptr;
}

// gamemd 0x683030 SavegameInformation::HeldStream::Get() const (?)
Platform::StorageStream * SavegameInformation::HeldStream::Get() const
{
	// FIX SavegameEmptyHolder: the executable raises a COM error (0x7DC720
	// with E_POINTER, which nothing catches) when a storage answers success
	// without the stream or property set (here and inline in each property
	// and stream helper); this answers null here and E_POINTER from the
	// helpers instead.
	if constexpr (!Fixes::Enabled) {
		if (Pointer == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
	}
	return Pointer;
}

// gamemd 0x683060 SavegameInformation::HeldStream::Release() (?)
void SavegameInformation::HeldStream::Release()
{
	if (Pointer != nullptr) {
		Pointer->Release(); // +0x08
	}
}

// gamemd 0x683050 SavegameInformation::HeldSets::Release() (?)
void SavegameInformation::HeldSets::Release()
{
	if (Pointer != nullptr) {
		Pointer->Release(); // +0x08
	}
}

// gamemd 0x6829A0 SavegameInformation::WriteWideProperty(IPropertySetStorage*, unsigned, wchar_t const*) (?)
long SavegameInformation::WriteWideProperty(PropertySetStorage * sets, int id, WideChar const * text)
{
	PropertyStorage * set = nullptr;
	long const opened = OpenSummaryToWrite(sets, &set);
	if (Failed(opened)) {
		return opened;
	}
	PropertyVariant value;
	value.Type = Platform::PropertyWideText; // VT_LPWSTR
	value.Value.WideText = text;
	return WriteProperty(set, id, value);
}

// gamemd 0x682880 SavegameInformation::WriteTextProperty(IPropertySetStorage*, unsigned, char const*) (?)
long SavegameInformation::WriteTextProperty(PropertySetStorage * sets, int id, char const * text)
{
	// MultiByteToWideChar (0x7E11C4) into 128 units, before the set is
	// opened.
	// FIX SavegameWidenedTextEnd: the executable's 128 units are not
	// cleared and a text of 128 bytes or more leaves them unterminated, so
	// the property takes what the stack held after them; this ends the
	// text after the 128 units with one more unit, always 0.
	WideChar wide[Fixes::Enabled ? 0x80 + 1 : 0x80];
	if constexpr (Fixes::Enabled) {
		wide[0x80] = 0;
	}
	Platform::Multi_Byte_To_Wide(text, -1, wide, 0x80);
	PropertyStorage * set = nullptr;
	long const opened = OpenSummaryToWrite(sets, &set);
	if (Failed(opened)) {
		return opened;
	}
	PropertyVariant value;
	value.Type = Platform::PropertyWideText;
	value.Value.WideText = wide;
	return WriteProperty(set, id, value);
}

// gamemd 0x682B80 SavegameInformation::WriteLongProperty(IPropertySetStorage*, unsigned, int) (?)
long SavegameInformation::WriteLongProperty(PropertySetStorage * sets, int id, int number)
{
	PropertyStorage * set = nullptr;
	long const opened = OpenSummaryToWrite(sets, &set);
	if (Failed(opened)) {
		return opened;
	}
	PropertyVariant value;
	value.Type = Platform::PropertyLong; // VT_I4
	value.Value.Long = number;
	return WriteProperty(set, id, value);
}

// gamemd 0x682F00 SavegameInformation::WriteTimeProperty(IPropertySetStorage*, unsigned, FILETIME const*) (?)
long SavegameInformation::WriteTimeProperty(PropertySetStorage * sets, int id, unsigned const * time)
{
	PropertyStorage * set = nullptr;
	long const opened = OpenSummaryToWrite(sets, &set);
	if (Failed(opened)) {
		return opened;
	}
	PropertyVariant value;
	value.Type = Platform::PropertyFileTime; // VT_FILETIME
	value.Value.FileTime[0] = time[0];
	value.Value.FileTime[1] = time[1];
	return WriteProperty(set, id, value);
}

// gamemd 0x6823D0 SavegameInformation::ReadWideProperty(IPropertySetStorage*, unsigned, wchar_t*) (?)
long SavegameInformation::ReadWideProperty(PropertySetStorage * sets, int id, WideChar * text)
{
	text[0] = 0;
	PropertyStorage * set = nullptr;
	PropertyVariant value;
	long const read = ReadProperty(sets, id, &set, &value);
	if (Failed(read) || set == nullptr) {
		return read;
	}
	if (value.Type == Platform::PropertyWideText) {
		WideCopyN(text, value.Value.WideText, 0x80); // 0x7CA422
	}
	set->Release();
	return read;
}

// gamemd 0x6822F0 SavegameInformation::ReadTextProperty(IPropertySetStorage*, unsigned, char*) (?)
long SavegameInformation::ReadTextProperty(PropertySetStorage * sets, int id, char * text)
{
	text[0] = 0;
	PropertyStorage * set = nullptr;
	PropertyVariant value;
	long const read = ReadProperty(sets, id, &set, &value);
	if (Failed(read) || set == nullptr) {
		return read;
	}
	if (value.Type == Platform::PropertyWideText) {
		Platform::Wide_To_Multi_Byte(value.Value.WideText, -1, text, 0x80); // 0x7E124C
	}
	set->Release();
	return read;
}

// gamemd 0x682570 SavegameInformation::ReadLongProperty(IPropertySetStorage*, unsigned, int*) (?)
long SavegameInformation::ReadLongProperty(PropertySetStorage * sets, int id, int * number)
{
	*number = 0;
	PropertyStorage * set = nullptr;
	PropertyVariant value;
	long const read = ReadProperty(sets, id, &set, &value);
	if (Failed(read) || set == nullptr) {
		return read;
	}
	if (value.Type == Platform::PropertyLong) {
		*number = value.Value.Long;
	}
	set->Release();
	return read;
}

// gamemd 0x682D30 SavegameInformation::ReadTimeProperty(IPropertySetStorage*, unsigned, FILETIME*) (?)
long SavegameInformation::ReadTimeProperty(PropertySetStorage * sets, int id, unsigned * time)
{
	time[0] = 0;
	time[1] = 0;
	PropertyStorage * set = nullptr;
	PropertyVariant value;
	long const read = ReadProperty(sets, id, &set, &value);
	if (Failed(read) || set == nullptr) {
		return read;
	}
	if (value.Type == Platform::PropertyFileTime) {
		time[0] = value.Value.FileTime[0];
		time[1] = value.Value.FileTime[1];
	}
	set->Release();
	return read;
}

// gamemd 0x682780 SavegameInformation::WriteWideStream(IStorage*, unsigned, wchar_t const*) (?)
long SavegameInformation::WriteWideStream(Storage * storage, int id, WideChar const * text)
{
	// The text and its terminator: (wcslen + 1) * 2 bytes.
	return WriteStream(storage, id, text, static_cast<unsigned long>((WideLength(text) + 1) * sizeof(WideChar)));
}

// gamemd 0x682640 SavegameInformation::WriteTextStream(IStorage*, unsigned, char const*) (?)
long SavegameInformation::WriteTextStream(Storage * storage, int id, char const * text)
{
	// Widened first (MultiByteToWideChar into 128 units; FIX
	// SavegameWidenedTextEnd (as above) adds the unit that ends it).
	WideChar wide[Fixes::Enabled ? 0x80 + 1 : 0x80];
	if constexpr (Fixes::Enabled) {
		wide[0x80] = 0;
	}
	Platform::Multi_Byte_To_Wide(text, -1, wide, 0x80);
	return WriteStream(storage, id, wide, static_cast<unsigned long>((WideLength(wide) + 1) * sizeof(WideChar)));
}

// gamemd 0x682A90 SavegameInformation::WriteLongStream(IStorage*, unsigned, int) (?)
long SavegameInformation::WriteLongStream(Storage * storage, int id, int number)
{
	return WriteStream(storage, id, &number, sizeof(number));
}

// gamemd 0x682E10 SavegameInformation::WriteTimeStream(IStorage*, unsigned, FILETIME const*) (?)
long SavegameInformation::WriteTimeStream(Storage * storage, int id, unsigned const * time)
{
	return WriteStream(storage, id, time, 8);
}

// gamemd 0x682240 SavegameInformation::ReadWideStream(IStorage*, unsigned, wchar_t*) (?)
long SavegameInformation::ReadWideStream(Storage * storage, int id, WideChar * text)
{
	text[0] = 0;
	StorageStream * stream = nullptr;
	long const opened = OpenStreamToRead(storage, id, &stream);
	if (Failed(opened)) {
		return opened;
	}
	if (!Held(stream)) {
		return Platform::StoragePointer; // (see FIX SavegameEmptyHolder)
	}
	// FIX SavegameStreamTextBound: the executable reads unit by unit until
	// it meets a zero unit, on past its buffer when the stream holds none
	// (the caller's 256 units here, its own 128 in ReadTextStream); this
	// stops one unit short of the buffer's end and makes that unit 0.
	long const read = ReadUnits(stream, text, 0x100); // Read's 256-unit buffer
	stream->Release();
	return read;
}

// gamemd 0x682150 SavegameInformation::ReadTextStream(IStorage*, unsigned, char*) (?)
long SavegameInformation::ReadTextStream(Storage * storage, int id, char * text)
{
	text[0] = 0;
	StorageStream * stream = nullptr;
	long const opened = OpenStreamToRead(storage, id, &stream);
	if (Failed(opened)) {
		return opened;
	}
	if (!Held(stream)) {
		return Platform::StoragePointer; // (see FIX SavegameEmptyHolder)
	}
	// Its own 128 units, what the stack held (a unit past the end of the
	// stream stays so), read as in ReadWideStream (see FIX
	// SavegameStreamTextBound).
	// FIX SavegameTextStreamCleared: the executable's 128 units are not
	// cleared, so a text the stream ends before its terminator is narrowed
	// with what the stack held; this clears them first.
	WideChar wide[0x80];
	if constexpr (Fixes::Enabled) {
		std::memset(wide, 0, sizeof(wide));
	}
	long const read = ReadUnits(stream, wide, 0x80);
	if (!Failed(read)) {
		Platform::Wide_To_Multi_Byte(wide, -1, text, 0x7F); // 0x7E124C; 127 bytes (the property reader's 128)
	}
	stream->Release();
	return read;
}

// gamemd 0x6824B0 SavegameInformation::ReadLongStream(IStorage*, unsigned, int*) (?)
long SavegameInformation::ReadLongStream(Storage * storage, int id, int * number)
{
	*number = 0;
	StorageStream * stream = nullptr;
	long const opened = OpenStreamToRead(storage, id, &stream);
	if (Failed(opened)) {
		return opened;
	}
	if (!Held(stream)) {
		return Platform::StoragePointer; // (see FIX SavegameEmptyHolder)
	}
	long const read = stream->Read(number, 4, nullptr); // +0x0C
	stream->Release();
	return read;
}

// gamemd 0x682C70 SavegameInformation::ReadTimeStream(IStorage*, unsigned, FILETIME*) (?)
long SavegameInformation::ReadTimeStream(Storage * storage, int id, unsigned * time)
{
	time[0] = 0; // +0x00
	time[1] = 0; // +0x04
	HeldStream held; // the third argument's slot, null
	// StreamName in line (the table at 0x83D658).
	long result = storage->OpenStream(StreamName(id), nullptr, ReadMode, 0, &held.Pointer); // +0x10
	if (!Failed(result)) {
		StorageStream * const stream = held.Get(); // 0x683030 in line (see FIX SavegameEmptyHolder)
		result = stream != nullptr ? stream->Read(time, 8, nullptr) : Platform::StoragePointer; // +0x0C
	}
	held.Release(); // 0x683060 in line
	return result;
}

// gamemd 0x6812E0 SavegameInformation::Write(IStorage*)
long SavegameInformation::Write(Storage * storage)
{
	if (storage == nullptr) {
		return Platform::StoragePointer;
	}
	HeldSets sets;
	long result = storage->QueryInterface(Platform::PropertySetStorageId, reinterpret_cast<void **>(&sets.Pointer)); // +0x00
	// Each failure lets the property sets go (when there are any) and
	// answers its HRESULT.
	auto const failed = [&sets](long hr) {
		if (sets.Pointer != nullptr) {
			sets.Pointer->Release(); // +0x08, inline
		}
		return hr;
	};
	if (!Failed(result)) {
		PropertySetStorage * const set = sets.Pointer;
		if (Failed(result = WriteWideProperty(set, 2, ScenarioDescription))) return failed(result); // +0x008
		if (Failed(result = WriteWideProperty(set, 3, PlayerHouse))) return failed(result);         // +0x108
		if (Failed(result = WriteLongProperty(set, 9, Version))) return failed(result);             // +0x004
		if (Failed(result = WriteLongProperty(set, 0x10, InternalVersion))) return failed(result);  // +0x000
		if (Failed(result = WriteTimeProperty(set, 0xC, StartTime))) return failed(result);         // +0x3D8
		if (Failed(result = WriteTimeProperty(set, 0xD, LastSaveTime))) return failed(result);      // +0x3E8
		if (Failed(result = WriteTimeProperty(set, 0xA, PlayTime))) return failed(result);          // +0x3E0
		if (Failed(result = WriteTextProperty(set, 0x12, ExecutableName))) return failed(result);   // +0x2D4
		if (Failed(result = WriteTextProperty(set, 4, PlayerName))) return failed(result);          // +0x294
		if (Failed(result = WriteTextProperty(set, 8, PlayerName))) return failed(result);          // +0x294 again
		if (Failed(result = WriteLongProperty(set, 100, ScenarioNumber))) return failed(result);    // +0x18C
		if (Failed(result = WriteLongProperty(set, 0x65, Campaign))) return failed(result);         // +0x188
		if (Failed(result = WriteLongProperty(set, 0x66, GameType))) return failed(result);         // +0x3F0
	}
	// With or without the property set, the streams too.
	if (Failed(result = WriteWideStream(storage, 2, ScenarioDescription))) return failed(result);
	if (Failed(result = WriteWideStream(storage, 3, PlayerHouse))) return failed(result);
	if (Failed(result = WriteLongStream(storage, 9, Version))) return failed(result);
	if (Failed(result = WriteLongStream(storage, 0x10, InternalVersion))) return failed(result);
	if (Failed(result = WriteTimeStream(storage, 0xC, StartTime))) return failed(result);
	if (Failed(result = WriteTimeStream(storage, 0xD, LastSaveTime))) return failed(result);
	if (Failed(result = WriteTimeStream(storage, 0xA, PlayTime))) return failed(result);
	if (Failed(result = WriteTextStream(storage, 0x12, ExecutableName))) return failed(result);
	if (Failed(result = WriteTextStream(storage, 4, PlayerName))) return failed(result);
	if (Failed(result = WriteTextStream(storage, 8, PlayerName))) return failed(result);
	if (Failed(result = WriteLongStream(storage, 100, ScenarioNumber))) return failed(result);
	if (Failed(result = WriteLongStream(storage, 0x65, Campaign))) return failed(result);
	if (Failed(result = WriteLongStream(storage, 0x66, GameType))) return failed(result);
	failed(0);
	return Platform::StorageOk;
}

// gamemd 0x681840 SavegameInformation::Read(IStorage*)
long SavegameInformation::Read(Storage * storage)
{
	if (storage == nullptr) {
		return Platform::StoragePointer;
	}
	HeldSets sets;
	// The two buffers (0x11C(esp), 256 units, and 0x1C(esp), 256 bytes),
	// what the stack held.
	// FIX SavegameReadBuffersCleared: the executable does not clear its two
	// buffers, so a text cut at 128 units (wcsncpy, WideCharToMultiByte)
	// is unterminated there and the copy into the summary takes what the
	// stack held after it; this clears them first, so the copy ends after
	// the 128 units.
	WideChar wide[0x100];
	char text[0x100];
	if constexpr (Fixes::Enabled) {
		std::memset(wide, 0, sizeof(wide));
		std::memset(text, 0, sizeof(text));
	}
	auto const failed = [&sets](long hr) {
		if (sets.Pointer != nullptr) {
			sets.Pointer->Release(); // +0x08, inline (0x683050 for the last two)
		}
		return hr;
	};
	long result = storage->QueryInterface(Platform::PropertySetStorageId, reinterpret_cast<void **>(&sets.Pointer)); // +0x00
	if (!Failed(result) && !Failed(ReadWideProperty(sets.Pointer, 2, wide))) {
		PropertySetStorage * const set = sets.Pointer;
		CopyWideInto(this, 0x8, wide); // ScenarioDescription; wcscpy 0x7CA489
		if (Failed(result = ReadWideProperty(set, 3, wide))) return failed(result);
		CopyWideInto(this, 0x108, wide); // PlayerHouse
		if (Failed(result = ReadLongProperty(set, 9, &Version))) return failed(result);
		if (Failed(result = ReadLongProperty(set, 0x10, &InternalVersion))) return failed(result);
		if (Failed(result = ReadTimeProperty(set, 0xC, StartTime))) return failed(result);
		if (Failed(result = ReadTimeProperty(set, 0xD, LastSaveTime))) return failed(result);
		if (Failed(result = ReadTimeProperty(set, 0xA, PlayTime))) return failed(result);
		if (Failed(result = ReadTextProperty(set, 0x12, text))) return failed(result);
		CopyTextInto(this, 0x2D4, text); // ExecutableName
		if (Failed(result = ReadTextProperty(set, 4, text))) return failed(result);
		CopyTextInto(this, 0x294, text); // PlayerName
		if (Failed(result = ReadLongProperty(set, 100, &ScenarioNumber))) return failed(result);
		if (Failed(result = ReadLongProperty(set, 0x65, &Campaign))) return failed(result);
		if (Failed(result = ReadLongProperty(set, 0x66, &GameType))) return failed(result);
		failed(0);
		return Platform::StorageOk;
	}
	// No property sets, or no description in them: the streams. The
	// property sets (when the storage has them) are held until the end.
	if (Failed(result = ReadWideStream(storage, 2, wide))) return failed(result);
	CopyWideInto(this, 0x8, wide);
	if (Failed(result = ReadWideStream(storage, 3, wide))) return failed(result);
	CopyWideInto(this, 0x108, wide);
	if (Failed(result = ReadFixedStream(storage, 9, &Version, 4))) return failed(result);
	if (Failed(result = ReadFixedStream(storage, 0x10, &InternalVersion, 4))) return failed(result);
	if (Failed(result = ReadFixedStream(storage, 0xC, StartTime, 8))) return failed(result);
	if (Failed(result = ReadFixedStream(storage, 0xD, LastSaveTime, 8))) return failed(result);
	if (Failed(result = ReadFixedStream(storage, 0xA, PlayTime, 8))) return failed(result);
	if (Failed(result = ReadTextStream(storage, 0x12, text))) return failed(result);
	CopyTextInto(this, 0x2D4, text);
	if (Failed(result = ReadTextStream(storage, 4, text))) return failed(result);
	CopyTextInto(this, 0x294, text);
	if (Failed(result = ReadFixedStream(storage, 100, &ScenarioNumber, 4))) return failed(result);
	if (Failed(result = ReadFixedStream(storage, 0x65, &Campaign, 4))) {
		sets.Release(); // 0x683050
		return result;
	}
	if (Failed(result = ReadLongStream(storage, 0x66, &GameType))) {
		sets.Release(); // 0x683050
		return result;
	}
	failed(0);
	return Platform::StorageOk;
}

// gamemd 0x67FD20 SavegameInformation::ReadFromFile(const char*, SavegameInformation*)
bool SavegameInformation::ReadFromFile(char const * fileName, SavegameInformation * info)
{
	Platform::Storage * storage = nullptr;
	WideChar name[0x40];
	int const widened = Platform::Multi_Byte_To_Wide(fileName, -1, name, 0x40); // 0x7E11C4
	// (The original lets a storage it holds go here: it holds none yet.)
	// FIX ReadFromFileNameBound: the executable opens the file whatever
	// the widening answers, so a name of 64 bytes or more goes to
	// StgOpenStorage as 64 unterminated units and what the stack held
	// after them; this opens nothing for such a name.
	if constexpr (Fixes::Enabled) {
		if (widened == 0) {
			return false;
		}
	}
	if (Failed(Platform::Stg_Open_Storage(name, OpenMode, &storage))) { // 0x7E15E4
		if (storage != nullptr) {
			storage->Release();
		}
		return false;
	}
	long const read = info->Read(storage);
	if (storage != nullptr) {
		storage->Release();
	}
	return !Failed(read);
}

// gamemd 0x67FDC0 SavegameInformation::DoNothing() (?)
void SavegameInformation::DoNothing()
{
}
