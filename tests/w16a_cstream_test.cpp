// Wave 16a: the saved game's packed stream. The LZO1X-1 packer and
// unpacker (0x55BB90, 0x55BC00, 0x55C0E0) and CStreamClass, the IStream
// that packs 64 KB blocks onto the stream it is linked to, with its class
// object, over the in-memory storage of tests/w15u_memstorage.h. Expected
// bytes by hand from the disassembly (the packer's codes for runs of one
// byte, the unpacker's codes for hand-made streams, the block header);
// larger inputs are checked by a round trip and LZO's size bound.
// VERIFIES 0x55BB90
// VERIFIES 0x55BC00
// VERIFIES 0x55C0E0
// VERIFIES 0x4A2820
// VERIFIES 0x4A2880
// VERIFIES 0x4A3110
// VERIFIES 0x4A2990
// VERIFIES 0x4A2930
// VERIFIES 0x4A2950
// VERIFIES 0x4A3220
// VERIFIES 0x4A3230
// VERIFIES 0x4A3240
// VERIFIES 0x4A2A20
// VERIFIES 0x4A2AB0
// VERIFIES 0x4A2B60
// VERIFIES 0x4A2CD0
// VERIFIES 0x4A2E00
// VERIFIES 0x4A2E50
// VERIFIES 0x4A2EA0
// VERIFIES 0x4A2EE0
// VERIFIES 0x4A2F10
// VERIFIES 0x4A2F40
// VERIFIES 0x4A2F80
// VERIFIES 0x4A2FC0
// VERIFIES 0x4A2FF0
// VERIFIES 0x4A3020
// VERIFIES 0x6BEE40
// VERIFIES 0x6BEE50
// VERIFIES 0x6BEEC0
// VERIFIES 0x6BEEE0
// VERIFIES 0x6BEF10
// VERIFIES 0x6BEF90
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "platform/storage.h"
#include "runtime/classfactories.h"
#include "runtime/fixes.h"
#include "runtime/lzo.h"
#include "saveload/classids.h"
#include "saveload/cstreamclass.h"
#include "w15u_memstorage.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using W15uStorage::MemoryStorage;
using Bytes = std::vector<unsigned char>;

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

constexpr long EPointer = static_cast<long>(0x80004003u);
constexpr long EFail = static_cast<long>(0x80004005u);
constexpr long EInvalidArg = static_cast<long>(0x80070057u);
constexpr long ENoInterface = static_cast<long>(0x80004002u);

Bytes Pack(Bytes const & in)
{
	Bytes out(LZO::Worst_Size(in.size()) + 16, 0xEE);
	std::vector<unsigned char const *> work(LZO::DictionaryEntries, nullptr);
	unsigned int length = 0x12345;
	int const answer = LZO::lzo1x_1_compress(in.data(), static_cast<unsigned int>(in.size()), out.data(), &length,
		work.data());
	Check("compress answers 0", answer == 0);
	out.resize(length);
	return out;
}

// Unpacks into `room` bytes; the answer in `*answer`.
Bytes Unpack(Bytes const & in, unsigned int room, int * answer)
{
	Bytes out(room + 1, 0xEE);
	unsigned int length = room;
	*answer = LZO::lzo1x_decompress(in.data(), static_cast<unsigned int>(in.size()), out.data(), &length, nullptr);
	out.resize(length);
	return out;
}

Bytes Repeat(unsigned char value, std::size_t count)
{
	return Bytes(count, value);
}

Bytes Concat(std::initializer_list<Bytes> parts)
{
	Bytes all;
	for (Bytes const & part : parts) {
		all.insert(all.end(), part.begin(), part.end());
	}
	return all;
}

// A reproducible pseudo-random block (an LCG), and a text-like one with
// repeats at every distance class.
Bytes Noise(std::size_t count, unsigned seed)
{
	Bytes bytes(count);
	for (std::size_t i = 0; i < count; ++i) {
		seed = seed * 1103515245u + 12345u;
		bytes[i] = static_cast<unsigned char>(seed >> 16);
	}
	return bytes;
}

Bytes Texty(std::size_t count)
{
	static char const * const words[] = {"tank ", "rhino ", "grizzly ", "apocalypse ", "kirov ", "harrier ",
		"conscript ", "GI ", "engineer ", "spy "};
	Bytes bytes;
	unsigned seed = 7;
	while (bytes.size() < count) {
		seed = seed * 1103515245u + 12345u;
		char const * word = words[(seed >> 16) % 10];
		bytes.insert(bytes.end(), word, word + std::strlen(word));
		if ((seed >> 8) % 7 == 0) {
			bytes.push_back(static_cast<unsigned char>(seed >> 24));
		}
	}
	bytes.resize(count);
	return bytes;
}

void TestPacker()
{
	// No bytes: the end marker alone.
	Check("pack nothing", Pack({}) == (Bytes{0x11, 0x00, 0x00}));
	// Below 14 bytes: one literal run, 17 + its length, then the marker.
	Check("pack 5 bytes", Pack({'H', 'E', 'L', 'L', 'O'}) == (Bytes{0x16, 'H', 'E', 'L', 'L', 'O', 0x11, 0x00, 0x00}));
	Check("pack 13 bytes", Pack(Repeat('Q', 13)) == Concat({{0x1E}, Repeat('Q', 13), {0x11, 0x00, 0x00}}));
	// 14 'A': the first look-up finds the fourth byte one back (the
	// priming quirk); 4 literals (code 1), then an M3 match of 10 at
	// offset 1 (0x20 | 8, offset bytes 0 0).
	Check("pack 14 A", Pack(Repeat('A', 14)) == (Bytes{0x01, 'A', 'A', 'A', 'A', 0x28, 0x00, 0x00, 0x11, 0x00, 0x00}));
	Check("pack 20 A", Pack(Repeat('A', 20)) == (Bytes{0x01, 'A', 'A', 'A', 'A', 0x2E, 0x00, 0x00, 0x11, 0x00, 0x00}));
	// 0x10000 'A': the match runs to the end, 0xFFFC long: M3 code 0x20,
	// then 0xFFFC - 0x21 = 0xFFDB as 256 zero bytes and 0xDB.
	{
		Bytes const expected = Concat({{0x01, 'A', 'A', 'A', 'A', 0x20}, Repeat(0, 256), {0xDB, 0x00, 0x00, 0x11, 0x00, 0x00}});
		Check("pack 64K A", Pack(Repeat('A', 0x10000)) == expected);
	}
	// Literals then a match then literals: "abcdefgh" twice then 13
	// distinct bytes. The second "abcdefgh" is an M2 match 8 back.
	{
		Bytes const in = Concat({{'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'},
			{'1', '2', '3', '4', '5', '6', '7', '8', '9', 'x', 'y', 'z', '!'}});
		Bytes const packed = Pack(in);
		int answer = 1;
		Check("pack/unpack mixed", Unpack(packed, 64, &answer) == in && answer == 0);
		Check("pack mixed is shorter", packed.size() < in.size() + 4);
	}
	// Round trips: text-like and random blocks, a block repeated more than
	// 0x4000 back (M4 matches), and sizes around the 14-byte switch.
	for (std::size_t size : {std::size_t{14}, std::size_t{15}, std::size_t{100}, std::size_t{0x1000}, std::size_t{0x10000}}) {
		Bytes const text = Texty(size);
		Bytes const packed = Pack(text);
		int answer = 1;
		Check("text round trip " + std::to_string(size), Unpack(packed, static_cast<unsigned>(size), &answer) == text && answer == 0);
		Check("text packs smaller " + std::to_string(size), size < 100 || packed.size() < size);
	}
	{
		Bytes const noise = Noise(0x10000, 99);
		Bytes const packed = Pack(noise);
		int answer = 1;
		Check("noise round trip", Unpack(packed, 0x10000, &answer) == noise && answer == 0);
		Check("noise within the bound", packed.size() <= LZO::Worst_Size(0x10000));
	}
	{
		Bytes const piece = Noise(0x5000, 3);
		Bytes const twice = Concat({piece, Repeat(0x55, 0x10), piece});
		Bytes const packed = Pack(twice);
		int answer = 1;
		Check("far repeat round trip", Unpack(packed, static_cast<unsigned>(twice.size()), &answer) == twice && answer == 0);
		// The repeat is 0x5010 back, beyond M3's reach: it packs only as M4
		// matches.
		Check("far repeat packs", packed.size() < 0x5000 + 0x1000);
	}
}

void TestUnpacker()
{
	int answer = 7;
	// An opening literal run of 3 (0x14), an M2 match of 4 at 3 back
	// (0x60 | 2 << 2, then 0), the end marker.
	Check("M2", Unpack({0x14, 'a', 'b', 'c', 0x68, 0x00, 0x11, 0x00, 0x00}, 32, &answer)
		== (Bytes{'a', 'b', 'c', 'a', 'b', 'c', 'a'}) && answer == 0);
	// The same match with one trailing literal (code low bits 1), then an
	// M1 match of 2 at 2 back (0x04, then 0).
	Check("M2 + literal + M1", Unpack({0x14, 'a', 'b', 'c', 0x69, 0x00, 'z', 0x04, 0x00, 0x11, 0x00, 0x00}, 32, &answer)
		== (Bytes{'a', 'b', 'c', 'a', 'b', 'c', 'a', 'z', 'a', 'z'}) && answer == 0);
	// A literal run with a length byte: code 0, then 2: 15 + 2 + 3 = 20.
	{
		Bytes const literals = Noise(20, 5);
		Check("long literal run", Unpack(Concat({{0x00, 0x02}, literals, {0x11, 0x00, 0x00}}), 64, &answer) == literals
			&& answer == 0);
	}
	// Seven zero bytes and 0xF6: 15 + 7 * 255 + 246 + 3 = 0x801 literals,
	// then a short code right after the run: a 3-byte match 0x801 back
	// (code 0, then 0), which is the first three bytes.
	{
		Bytes const literals = Noise(0x801, 11);
		Bytes const stream = Concat({{0x00, 0, 0, 0, 0, 0, 0, 0, 0xF6}, literals, {0x00, 0x00, 0x11, 0x00, 0x00}});
		Bytes const expected = Concat({literals, {literals[0], literals[1], literals[2]}});
		Check("3-byte match after a run", Unpack(stream, 0x1000, &answer) == expected && answer == 0);
	}
	// Bytes after the end marker: -1 (the stream did not end at its
	// length); the bytes made are kept.
	Check("trailing bytes", Unpack({0x16, 'H', 'E', 'L', 'L', 'O', 0x11, 0x00, 0x00, 0x99}, 32, &answer)
		== (Bytes{'H', 'E', 'L', 'L', 'O'}) && answer == -1);
	// FIX LzoDamagedStream: a stream cut short, a match before the start
	// and too little room all stop with -1 (the executable reads and
	// writes on: undefined).
	if constexpr (Fixes::Enabled) {
		Unpack({0x16, 'H', 'E'}, 32, &answer);
		Check("cut short", answer == -1);
		Unpack({0x14, 'a', 'b', 'c', 0x68, 0x07, 0x11, 0x00, 0x00}, 32, &answer);
		Check("match before the start", answer == -1);
		Unpack({0x16, 'H', 'E', 'L', 'L', 'O', 0x11, 0x00, 0x00}, 3, &answer);
		Check("no room", answer == -1);
	}
}

// The 8-byte block header: the packed size, then 0x10000.
Bytes Header(unsigned packed)
{
	return {static_cast<unsigned char>(packed), static_cast<unsigned char>(packed >> 8),
		static_cast<unsigned char>(packed >> 16), static_cast<unsigned char>(packed >> 24), 0x00, 0x00, 0x01, 0x00};
}

Platform::StorageStream * NewStream(MemoryStorage & storage, std::u16string const & name)
{
	Platform::StorageStream * stream = nullptr;
	storage.CreateStream(name.c_str(), Platform::StorageCreateExclusive, 0, 0, &stream);
	return stream;
}

Platform::StorageStream * OpenStream(MemoryStorage & storage, std::u16string const & name)
{
	Platform::StorageStream * stream = nullptr;
	storage.OpenStream(name.c_str(), nullptr, 0x10, 0, &stream);
	return stream;
}

void TestStream()
{
	MemoryStorage storage;
	int const objects = LocomotionClass::LocomotorCount;

	// The constructor: nothing linked, no reference, header 0xFFFF.
	CStreamClass * const fresh = new CStreamClass;
	Check("ctor", fresh->Stream == nullptr && fresh->RefCount == 0 && !fresh->Reading && !fresh->Writing
		&& fresh->Available == 0 && fresh->Buffer != nullptr && fresh->Packed != nullptr && fresh->Work != nullptr
		&& fresh->PackedSize == 0xFFFF);

	// QueryInterface, AddRef and Release, through both vtables.
	{
		void * got = nullptr;
		Check("QI null out", fresh->QueryInterface(Platform::UnknownId, nullptr) == EPointer);
		Check("QI IUnknown", fresh->QueryInterface(Platform::UnknownId, &got) == 0
			&& got == static_cast<Platform::StorageUnknown *>(static_cast<Platform::StorageStream *>(fresh))
			&& fresh->RefCount == 1 && LocomotionClass::LocomotorCount == objects + 1);
		Check("QI IStream", fresh->QueryInterface(Platform::StreamId, &got) == 0
			&& got == static_cast<Platform::StorageStream *>(fresh) && fresh->RefCount == 2);
		Check("QI ILinkStream", fresh->QueryInterface(ILinkStream::IID, &got) == 0
			&& got == static_cast<ILinkStream *>(fresh) && fresh->RefCount == 3);
		Check("QI other", fresh->QueryInterface(Platform::PersistStreamId, &got) == ENoInterface && got == nullptr
			&& fresh->RefCount == 3);
		ILinkStream * const link = fresh;
		Check("ILinkStream AddRef", link->AddRef() == 4 && LocomotionClass::LocomotorCount == objects + 4);
		Check("ILinkStream Release", link->Release() == 3);
		void * again = nullptr;
		Check("ILinkStream QI", link->QueryInterface(Platform::StreamId, &again) == 0
			&& again == static_cast<Platform::StorageStream *>(fresh) && fresh->RefCount == 4);
	}

	// Link_Stream.
	Platform::StorageStream * const out = NewStream(storage, u"BLOCKS");
	Check("Link null", fresh->Link_Stream(nullptr) == EPointer);
	Check("Link", fresh->Link_Stream(out) == 0 && fresh->Stream == out);
	Check("Link twice", fresh->Link_Stream(out) == EFail);
	// Seek and SetSize pass through before any read or write.
	{
		unsigned long long position = 99;
		auto * const memory = static_cast<W15uStorage::MemoryStream *>(out);
		Check("Seek passes", fresh->Seek(0, 0, &position) == 0 && position == 0 && memory->Seeks == 1);
		Check("SetSize passes", fresh->SetSize(0) == 0);
	}

	// Write: errors first.
	Check("Write null", fresh->Write(nullptr, 1, nullptr) == EPointer);
	Check("Write negative", fresh->Write("x", static_cast<unsigned long>(0xFFFFFFFFu), nullptr) == EInvalidArg);
	{
		unsigned long written = 77;
		Check("Write nothing", fresh->Write("x", 0, &written) == 0 && written == 77 && fresh->Writing);
	}
	// 5 bytes buffered, then 0x10000 + 20 'A' in one call: the buffer
	// fills (flushed: 5 bytes + 0xFFFB 'A'), the rest is 25 bytes.
	{
		unsigned long written = 0;
		Check("Write 5", fresh->Write("HELLO", 5, &written) == 0 && written == 5 && fresh->Available == 5);
		Bytes const as = Repeat('A', 0x10000 + 20);
		Check("Write 64K + 20", fresh->Write(as.data(), static_cast<unsigned long>(as.size()), &written) == 0
			&& written == as.size() && fresh->Available == 25);
		Check("Seek while writing", fresh->Seek(0, 0, nullptr) == EFail);
		Check("SetSize while writing", fresh->SetSize(0) == EFail);
		Check("Read while writing", fresh->Read(&written, 1, nullptr) == EFail);
	}
	// Unlink: the 25 buffered bytes go out (Available stays), the stream is
	// committed, handed back and released.
	{
		Platform::StorageStream * back = nullptr;
		int const commits = storage.Commits;
		Check("Unlink", fresh->Unlink_Stream(&back) == 0 && back == out && fresh->Stream == nullptr
			&& storage.Commits == commits + 1 && fresh->Available == 25);
		back->Release();
		out->Release();
		Check("Unlink again", fresh->Unlink_Stream(nullptr) == EFail);
	}
	// What the storage holds: block 1 (5 bytes + 0xFFFB 'A'), block 2 (25
	// 'A'), each header + packed bytes.
	{
		Bytes first = Concat({{'H', 'E', 'L', 'L', 'O'}, Repeat('A', 0x10000 - 5)});
		Bytes const one = Pack(first);
		Bytes const two = Pack(Repeat('A', 25));
		Bytes const expected = Concat({Header(static_cast<unsigned>(one.size())), one, Header(static_cast<unsigned>(two.size())), two});
		Check("stored blocks", storage.Bytes(u"BLOCKS") == expected);
		// Block 2 by hand: 4 literals, M3 of 21 at 1 back, the marker.
		Check("block 2 by hand", two == (Bytes{0x01, 'A', 'A', 'A', 'A', 0x33, 0x00, 0x00, 0x11, 0x00, 0x00}));
	}
	// The other pass-on slots without a stream: E_POINTER (the original's
	// COM error).
	Check("Commit unlinked", fresh->Commit(0) == EPointer);
	Check("Revert unlinked", fresh->Revert() == EPointer);
	Check("CopyTo unlinked", fresh->CopyTo(nullptr, 1, nullptr, nullptr) == EPointer);
	Check("LockRegion unlinked", fresh->LockRegion(0, 1, 0) == EPointer);
	Check("UnlockRegion unlinked", fresh->UnlockRegion(0, 1, 0) == EPointer);
	Check("Stat unlinked", fresh->Stat(nullptr, 0) == EPointer);
	Check("Clone unlinked", fresh->Clone(nullptr) == EPointer);
	// The last references go: the object is deleted (the count of COM
	// objects back where it was).
	fresh->Release();
	fresh->Release();
	fresh->Release();
	Check("released", fresh->Release() == 0 && LocomotionClass::LocomotorCount == objects);

	// Reading back.
	{
		CStreamClass * const reader = new CStreamClass;
		reader->AddRef();
		Platform::StorageStream * const in = OpenStream(storage, u"BLOCKS");
		Check("Link reader", reader->Link_Stream(in) == 0);
		in->Release(); // the reader holds its own reference
		Bytes got(5 + 0x10000 + 20, 0);
		unsigned long read = 9;
		Check("Read null", reader->Read(nullptr, 1, &read) == EPointer);
		Check("Read negative", reader->Read(got.data(), static_cast<unsigned long>(0x80000000u), &read) == EInvalidArg);
		Check("Read 3", reader->Read(got.data(), 3, &read) == 0 && read == 3 && reader->Reading
			&& reader->Available == 0x10000 - 3 && std::memcmp(got.data(), "HEL", 3) == 0);
		Check("Read the rest", reader->Read(got.data() + 3, static_cast<unsigned long>(got.size() - 3), &read) == 0
			&& read == got.size() - 3);
		Check("read back", got == Concat({{'H', 'E', 'L', 'L', 'O'}, Repeat('A', 0x10000 + 20)}));
		// The last block's header says 0x10000: 0xFFE7 more bytes "read"
		// from what the buffer held (quirk).
		Check("block length quirk", reader->Available == 0x10000 - 25);
		Bytes stale(8, 0);
		Check("stale read", reader->Read(stale.data(), 8, &read) == 0 && read == 8 && stale == Repeat('A', 8));
		Check("Write while reading", reader->Write("x", 1, nullptr) == EFail);
		// Past the stale bytes the stream has no header: E_FAIL, `*read`
		// left at 0.
		Bytes rest(0x10000, 0);
		Check("Read past the end", reader->Read(rest.data(), 0x10000, &read) == EFail && read == 0);
		reader->Release();
	}

	// The destructor flushes and commits a stream still linked.
	{
		CStreamClass * const writer = new CStreamClass;
		writer->AddRef();
		Platform::StorageStream * const stream = NewStream(storage, u"TAIL");
		writer->Link_Stream(stream);
		stream->Release();
		writer->Write("abc", 3, nullptr);
		int const commits = storage.Commits;
		int const live = storage.LiveStreams;
		writer->Release();
		Check("destructor flush", storage.Bytes(u"TAIL") == Concat({Header(7), {0x14, 'a', 'b', 'c', 0x11, 0x00, 0x00}}));
		Check("destructor commit and release", storage.Commits == commits + 1 && storage.LiveStreams == live - 1);
	}
	// A failed commit keeps the stream linked (Unlink answers it), and the
	// destructor then releases it after freeing the buffers.
	{
		CStreamClass * const writer = new CStreamClass;
		writer->AddRef();
		Platform::StorageStream * const stream = NewStream(storage, u"STUCK");
		auto * const memory = static_cast<W15uStorage::MemoryStream *>(stream);
		memory->CommitAnswer = static_cast<long>(0x80030103u);
		writer->Link_Stream(stream);
		stream->Release();
		Check("Unlink failing commit", writer->Unlink_Stream(nullptr) == static_cast<long>(0x80030103u)
			&& writer->Stream == stream);
		int const live = storage.LiveStreams;
		writer->Release();
		Check("destructor releases the stuck stream", storage.LiveStreams == live - 1);
	}
	// Link_Stream to an object without IStream: S_OK, nothing linked.
	{
		CStreamClass * const writer = new CStreamClass;
		writer->AddRef();
		W15uStorage::MemoryProperties properties;
		Check("Link without IStream", writer->Link_Stream(&properties) == 0 && writer->Stream == nullptr);
		Check("Write unlinked", writer->Write("x", 1, nullptr) == EFail);
		writer->Release();
	}
	// The pass-on slots with a stream.
	{
		CStreamClass * const writer = new CStreamClass;
		writer->AddRef();
		Platform::StorageStream * const stream = NewStream(storage, u"PASS");
		writer->Link_Stream(stream);
		stream->Release();
		Check("Commit passes", writer->Commit(0) == 0);
		Check("Revert passes", writer->Revert() == 0);
		Check("LockRegion passes", writer->LockRegion(0, 1, 0) == static_cast<long>(0x80030001u));
		Check("UnlockRegion passes", writer->UnlockRegion(0, 1, 0) == static_cast<long>(0x80030001u));
		Check("Stat passes", writer->Stat(nullptr, 0) == static_cast<long>(0x80030001u));
		Platform::StorageStream * clone = nullptr;
		Check("Clone passes", writer->Clone(&clone) == 0 && clone != nullptr);
		unsigned long long read = 0;
		unsigned long long written = 0;
		Check("CopyTo passes", writer->CopyTo(clone, 0, &read, &written) == 0 && read == 0 && written == 0);
		clone->Release();
		writer->Release();
	}
}

void TestFactory()
{
	Platform_ClearComClasses();
	Platform_RegisterComClass(ClassIds::CStream, TClassFactory<CStreamClass>::Create_Instance);
	int const objects = LocomotionClass::LocomotorCount;
	void * made = nullptr;
	Check("CoCreateInstance", Platform_CoCreateInstance(ClassIds::CStream, nullptr, 7, Platform::UnknownId, &made) == 0
		&& made != nullptr);
	auto * const unknown = static_cast<Platform::StorageUnknown *>(made);
	void * link = nullptr;
	Check("factory object links", unknown->QueryInterface(ILinkStream::IID, &link) == 0
		&& LocomotionClass::LocomotorCount == objects + 2);
	static_cast<ILinkStream *>(link)->Release();
	Check("factory object goes", unknown->Release() == 0 && LocomotionClass::LocomotorCount == objects);

	TClassFactory<CStreamClass> factory;
	void * out = &factory;
	Check("factory QI IClassFactory", factory.QueryInterface(TClassFactory<CStreamClass>::IID_IClassFactory, &out) == 0
		&& out == &factory && factory.RefCount == 1);
	Check("factory QI other", factory.QueryInterface(Platform::StreamId, &out) == ENoInterface && out == nullptr);
	Check("factory AddRef", factory.AddRef() == 2);
	Check("factory LockServer", factory.LockServer(1) == 0 && factory.RefCount == 3 && factory.LockServer(0) == 0
		&& factory.RefCount == 2);
	Check("factory CreateInstance null", factory.CreateInstance(nullptr, Platform::UnknownId, nullptr) == EInvalidArg);
	int dummy = 0;
	Check("factory CreateInstance outer", factory.CreateInstance(&dummy, Platform::UnknownId, &out)
		== static_cast<long>(0x80040110u) && out == nullptr);
	Check("factory CreateInstance no interface", factory.CreateInstance(nullptr, Platform::PersistStreamId, &out)
		== ENoInterface && out == nullptr && LocomotionClass::LocomotorCount == objects);
	Check("factory CreateInstance IStream", factory.CreateInstance(nullptr, Platform::StreamId, &out) == 0);
	static_cast<Platform::StorageStream *>(out)->Release();
	TClassFactory<CStreamClass> * const heap = new TClassFactory<CStreamClass>;
	heap->AddRef();
	Check("factory Release frees", heap->Release() == 0);
	Platform_ClearComClasses();
}

} // namespace

int main()
{
	TestPacker();
	TestUnpacker();
	TestStream();
	TestFactory();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w16a_cstream: all passed\n");
	return 0;
}
