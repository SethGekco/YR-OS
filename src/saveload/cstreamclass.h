#pragma once

#include "core/basicstructures.h"
#include "platform/storage.h"
#include "saveload/ilinkstream.h"

// The stream a saved game's objects are written through and read back from
// (RTTI name CStreamClass, 0x2C bytes; made by class id,
// {B48FA168-646F-11D2-9B74-00104B972FE8} at 0x7E9540, through its class
// object TClassFactory<CStreamClass>). It is an IStream (vtable 0x7E5DAC)
// over another stream, the one Link_Stream ties it to (ILinkStream, the
// vtable 0x7E5D94 at +0x04): what is written to it is gathered in 64 KB
// blocks, each packed with LZO (runtime/lzo.h) and written to the linked
// stream as an 8-byte header (the packed size, then 0x10000) and the
// packed bytes; reading unpacks block by block. One object either writes or
// reads: the first Write or Read decides, and the other then fails.
//
// The executable's names: none (the class name is the RTTI's); the slot
// names are IStream's and ILinkStream's.
class CStreamClass final : public Platform::StorageStream, public ILinkStream
{
public:
	// The size of a block: the buffers' size and the most a block holds.
	static constexpr int BlockSize = 0x10000;

	// No stream, no reference, neither reading nor writing, nothing
	// buffered; the three buffers allocated; the header's packed size
	// 0xFFFF (its block length is not set).
	CStreamClass();

	// Slot 14 (+0x38) of the IStream vtable, the deleting destructor (the
	// plain one is 0x4A2880). With a stream linked: a block still buffered
	// for writing is flushed (its answer dropped), and the stream committed;
	// when that worked it is released and forgotten. The buffers are freed;
	// a stream still held (its commit failed) is released then.
	virtual ~CStreamClass();

	// IUnknown, slots 0 to 2 (also reached through the ILinkStream vtable's
	// thunks, which take 4 off the interface pointer). QueryInterface:
	// 0x80004003 (E_POINTER) without `out`; `*out` is cleared, then set
	// to the object (its StorageStream pointer; its StorageUnknown pointer
	// for IUnknown) for IUnknown and IStream, to its ILinkStream for
	// ILinkStream; any other id answers 0x80004002 (E_NOINTERFACE). A
	// found interface gets one more reference (AddRef). AddRef and
	// Release count the object in LocomotionClass::LocomotorCount
	// (0xABCD3C, the count of the game's COM objects) and in RefCount
	// (interlocked); Release deletes the object at none. Both answer the
	// new count.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// Slot 3 (+0x0C): `count` bytes into `buffer`, unpacking blocks of
	// the linked stream as needed. 0x80004003 (E_POINTER) without
	// `buffer`, 0x80070057 (E_INVALIDARG) for a negative count (as a
	// 32-bit value), 0x80004005 (E_FAIL) without a stream or while
	// writing. Reading starts here (Reading). A block whose header or
	// packed bytes come short answers E_FAIL; a failed read of the
	// linked stream answers its HRESULT. `*read` (when given) is 0 first
	// and `count` once all came (quirk kept: never a short count). The
	// unpacked block is taken to be as long as its header says (always
	// 0x10000 in what Flush_Block writes, so after a shorter last block
	// the reader is handed whatever the buffer held after it; the game
	// never reads that far).
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override;

	// Slot 4 (+0x10): `count` bytes from `buffer`. The same failures as
	// Read (E_FAIL while reading); writing starts here (Writing). No bytes:
	// 0 at once (`*written` untouched). Otherwise `*written` is 0 first;
	// the bytes fill the buffered block (flushed when full), whole blocks
	// go out straight from `buffer`, the rest is buffered. A failed flush
	// answers its HRESULT. `*written` is `count` at the end.
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override;

	// Slots 5 and 6 (+0x14, +0x18): passed on to the linked stream, but
	// 0x80004005 (E_FAIL) once reading or writing began.
	long OPENYR_SYSTEM_CALL Seek(long long move, unsigned long origin, unsigned long long * position) override;
	long OPENYR_SYSTEM_CALL SetSize(unsigned long long size) override;

	// Slots 7 to 13 (+0x1C .. +0x34): passed on to the linked stream as
	// they come.
	long OPENYR_SYSTEM_CALL CopyTo(Platform::StorageStream * target, unsigned long long count, unsigned long long * read,
		unsigned long long * written) override;
	long OPENYR_SYSTEM_CALL Commit(unsigned long flags) override;
	long OPENYR_SYSTEM_CALL Revert() override;
	long OPENYR_SYSTEM_CALL LockRegion(unsigned long long offset, unsigned long long count, unsigned long kind) override;
	long OPENYR_SYSTEM_CALL UnlockRegion(unsigned long long offset, unsigned long long count, unsigned long kind) override;
	long OPENYR_SYSTEM_CALL Stat(void * statistics, unsigned long flags) override;
	long OPENYR_SYSTEM_CALL Clone(Platform::StorageStream ** out) override;

	// ILinkStream slot 3 (+0x0C): 0x80004003 (E_POINTER) for null,
	// 0x80004005 (E_FAIL) when a stream is linked already. Otherwise the
	// IStream of `stream` is asked for and kept (one reference); 0 (S_OK)
	// even when `stream` has none (quirk kept: no stream is then linked).
	long OPENYR_SYSTEM_CALL Link_Stream(Platform::StorageUnknown * stream) override;

	// ILinkStream slot 4 (+0x10): a block still buffered for writing is
	// flushed first (its answer dropped; quirk kept: Available stays, so a
	// later link and unlink flushes the same bytes again). 0x80004005
	// (E_FAIL) without a stream. `*stream` (when given) gets it with one
	// more reference. The stream is committed: a failure is answered and
	// the stream stays linked; otherwise it is released and forgotten, 0.
	long OPENYR_SYSTEM_CALL Unlink_Stream(Platform::StorageStream ** stream) override;

	// (?) A block out: `length` bytes of `data` packed into Packed, the
	// header set (the packed size, and quirk kept: 0x10000 as the block's
	// length even for a shorter block), then the 8 header bytes and the
	// packed bytes written to the linked stream. A failed write answers
	// its HRESULT, a short one 0x80004005 (E_FAIL); else 0. Named by
	// behavior.
	long Flush_Block(unsigned char const * data, int length);

	// (?) While writing (Writing) with bytes buffered (Available over 0):
	// 0x80004005 (E_FAIL) without a linked stream, else Flush_Block's
	// answer for them (Available kept). 0 otherwise. No caller in the
	// executable (its users have the steps in line). Named by behavior.
	long Flush_Buffer();

	// The class id the class object is registered under (0x7E9540).
	static constexpr ClassID CLSID{0xB48FA168u, 0x646F, 0x11D2, {0x9B, 0x74, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};

	Platform::StorageStream * Stream; // +0x08  the linked stream (a _com_ptr_t<IStream>)
	long RefCount;                    // +0x0C
	bool Reading;                     // +0x10
	bool Writing;                     // +0x11
	int Available;                    // +0x14  reading: the bytes of the block not read yet; writing: the bytes buffered
	unsigned char * Buffer;           // +0x18  the block, unpacked (BlockSize bytes)
	unsigned char * Packed;           // +0x1C  the block, packed (see the constructor for its size)
	void * Work;                      // +0x20  the packer's dictionary (LZO::WorkSize bytes)
	int PackedSize;                   // +0x24  the header: the packed bytes of the block
	int BlockLength;                  // +0x28  the header: the bytes it unpacks to
};
