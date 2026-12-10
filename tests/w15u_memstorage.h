#pragma once

// Not a game function: an in-memory compound file for the tests (wave 15b,
// upper range), standing in for OLE32's behind the interfaces of
// platform/storage.h. A MemoryStorage holds named streams and property
// sets; it counts the references it hands out so a test can see every one
// given back. Failures can be asked for: no property sets (the interface
// look-up fails), a stream that cannot be made, a property that cannot be
// written.

#include "platform/storage.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace W15uStorage {

inline bool SameId(ClassID const & left, ClassID const & right)
{
	return std::memcmp(&left, &right, sizeof(ClassID)) == 0;
}

// One property's copy (the text kept here, lent out by ReadMultiple).
struct Property
{
	unsigned short Type = Platform::PropertyEmpty;
	long Long = 0;
	unsigned FileTime[2] = {};
	std::u16string Text;
};

class MemoryProperties final : public Platform::PropertyStorage
{
public:
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return Platform::StorageNoInterface;
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return ++References; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return --References; }

	long OPENYR_SYSTEM_CALL ReadMultiple(unsigned long count, Platform::PropertySpec const * specs, Platform::PropertyVariant * values) override
	{
		bool any = false;
		for (unsigned long i = 0; i < count; ++i) {
			values[i] = Platform::PropertyVariant{};
			auto const found = Values.find(specs[i].Id);
			if (specs[i].Kind != 1 || found == Values.end()) {
				continue;
			}
			any = true;
			Property const & property = found->second;
			values[i].Type = property.Type;
			if (property.Type == Platform::PropertyLong) {
				values[i].Value.Long = property.Long;
			} else if (property.Type == Platform::PropertyFileTime) {
				values[i].Value.FileTime[0] = property.FileTime[0];
				values[i].Value.FileTime[1] = property.FileTime[1];
			} else if (property.Type == Platform::PropertyWideText) {
				values[i].Value.WideText = property.Text.c_str();
			}
		}
		++Reads;
		return any ? Platform::StorageOk : Platform::StorageFalse;
	}

	long OPENYR_SYSTEM_CALL WriteMultiple(unsigned long count, Platform::PropertySpec const * specs, Platform::PropertyVariant const * values,
		unsigned long firstId) override
	{
		LastFirstId = firstId;
		for (unsigned long i = 0; i < count; ++i) {
			if (specs[i].Id == FailId) {
				return FailWith;
			}
			Property property;
			property.Type = values[i].Type;
			if (property.Type == Platform::PropertyLong) {
				property.Long = values[i].Value.Long;
			} else if (property.Type == Platform::PropertyFileTime) {
				property.FileTime[0] = values[i].Value.FileTime[0];
				property.FileTime[1] = values[i].Value.FileTime[1];
			} else if (property.Type == Platform::PropertyWideText) {
				property.Text = values[i].Value.WideText;
			}
			Values[specs[i].Id] = property;
			Order.push_back(specs[i].Id);
		}
		return Platform::StorageOk;
	}

	std::map<unsigned long, Property> Values;
	std::vector<unsigned long> Order;
	unsigned long FailId = 0xFFFFFFFF;
	long FailWith = static_cast<long>(0x80030103u); // STG_E_CANTSAVE
	unsigned long LastFirstId = 0;
	int Reads = 0;
	long References = 0;
};

// One opened stream: its own position over the storage's bytes.
class MemoryStream final : public Platform::StorageStream
{
public:
	MemoryStream(std::vector<unsigned char> & bytes, int & live, int & commits)
		: Bytes(bytes), Live(live), Commits(commits)
	{
		++Live;
	}
	// IUnknown and IStream answer the stream itself (one reference more);
	// nothing else.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		*out = nullptr;
		if (SameId(interfaceId, Platform::UnknownId)) {
			*out = static_cast<Platform::StorageUnknown *>(this);
			++References;
			return Platform::StorageOk;
		}
		if (SameId(interfaceId, Platform::StreamId)) {
			*out = static_cast<Platform::StorageStream *>(this);
			++References;
			return Platform::StorageOk;
		}
		return Platform::StorageNoInterface;
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return ++References; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		unsigned long const left = --References;
		if (left == 0) {
			--Live;
			delete this;
		}
		return left;
	}
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		unsigned long const left = static_cast<unsigned long>(Bytes.size()) - Position;
		unsigned long const moved = count < left ? count : left;
		if (moved != 0) {
			std::memcpy(buffer, Bytes.data() + Position, moved);
		}
		Position += moved;
		if (read != nullptr) {
			*read = moved;
		}
		return Platform::StorageOk;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (Bytes.size() < Position + count) {
			Bytes.resize(Position + count);
		}
		std::memcpy(Bytes.data() + Position, buffer, count);
		Position += count;
		if (written != nullptr) {
			*written = count;
		}
		return Platform::StorageOk;
	}
	long OPENYR_SYSTEM_CALL Seek(long long move, unsigned long origin, unsigned long long * position) override
	{
		long long base = 0;
		if (origin == 1) {
			base = static_cast<long long>(Position);
		} else if (origin == 2) {
			base = static_cast<long long>(Bytes.size());
		} else if (origin != 0) {
			return Platform::StorageInvalidFunction;
		}
		if (base + move < 0) {
			return Platform::StorageInvalidFunction;
		}
		Position = static_cast<unsigned long>(base + move);
		if (position != nullptr) {
			*position = Position;
		}
		++Seeks;
		return Platform::StorageOk;
	}
	long OPENYR_SYSTEM_CALL SetSize(unsigned long long size) override
	{
		Bytes.resize(static_cast<std::size_t>(size));
		return Platform::StorageOk;
	}
	long OPENYR_SYSTEM_CALL CopyTo(Platform::StorageStream * target, unsigned long long count, unsigned long long * read,
		unsigned long long * written) override
	{
		unsigned long const left = static_cast<unsigned long>(Bytes.size()) - Position;
		unsigned long const moved = count < left ? static_cast<unsigned long>(count) : left;
		unsigned long put = 0;
		long const result = target->Write(Bytes.data() + Position, moved, &put);
		Position += moved;
		if (read != nullptr) {
			*read = moved;
		}
		if (written != nullptr) {
			*written = put;
		}
		return result;
	}
	long OPENYR_SYSTEM_CALL Commit(unsigned long) override
	{
		++Commits;
		return CommitAnswer;
	}
	long OPENYR_SYSTEM_CALL Revert() override { return Platform::StorageOk; }
	long OPENYR_SYSTEM_CALL LockRegion(unsigned long long, unsigned long long, unsigned long) override
	{
		return Platform::StorageInvalidFunction;
	}
	long OPENYR_SYSTEM_CALL UnlockRegion(unsigned long long, unsigned long long, unsigned long) override
	{
		return Platform::StorageInvalidFunction;
	}
	long OPENYR_SYSTEM_CALL Stat(void *, unsigned long) override { return Platform::StorageInvalidFunction; }
	long OPENYR_SYSTEM_CALL Clone(Platform::StorageStream ** out) override
	{
		MemoryStream * const copy = new MemoryStream(Bytes, Live, Commits);
		copy->Position = Position;
		*out = copy;
		return Platform::StorageOk;
	}

	// What Commit answers (a test can make it fail); the Seek calls.
	long CommitAnswer = Platform::StorageOk;
	int Seeks = 0;

private:
	~MemoryStream() = default;
	std::vector<unsigned char> & Bytes;
	int & Live;
	int & Commits;
	unsigned long Position = 0;
	unsigned long References = 1;
};

class MemoryStorage final : public Platform::Storage, public Platform::PropertySetStorage
{
public:
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		*out = nullptr;
		if (HasPropertySets && SameId(interfaceId, Platform::PropertySetStorageId)) {
			*out = static_cast<Platform::PropertySetStorage *>(this);
			++References;
			return Platform::StorageOk;
		}
		return Platform::StorageNoInterface;
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return ++References; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return --References; }

	long OPENYR_SYSTEM_CALL CreateStream(WideChar const * name, unsigned long mode, unsigned long, unsigned long,
		Platform::StorageStream ** out) override
	{
		*out = nullptr;
		if (name == nullptr) {
			return Platform::StorageInvalidParameter;
		}
		std::u16string const key(name);
		Asked.push_back(key);
		Modes.push_back(mode);
		auto const failing = CreateFailures.find(key);
		if (failing != CreateFailures.end()) {
			return failing->second;
		}
		if (Streams.count(key) != 0 && (mode & Platform::StorageCreate) == 0) {
			return Platform::StorageFileAlreadyExists;
		}
		Streams[key].clear();
		*out = new MemoryStream(Streams[key], LiveStreams, Commits);
		return Platform::StorageOk;
	}
	long OPENYR_SYSTEM_CALL OpenStream(WideChar const * name, void *, unsigned long mode, unsigned long, Platform::StorageStream ** out) override
	{
		*out = nullptr;
		if (name == nullptr) {
			return Platform::StorageInvalidParameter;
		}
		std::u16string const key(name);
		Asked.push_back(key);
		Modes.push_back(mode);
		auto const found = Streams.find(key);
		if (found == Streams.end()) {
			return Platform::StorageFileNotFound;
		}
		*out = new MemoryStream(found->second, LiveStreams, Commits);
		return Platform::StorageOk;
	}
	long OPENYR_SYSTEM_CALL Commit(unsigned long flags) override
	{
		++StorageCommits;
		LastCommitFlags = flags;
		return CommitAnswer;
	}

	long OPENYR_SYSTEM_CALL Create(ClassID const & formatId, ClassID const * classId, unsigned long flags, unsigned long mode,
		Platform::PropertyStorage ** out) override
	{
		++SetsCreated;
		CreateClassNull = classId == nullptr;
		CreateFlags = flags;
		CreateMode = mode;
		*out = nullptr;
		if (!SameId(formatId, Platform::SummaryInformationId)) {
			return Platform::StorageInvalidParameter;
		}
		if (HasSummary && (mode & Platform::StorageCreate) == 0) {
			return Platform::StorageFileAlreadyExists;
		}
		HasSummary = true;
		Summary.Values.clear();
		Summary.AddRef();
		*out = &Summary;
		return Platform::StorageOk;
	}
	long OPENYR_SYSTEM_CALL Open(ClassID const & formatId, unsigned long mode, Platform::PropertyStorage ** out) override
	{
		++SetsOpened;
		OpenMode = mode;
		*out = nullptr;
		if (!HasSummary || !SameId(formatId, Platform::SummaryInformationId)) {
			return Platform::StorageFileNotFound;
		}
		Summary.AddRef();
		*out = &Summary;
		return Platform::StorageOk;
	}

	// Whether a stream of that name is there; its bytes.
	bool Has(std::u16string const & name) const { return Streams.count(name) != 0; }
	std::vector<unsigned char> const & Bytes(std::u16string const & name) const { return Streams.at(name); }

	bool HasPropertySets = true;
	bool HasSummary = false;
	MemoryProperties Summary;
	std::map<std::u16string, std::vector<unsigned char>> Streams;
	std::map<std::u16string, long> CreateFailures;
	std::vector<std::u16string> Asked;
	std::vector<unsigned long> Modes;
	int LiveStreams = 0;
	int Commits = 0;
	int StorageCommits = 0;
	unsigned long LastCommitFlags = 0xFFFFFFFF;
	long CommitAnswer = Platform::StorageOk;
	int SetsCreated = 0;
	int SetsOpened = 0;
	bool CreateClassNull = false;
	unsigned long CreateFlags = 0xFFFFFFFF;
	unsigned long CreateMode = 0;
	unsigned long OpenMode = 0;
	long References = 0;
};

} // namespace W15uStorage
