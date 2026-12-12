#include "saveload/cstreamclass.h"

#include "locomotion/locomotionclass.h"
#include "runtime/fixes.h"
#include "runtime/lzo.h"

#include <cstring>

namespace {

constexpr long Pointer = static_cast<long>(0x80004003u);    // E_POINTER
constexpr long Fail = static_cast<long>(0x80004005u);       // E_FAIL
constexpr long BadArgument = static_cast<long>(0x80070057u); // E_INVALIDARG
constexpr long NoInterface = static_cast<long>(0x80004002u); // E_NOINTERFACE

bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

// LZO's bound for a packed block: the packed buffer's size with FIX
// CStreamPackedCapacity (see the constructor; 0x10000 bytes in the
// executable).
constexpr unsigned long PackedCapacity = LZO::Worst_Size(CStreamClass::BlockSize);

void Put32(unsigned char * bytes, int value)
{
	unsigned const word = static_cast<unsigned>(value);
	bytes[0] = static_cast<unsigned char>(word);
	bytes[1] = static_cast<unsigned char>(word >> 8);
	bytes[2] = static_cast<unsigned char>(word >> 16);
	bytes[3] = static_cast<unsigned char>(word >> 24);
}

int Get32(unsigned char const * bytes)
{
	return static_cast<int>(static_cast<unsigned>(bytes[0]) | static_cast<unsigned>(bytes[1]) << 8
		| static_cast<unsigned>(bytes[2]) << 16 | static_cast<unsigned>(bytes[3]) << 24);
}

} // namespace

// gamemd 0x4A2820 CStreamClass::CStreamClass()
CStreamClass::CStreamClass()
	: Stream(nullptr)
	, RefCount(0)
	, Reading(false)
	, Writing(false)
	, Available(0)
	, Buffer(new unsigned char[BlockSize])            // operator new (0x7C8E17), 0x10000
	, Packed(nullptr)
	, Work(nullptr)
	, PackedSize(0xFFFF)
	, BlockLength(0) // not set by the executable (the allocator's memory)
{
	unsigned long packed = 0x10000; // operator new (0x7C8E17)
	if constexpr (Fixes::Enabled) {
		// FIX CStreamPackedCapacity: the executable's packed buffer has
		// 0x10000 bytes, which a block that does not pack (LZO adds up to a
		// sixteenth, 64 and the end marker) overruns when it is packed or
		// read back; this gives it LZO's bound for a block.
		packed = PackedCapacity;
	}
	Packed = new unsigned char[packed];
	Work = new unsigned char[LZO::WorkSize]; // 0x10000: 0x4000 32-bit pointers
}

// gamemd 0x4A2880 CStreamClass::~CStreamClass()
// gamemd 0x4A3110 CStreamClass::~CStreamClass() (deleting, the same steps, the stream tested through _com_ptr_t operator== 0x4A31F0)
CStreamClass::~CStreamClass()
{
	if (Stream != nullptr) {
		if (Writing && Available > 0 && Stream != nullptr) {
			Flush_Block(Buffer, Available); // 0x4A3020; its answer dropped
		}
		if (Stream != nullptr && !Failed(Stream->Commit(0))) { // slot +0x20
			Stream->Release(); // slot +0x08
			Stream = nullptr;
		}
	}
	delete[] static_cast<unsigned char *>(Work); // operator delete (0x7C8B3D), in this order
	Work = nullptr;
	delete[] Buffer;
	Buffer = nullptr;
	delete[] Packed;
	Packed = nullptr;
	if (Stream != nullptr) {
		Stream->Release();
	}
}

// gamemd 0x4A2990 CStreamClass::QueryInterface(REFIID, void **)
// gamemd 0x4A3220 CStreamClass::QueryInterface(REFIID, void **) (the ILinkStream thunk: the stacked pointer less 4, then 0x4A2990)
long OPENYR_SYSTEM_CALL CStreamClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return Pointer;
	}
	*out = nullptr;
	if (Platform_SameId(interfaceId, Platform::UnknownId)) { // 0x7F7C90
		*out = static_cast<Platform::StorageUnknown *>(static_cast<Platform::StorageStream *>(this));
	}
	if (Platform_SameId(interfaceId, Platform::StreamId)) { // 0x7F7CF0
		*out = static_cast<Platform::StorageStream *>(this);
	}
	if (Platform_SameId(interfaceId, ILinkStream::IID)) { // 0x7E9530
		*out = static_cast<ILinkStream *>(this); // this + 4 (null for a null object)
	}
	if (*out == nullptr) {
		return NoInterface;
	}
	AddRef(); // slot 1 of the IStream vtable
	return 0;
}

// gamemd 0x4A2930 CStreamClass::AddRef()
// gamemd 0x4A3230 CStreamClass::AddRef() (the ILinkStream thunk into 0x4A2930)
unsigned long OPENYR_SYSTEM_CALL CStreamClass::AddRef()
{
	++LocomotionClass::LocomotorCount; // 0xABCD3C
	return static_cast<unsigned long>(++RefCount); // InterlockedIncrement (0x7E11C8); one thread here
}

// gamemd 0x4A2950 CStreamClass::Release()
// gamemd 0x4A3240 CStreamClass::Release() (the ILinkStream thunk into 0x4A2950)
unsigned long OPENYR_SYSTEM_CALL CStreamClass::Release()
{
	--LocomotionClass::LocomotorCount;
	long const left = --RefCount; // InterlockedDecrement (0x7E11CC)
	if (left == 0) {
		delete this; // slot 14 with 1
	}
	return static_cast<unsigned long>(left);
}

// gamemd 0x4A2A20 CStreamClass::Link_Stream(IUnknown *)
long OPENYR_SYSTEM_CALL CStreamClass::Link_Stream(Platform::StorageUnknown * stream)
{
	if (stream == nullptr) {
		return Pointer;
	}
	if (Stream != nullptr) {
		return Fail;
	}
	// The _com_ptr_t<IStream> assignment: the IStream asked of `stream`
	// (0x81FC50) replaces the (null) one held.
	void * found = nullptr;
	long const result = stream->QueryInterface(Platform::StreamId, &found);
	if (Stream != nullptr) {
		Stream->Release();
	}
	Stream = Failed(result) ? nullptr : static_cast<Platform::StorageStream *>(found);
	if (Failed(result) && result != NoInterface) {
		// The original raises the failure (_com_issue_error, 0x7DC720),
		// an exception the game never catches; here it is answered.
		return result;
	}
	return 0;
}

// gamemd 0x4A2AB0 CStreamClass::Unlink_Stream(IUnknown **)
long OPENYR_SYSTEM_CALL CStreamClass::Unlink_Stream(Platform::StorageStream ** stream)
{
	if (Writing && Available > 0 && Stream != nullptr) {
		Flush_Block(Buffer, Available); // 0x4A3020; its answer dropped, Available kept
	}
	if (Stream == nullptr) {
		return Fail;
	}
	if (stream != nullptr) {
		Stream->AddRef();
		*stream = Stream;
	}
	long const result = Stream->Commit(0);
	if (Failed(result)) {
		return result;
	}
	Stream->Release();
	Stream = nullptr;
	return 0;
}

// gamemd 0x4A2B60 CStreamClass::Read(void *, ULONG, ULONG *)
long OPENYR_SYSTEM_CALL CStreamClass::Read(void * buffer, unsigned long count, unsigned long * read)
{
	int const wanted = static_cast<int>(count);
	if (buffer == nullptr) {
		return Pointer;
	}
	if (wanted < 0) {
		return BadArgument;
	}
	if (Stream == nullptr || Writing) {
		return Fail;
	}
	Reading = true;
	if (read != nullptr) {
		*read = 0;
	}
	unsigned char * to = static_cast<unsigned char *>(buffer);
	int left = wanted;
	while (left > 0) {
		if (Available > 0) {
			int const moved = left < Available ? left : Available;
			std::memmove(to, Buffer + BlockLength - Available, static_cast<std::size_t>(moved));
			to += moved;
			left -= moved;
			Available -= moved;
		}
		if (left == 0) {
			break;
		}
		// The next block: its header straight into PackedSize and
		// BlockLength (bytes not read keep what was there), then its
		// packed bytes.
		unsigned char header[8];
		Put32(header, PackedSize);
		Put32(header + 4, BlockLength);
		unsigned long got = 0;
		long result = Stream->Read(header, 8, &got); // slot +0x0C
		PackedSize = Get32(header);
		BlockLength = Get32(header + 4);
		if (Failed(result)) {
			return result;
		}
		if (got != 8) {
			return Fail;
		}
		if constexpr (Fixes::Enabled) {
			// FIX CStreamHeaderBound: the executable takes any header: more
			// packed bytes than the packed buffer holds are read past it,
			// a block longer than 0x10000 copied out from past the block
			// buffer (C++ cannot reproduce what lies there); this fails
			// such a header.
			if (PackedSize < 0 || static_cast<unsigned long>(PackedSize) > PackedCapacity || BlockLength < 0
				|| BlockLength > BlockSize) {
				return Fail;
			}
		}
		result = Stream->Read(Packed, static_cast<unsigned long>(PackedSize), &got);
		if (Failed(result)) {
			return result;
		}
		if (got != static_cast<unsigned long>(PackedSize)) {
			return Fail;
		}
		unsigned int unpacked = BlockSize; // the room, as the executable sets it
		LZO::lzo1x_decompress(Packed, static_cast<unsigned int>(PackedSize), Buffer, &unpacked, nullptr); // 0x55C0E0; answer dropped
		Available = BlockLength;
	}
	if (read != nullptr) {
		*read = count;
	}
	return 0;
}

// gamemd 0x4A2CD0 CStreamClass::Write(void const *, ULONG, ULONG *)
long OPENYR_SYSTEM_CALL CStreamClass::Write(void const * buffer, unsigned long count, unsigned long * written)
{
	int const given = static_cast<int>(count);
	if (buffer == nullptr) {
		return Pointer;
	}
	if (given < 0) {
		return BadArgument;
	}
	if (Stream == nullptr || Reading) {
		return Fail;
	}
	Writing = true;
	if (given == 0) {
		return 0;
	}
	if (written != nullptr) {
		*written = 0;
	}
	unsigned char const * from = static_cast<unsigned char const *>(buffer);
	int left = given;
	if (Available > 0) {
		int const room = BlockSize - Available;
		int const moved = left < room ? left : room;
		std::memmove(Buffer + Available, from, static_cast<std::size_t>(moved));
		Available += moved;
		from += moved;
		left -= moved;
		if (Available == BlockSize) {
			long const result = Flush_Block(Buffer, BlockSize);
			if (Failed(result)) {
				return result;
			}
			Available = 0;
		}
	}
	while (left >= BlockSize) {
		long const result = Flush_Block(from, BlockSize);
		if (Failed(result)) {
			return result;
		}
		left -= BlockSize;
		from += BlockSize;
	}
	if (left > 0) {
		std::memmove(Buffer, from, static_cast<std::size_t>(left));
		Available = left;
	}
	if (written != nullptr) {
		*written = count;
	}
	return 0;
}

// The pass-on slots. The executable raises a COM error (E_POINTER through
// _com_issue_error) when no stream is linked; here that is answered.

// gamemd 0x4A2E00 CStreamClass::Seek(LARGE_INTEGER, DWORD, ULARGE_INTEGER *)
long OPENYR_SYSTEM_CALL CStreamClass::Seek(long long move, unsigned long origin, unsigned long long * position)
{
	if (Reading || Writing) {
		return Fail;
	}
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->Seek(move, origin, position); // slot +0x14
}

// gamemd 0x4A2E50 CStreamClass::SetSize(ULARGE_INTEGER)
long OPENYR_SYSTEM_CALL CStreamClass::SetSize(unsigned long long size)
{
	if (Reading || Writing) {
		return Fail;
	}
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->SetSize(size); // slot +0x18
}

// gamemd 0x4A2EA0 CStreamClass::CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *)
long OPENYR_SYSTEM_CALL CStreamClass::CopyTo(Platform::StorageStream * target, unsigned long long count, unsigned long long * read,
	unsigned long long * written)
{
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->CopyTo(target, count, read, written); // slot +0x1C
}

// gamemd 0x4A2EE0 CStreamClass::Commit(DWORD)
long OPENYR_SYSTEM_CALL CStreamClass::Commit(unsigned long flags)
{
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->Commit(flags); // slot +0x20
}

// gamemd 0x4A2F10 CStreamClass::Revert()
long OPENYR_SYSTEM_CALL CStreamClass::Revert()
{
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->Revert(); // slot +0x24
}

// gamemd 0x4A2F40 CStreamClass::LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD)
long OPENYR_SYSTEM_CALL CStreamClass::LockRegion(unsigned long long offset, unsigned long long count, unsigned long kind)
{
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->LockRegion(offset, count, kind); // slot +0x28
}

// gamemd 0x4A2F80 CStreamClass::UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD)
long OPENYR_SYSTEM_CALL CStreamClass::UnlockRegion(unsigned long long offset, unsigned long long count, unsigned long kind)
{
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->UnlockRegion(offset, count, kind); // slot +0x2C
}

// gamemd 0x4A2FC0 CStreamClass::Stat(STATSTG *, DWORD)
long OPENYR_SYSTEM_CALL CStreamClass::Stat(void * statistics, unsigned long flags)
{
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->Stat(statistics, flags); // slot +0x30
}

// gamemd 0x4A2FF0 CStreamClass::Clone(IStream **)
long OPENYR_SYSTEM_CALL CStreamClass::Clone(Platform::StorageStream ** out)
{
	if (Stream == nullptr) {
		return Pointer;
	}
	return Stream->Clone(out); // slot +0x34
}

// gamemd 0x4A3020 CStreamClass::Flush_Block(void const *, int) (?)
long CStreamClass::Flush_Block(unsigned char const * data, int length)
{
	unsigned int packed = static_cast<unsigned int>(length); // the size word starts as the length
	LZO::lzo1x_1_compress(data, static_cast<unsigned int>(length), Packed, &packed, Work); // 0x55BB90
	BlockLength = BlockSize; // +0x28, the same for every block
	PackedSize = static_cast<int>(packed); // +0x24
	if (Stream == nullptr) {
		return Pointer; // _com_issue_error in the executable; no caller gets here without a stream
	}
	unsigned char header[8];
	Put32(header, PackedSize);
	Put32(header + 4, BlockLength);
	unsigned long written = 0;
	long result = Stream->Write(header, 8, &written); // slot +0x10
	if (Failed(result)) {
		return result;
	}
	if (written != 8) {
		return Fail;
	}
	result = Stream->Write(Packed, packed, &written);
	if (Failed(result)) {
		return result;
	}
	return written != packed ? Fail : 0;
}

// gamemd 0x4A30E0 CStreamClass::Flush_Buffer() (?)
long CStreamClass::Flush_Buffer()
{
	if (!Writing || Available <= 0) { // +0x11, +0x14
		return 0;
	}
	if (Stream == nullptr) { // +0x08
		return static_cast<long>(0x80004005u);
	}
	return Flush_Block(Buffer, Available); // 0x4A3020; +0x18
}
