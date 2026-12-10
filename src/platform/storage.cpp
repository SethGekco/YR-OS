#include "platform/storage.h"

#include "platform/comsystem.h"

#include <chrono>
#include <cstddef>

namespace Platform {

ClassID const UnknownId{0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const StreamId{0x0000000C, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const PersistStreamId{0x00000109, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const PropertySetStorageId{0x0000013A, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const SummaryInformationId{0xF29F85E0, 0x4FF9, 0x1068, {0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9}};

#ifdef _WIN32
namespace {

// The adapters from the shim's interfaces (C++ member calls) to the
// system's (platform/comsystem.h): each holds one reference of the
// system's interface and counts its own; the last Release releases the
// system's. Asked for another of the shim's interfaces they answer as the
// shim's comments say.

// The id asked for is `id`: `*out` gets `self` with one more reference.
template <typename Self>
long Answer(Self * self, void * as, void ** out)
{
	*out = as;
	self->AddRef();
	return StorageOk;
}

class SystemStream final : public StorageStream
{
public:
	explicit SystemStream(void * stream) : Stream(stream) {}

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
	{
		if (out == nullptr) {
			return StoragePointer;
		}
		if (Platform_SameId(id, UnknownId)) {
			return Answer(this, static_cast<StorageUnknown *>(this), out);
		}
		if (Platform_SameId(id, StreamId)) {
			return Answer(this, static_cast<StorageStream *>(this), out);
		}
		*out = nullptr;
		return StorageNoInterface;
	}

	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		return ++References;
	}

	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		unsigned long const left = --References;
		if (left == 0) {
			ComSystem::Release(Stream);
			delete this;
		}
		return left;
	}

	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		return ComSystem::Stream_Read(Stream, buffer, count, read);
	}

	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		return ComSystem::Stream_Write(Stream, buffer, count, written);
	}

	long OPENYR_SYSTEM_CALL Seek(long long move, unsigned long origin, unsigned long long * position) override
	{
		return ComSystem::Stream_Seek(Stream, move, origin, position);
	}

	long OPENYR_SYSTEM_CALL SetSize(unsigned long long size) override
	{
		return ComSystem::Stream_Set_Size(Stream, size);
	}

	long OPENYR_SYSTEM_CALL CopyTo(StorageStream * target, unsigned long long count, unsigned long long * read,
		unsigned long long * written) override
	{
		if (SystemStream * const system = dynamic_cast<SystemStream *>(target)) {
			return ComSystem::Stream_Copy_To(Stream, system->Stream, count, read, written);
		}
		// Modelling: a stream of the game's own (no system stream) is
		// written through its Write, as the system's CopyTo would.
		unsigned long long moved = 0;
		unsigned long long put = 0;
		long result = StorageOk;
		unsigned char buffer[4096];
		while (moved < count) {
			unsigned long const ask = count - moved < sizeof buffer ? static_cast<unsigned long>(count - moved) : sizeof buffer;
			unsigned long got = 0;
			result = ComSystem::Stream_Read(Stream, buffer, ask, &got);
			if (Storage_Failed(result) || got == 0) {
				break;
			}
			moved += got;
			unsigned long wrote = 0;
			result = target->Write(buffer, got, &wrote);
			put += wrote;
			if (Storage_Failed(result)) {
				break;
			}
		}
		if (read != nullptr) {
			*read = moved;
		}
		if (written != nullptr) {
			*written = put;
		}
		return Storage_Failed(result) ? result : StorageOk;
	}

	long OPENYR_SYSTEM_CALL Commit(unsigned long flags) override
	{
		return ComSystem::Stream_Commit(Stream, flags);
	}

	long OPENYR_SYSTEM_CALL Revert() override
	{
		return ComSystem::Stream_Revert(Stream);
	}

	long OPENYR_SYSTEM_CALL LockRegion(unsigned long long offset, unsigned long long count, unsigned long kind) override
	{
		return ComSystem::Stream_Lock_Region(Stream, offset, count, kind);
	}

	long OPENYR_SYSTEM_CALL UnlockRegion(unsigned long long offset, unsigned long long count, unsigned long kind) override
	{
		return ComSystem::Stream_Unlock_Region(Stream, offset, count, kind);
	}

	long OPENYR_SYSTEM_CALL Stat(void * statistics, unsigned long flags) override
	{
		return ComSystem::Stream_Stat(Stream, statistics, flags);
	}

	long OPENYR_SYSTEM_CALL Clone(StorageStream ** out) override
	{
		void * clone = nullptr;
		long const result = ComSystem::Stream_Clone(Stream, &clone);
		*out = Storage_Failed(result) || clone == nullptr ? nullptr : new SystemStream(clone);
		return result;
	}

private:
	void * Stream;
	unsigned long References = 1;
};

// PROPSPEC and PROPVARIANT, field for field.
static_assert(sizeof(PropertySpec) == 8, "PropertySpec is a PROPSPEC");
static_assert(sizeof(PropertyVariant) == 16 && offsetof(PropertyVariant, Value) == 8, "PropertyVariant is a PROPVARIANT");

class SystemProperties final : public PropertyStorage
{
public:
	explicit SystemProperties(void * properties) : Properties(properties) {}

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
	{
		if (out == nullptr) {
			return StoragePointer;
		}
		if (Platform_SameId(id, UnknownId)) {
			return Answer(this, static_cast<StorageUnknown *>(this), out);
		}
		*out = nullptr;
		return StorageNoInterface;
	}

	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		return ++References;
	}

	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		unsigned long const left = --References;
		if (left == 0) {
			ComSystem::Release(Properties);
			delete this;
		}
		return left;
	}

	// A text read back is the system's copy, never freed (the original
	// leaks it too).
	long OPENYR_SYSTEM_CALL ReadMultiple(unsigned long count, PropertySpec const * specs, PropertyVariant * values) override
	{
		return ComSystem::Properties_Read(Properties, count, specs, values);
	}

	long OPENYR_SYSTEM_CALL WriteMultiple(unsigned long count, PropertySpec const * specs, PropertyVariant const * values,
		unsigned long firstId) override
	{
		return ComSystem::Properties_Write(Properties, count, specs, values, firstId);
	}

private:
	void * Properties;
	unsigned long References = 1;
};

class SystemPropertySets final : public PropertySetStorage
{
public:
	explicit SystemPropertySets(void * sets) : Sets(sets) {}

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
	{
		if (out == nullptr) {
			return StoragePointer;
		}
		if (Platform_SameId(id, UnknownId)) {
			return Answer(this, static_cast<StorageUnknown *>(this), out);
		}
		if (Platform_SameId(id, PropertySetStorageId)) {
			return Answer(this, static_cast<PropertySetStorage *>(this), out);
		}
		*out = nullptr;
		return StorageNoInterface;
	}

	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		return ++References;
	}

	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		unsigned long const left = --References;
		if (left == 0) {
			ComSystem::Release(Sets);
			delete this;
		}
		return left;
	}

	long OPENYR_SYSTEM_CALL Create(ClassID const & formatId, ClassID const * classId, unsigned long flags, unsigned long mode,
		PropertyStorage ** out) override
	{
		void * made = nullptr;
		long const result = ComSystem::Property_Sets_Create(Sets, formatId, classId, flags, mode, &made);
		*out = Storage_Failed(result) || made == nullptr ? nullptr : new SystemProperties(made);
		return result;
	}

	long OPENYR_SYSTEM_CALL Open(ClassID const & formatId, unsigned long mode, PropertyStorage ** out) override
	{
		void * opened = nullptr;
		long const result = ComSystem::Property_Sets_Open(Sets, formatId, mode, &opened);
		*out = Storage_Failed(result) || opened == nullptr ? nullptr : new SystemProperties(opened);
		return result;
	}

private:
	void * Sets;
	unsigned long References = 1;
};

class SystemStorage final : public Storage
{
public:
	explicit SystemStorage(void * storage) : Store(storage) {}

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
	{
		if (out == nullptr) {
			return StoragePointer;
		}
		if (Platform_SameId(id, UnknownId)) {
			return Answer(this, static_cast<StorageUnknown *>(this), out);
		}
		if (Platform_SameId(id, PropertySetStorageId)) {
			void * sets = nullptr;
			long const result = ComSystem::Storage_Property_Sets(Store, &sets);
			*out = Storage_Failed(result) || sets == nullptr
				? nullptr
				: static_cast<PropertySetStorage *>(new SystemPropertySets(sets));
			return result;
		}
		*out = nullptr;
		return StorageNoInterface;
	}

	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		return ++References;
	}

	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		unsigned long const left = --References;
		if (left == 0) {
			ComSystem::Release(Store);
			delete this;
		}
		return left;
	}

	long OPENYR_SYSTEM_CALL CreateStream(WideChar const * name, unsigned long mode, unsigned long reserved1, unsigned long reserved2,
		StorageStream ** out) override
	{
		void * made = nullptr;
		long const result = ComSystem::Storage_Create_Stream(Store, name, mode, reserved1, reserved2, &made);
		*out = Storage_Failed(result) || made == nullptr ? nullptr : new SystemStream(made);
		return result;
	}

	long OPENYR_SYSTEM_CALL OpenStream(WideChar const * name, void * reserved1, unsigned long mode, unsigned long reserved2,
		StorageStream ** out) override
	{
		void * opened = nullptr;
		long const result = ComSystem::Storage_Open_Stream(Store, name, reserved1, mode, reserved2, &opened);
		*out = Storage_Failed(result) || opened == nullptr ? nullptr : new SystemStream(opened);
		return result;
	}

	long OPENYR_SYSTEM_CALL Commit(unsigned long flags) override
	{
		return ComSystem::Storage_Commit(Store, flags);
	}

private:
	void * Store;
	unsigned long References = 1;
};

// The system's storage in the adapter, or null on failure.
long Adopt(long result, void * storage, Storage ** out)
{
	if (out != nullptr) {
		*out = Storage_Failed(result) || storage == nullptr ? nullptr : new SystemStorage(storage);
	}
	return result;
}

} // namespace
#endif

long (*StgOpenStorageHandler)(WideChar const * name, unsigned long mode, Storage ** out) = nullptr;
long (*StgCreateDocfileHandler)(WideChar const * name, unsigned long mode, Storage ** out) = nullptr;
void (*FileTimeNowHandler)(unsigned * time) = nullptr;

long Stg_Open_Storage(WideChar const * name, unsigned long mode, Storage ** out)
{
	if (StgOpenStorageHandler != nullptr) {
		return StgOpenStorageHandler(name, mode, out);
	}
#ifdef _WIN32
	void * storage = nullptr;
	long const opened = ComSystem::Stg_Open_Storage(name, mode, &storage); // 0x7E15E4
	return Adopt(opened, storage, out);
#endif
	if (out != nullptr) {
		*out = nullptr;
	}
	return StorageFileNotFound;
}

long Stg_Create_Docfile(WideChar const * name, unsigned long mode, Storage ** out)
{
	if (StgCreateDocfileHandler != nullptr) {
		return StgCreateDocfileHandler(name, mode, out);
	}
#ifdef _WIN32
	void * storage = nullptr;
	long const made = ComSystem::Stg_Create_Docfile(name, mode, &storage); // 0x7E15C8
	return Adopt(made, storage, out);
#endif
	if (out != nullptr) {
		*out = nullptr;
	}
	return StoragePathNotFound;
}

long File_Time_Now(unsigned * time)
{
	if (FileTimeNowHandler != nullptr) {
		FileTimeNowHandler(time);
		return StorageOk;
	}
#ifdef _WIN32
	return ComSystem::File_Time_Now(time); // 0x7E15E8
#endif
	// 100 ns steps from 1601-01-01 to 1970-01-01, then the host's clock.
	using Ticks = std::chrono::duration<long long, std::ratio<1, 10000000>>;
	long long const since1970 =
		std::chrono::duration_cast<Ticks>(std::chrono::system_clock::now().time_since_epoch()).count();
	unsigned long long const value = static_cast<unsigned long long>(since1970) + 116444736000000000ull;
	time[0] = static_cast<unsigned>(value);
	time[1] = static_cast<unsigned>(value >> 32);
	return StorageOk;
}

int Wide_To_Multi_Byte(WideChar const * text, int length, char * out, int capacity)
{
#ifdef _WIN32
	return ComSystem::Wide_To_Multi_Byte(text, length, out, capacity); // 0x7E124C
#endif
	if (text == nullptr || length == 0 || length < -1) {
		return 0;
	}
	int count = length;
	if (length == -1) {
		count = 0;
		while (text[count] != 0) {
			++count;
		}
		++count; // the terminator
	}
	if (capacity == 0) {
		return count;
	}
	int const written = count < capacity ? count : capacity;
	for (int i = 0; i < written; ++i) {
		out[i] = static_cast<char>(text[i] & 0xFF);
	}
	return count <= capacity ? count : 0;
}

} // namespace Platform
