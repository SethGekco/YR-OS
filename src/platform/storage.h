#pragma once

#include "core/basicstructures.h"
#include "platform/com.h"

// Platform shim, not a conversion: the COM structured storage (OLE32's
// compound files) the saved games are kept in (wave 15b, upper range). A
// saved game is a storage holding streams and the summary property set;
// SavegameInformation::Write and Read (0x6812E0, 0x681840) and
// ReadFromFile (0x67FD20) are the first converted code that uses it.
//
// Only the interfaces and the methods the converted code calls are
// declared, each with the offset of its slot in the platform's vtable
// (the C++ layout here is not the platform's). There is no compound-file
// implementation on the host: opening a file goes to the handler a test
// (or a later file layer) installs; the tests make their storages in
// memory.
//
// Wave 28d: on Windows (_WIN32), without a handler, StgOpenStorage,
// StgCreateDocfile, CoFileTimeNow and WideCharToMultiByte are the real
// calls (platform/comsystem.h) with the executable's arguments, and the
// storage, its streams and property sets come back in adapters from the
// interfaces below to the system's IStorage, IStream, IPropertySetStorage
// and IPropertyStorage: a game saved on Windows is a real compound file.
// What is said below of no handler is the host's. A stream's CopyTo to a
// stream of the game's own (not the system's) reads and writes through
// it (Modelling).

namespace Platform {

// HRESULTs the converted code passes or a storage answers.
constexpr long StorageOk = 0;                                               // S_OK
constexpr long StorageFalse = 1;                                            // S_FALSE
constexpr long StorageNoInterface = static_cast<long>(0x80004002u);         // E_NOINTERFACE
constexpr long StoragePointer = static_cast<long>(0x80004003u);             // E_POINTER
constexpr long StorageFail = static_cast<long>(0x80004005u);                // E_FAIL
constexpr long StorageInvalidArgument = static_cast<long>(0x80070057u);     // E_INVALIDARG
constexpr long StorageInvalidFunction = static_cast<long>(0x80030001u);     // STG_E_INVALIDFUNCTION
constexpr long StoragePathNotFound = static_cast<long>(0x80030003u);        // STG_E_PATHNOTFOUND
constexpr long StorageFileNotFound = static_cast<long>(0x80030002u);        // STG_E_FILENOTFOUND
constexpr long StorageFileAlreadyExists = static_cast<long>(0x80030050u);   // STG_E_FILEALREADYEXISTS
constexpr long StorageInvalidParameter = static_cast<long>(0x80030057u);    // STG_E_INVALIDPARAMETER

// Whether an HRESULT is a failure: negative as a 32-bit value (a long is
// wider than that on some hosts; platform/com.h's callers test the same
// way).
inline bool Storage_Failed(long result)
{
	return static_cast<int>(result) < 0;
}

// The access modes (STGM) the converted code passes.
constexpr unsigned long StorageRead = 0x0;            // STGM_READ
constexpr unsigned long StorageReadWrite = 0x2;       // STGM_READWRITE
constexpr unsigned long StorageShareExclusive = 0x10; // STGM_SHARE_EXCLUSIVE
constexpr unsigned long StorageCreate = 0x1000;       // STGM_CREATE
// What the save passes: STGM_CREATE | STGM_SHARE_EXCLUSIVE | STGM_READWRITE.
constexpr unsigned long StorageCreateExclusive = StorageCreate | StorageShareExclusive | StorageReadWrite; // 0x1012

// The property types (VARTYPE) the summary uses.
constexpr unsigned short PropertyEmpty = 0;        // VT_EMPTY: no such property
constexpr unsigned short PropertyLong = 3;         // VT_I4
constexpr unsigned short PropertyWideText = 0x1F;  // VT_LPWSTR
constexpr unsigned short PropertyFileTime = 0x40;  // VT_FILETIME

// IUnknown: the reference count and the interface look-up every storage
// object has. Release (+0x08) answers the count left; the object goes away
// at 0.
struct StorageUnknown
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                         // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                        // +0x08

protected:
	~StorageUnknown() = default;
};

// A stream of a storage: the stream the objects' Save and Load already take
// (IStream of platform/com.h: Read +0x0C, Write +0x10) with its IUnknown
// part and Commit. Reading past the end answers S_OK and moves only the
// bytes there are (the game never asks how many).
//
// The rest of IStream is declared for the save stream (CStreamClass), which
// passes each call on to the stream it is linked to: Seek (+0x14) moves the
// position (`origin` 0 from the start, 1 from the position, 2 from the
// end) and stores the new one in `*position` when it is given; SetSize
// (+0x18) makes the stream that long; CopyTo (+0x1C) moves `count` bytes
// from the position on into `target`, storing the bytes read and written;
// Revert (+0x24) drops what was not committed; LockRegion and UnlockRegion
// (+0x28, +0x2C) lock a range (`kind` LOCKTYPE); Stat (+0x30) fills a
// STATSTG (`statistics`, not declared: 0x48 bytes on the platform); Clone
// (+0x34) answers a second stream over the same bytes with its own
// position (one reference). 64-bit positions and counts are
// LARGE_INTEGER / ULARGE_INTEGER.
struct StorageStream : StorageUnknown, IStream
{
	virtual long OPENYR_SYSTEM_CALL Seek(long long move, unsigned long origin, unsigned long long * position) = 0;               // +0x14
	virtual long OPENYR_SYSTEM_CALL SetSize(unsigned long long size) = 0;                                                         // +0x18
	virtual long OPENYR_SYSTEM_CALL CopyTo(StorageStream * target, unsigned long long count, unsigned long long * read,
		unsigned long long * written) = 0;                                                                     // +0x1C
	virtual long OPENYR_SYSTEM_CALL Commit(unsigned long flags) = 0;                                                              // +0x20
	virtual long OPENYR_SYSTEM_CALL Revert() = 0;                                                                                 // +0x24
	virtual long OPENYR_SYSTEM_CALL LockRegion(unsigned long long offset, unsigned long long count, unsigned long kind) = 0;      // +0x28
	virtual long OPENYR_SYSTEM_CALL UnlockRegion(unsigned long long offset, unsigned long long count, unsigned long kind) = 0;    // +0x2C
	virtual long OPENYR_SYSTEM_CALL Stat(void * statistics, unsigned long flags) = 0;                                             // +0x30
	virtual long OPENYR_SYSTEM_CALL Clone(StorageStream ** out) = 0;                                                              // +0x34

protected:
	~StorageStream() = default;
};

// IStorage: the streams of a storage by name. CreateStream (+0x0C) fails
// with STG_E_FILEALREADYEXISTS for a name in use unless the mode has
// STGM_CREATE; OpenStream (+0x10) fails with STG_E_FILENOTFOUND for a name
// not in use. What a null name does is the storage's answer. Both store
// the new stream (one reference) in `*out`, null on failure.
struct Storage : StorageUnknown
{
	virtual long OPENYR_SYSTEM_CALL CreateStream(WideChar const * name, unsigned long mode, unsigned long reserved1, unsigned long reserved2,
		StorageStream ** out) = 0; // +0x0C
	virtual long OPENYR_SYSTEM_CALL OpenStream(WideChar const * name, void * reserved1, unsigned long mode, unsigned long reserved2,
		StorageStream ** out) = 0; // +0x10
	// Commit (+0x24): what was written to the storage made lasting
	// (`flags` STGC); the game passes 0.
	virtual long OPENYR_SYSTEM_CALL Commit(unsigned long flags) = 0; // +0x24

protected:
	~Storage() = default;
};

// PROPSPEC: a property named by its id (kind 1, PRSPEC_PROPID); the game
// never names one by text.
struct PropertySpec
{
	unsigned long Kind; // +0x00
	unsigned long Id;   // +0x04
};

// PROPVARIANT, the three kinds the summary uses. A text read back
// (ReadMultiple) stays the property storage's: the game never frees it
// (the original leaks the copy OLE32 allocates for it; the shim's property
// storage keeps the text and lends it).
struct PropertyVariant
{
	unsigned short Type = PropertyEmpty; // +0x00
	unsigned short Reserved[3] = {};     // +0x02
	union
	{
		long Long;
		unsigned FileTime[2];
		WideChar const * WideText;
	} Value{};                           // +0x08
};

// IPropertyStorage: one property set. ReadMultiple (+0x0C) answers S_FALSE
// when none of the properties asked for exists (each missing one comes back
// VT_EMPTY); WriteMultiple (+0x10) keeps a copy of each value (the text
// too). `firstId` is the first id for properties named by text (none
// here).
struct PropertyStorage : StorageUnknown
{
	virtual long OPENYR_SYSTEM_CALL ReadMultiple(unsigned long count, PropertySpec const * specs, PropertyVariant * values) = 0; // +0x0C
	virtual long OPENYR_SYSTEM_CALL WriteMultiple(unsigned long count, PropertySpec const * specs, PropertyVariant const * values,
		unsigned long firstId) = 0; // +0x10

protected:
	~PropertyStorage() = default;
};

// IPropertySetStorage: the property sets of a storage by format id. Create
// (+0x0C) makes one (replacing an old one with STGM_CREATE); Open (+0x10)
// fails with STG_E_FILENOTFOUND for a set that is not there.
struct PropertySetStorage : StorageUnknown
{
	virtual long OPENYR_SYSTEM_CALL Create(ClassID const & formatId, ClassID const * classId, unsigned long flags, unsigned long mode,
		PropertyStorage ** out) = 0; // +0x0C
	virtual long OPENYR_SYSTEM_CALL Open(ClassID const & formatId, unsigned long mode, PropertyStorage ** out) = 0; // +0x10

protected:
	~PropertySetStorage() = default;
};

// IID_IUnknown, {00000000-0000-0000-C000-000000000046} (0x7F7C90, again at
// 0x817BC0).
extern ClassID const UnknownId;
// IID_IStream, {0000000C-0000-0000-C000-000000000046} (0x7F7CF0, again at
// 0x81FC50). The shim's StorageStream is the IUnknown and IStream parts
// together: a stream asked for IStream answers its StorageStream pointer,
// asked for IUnknown its StorageUnknown pointer (QueryInterface's `void *`
// is to be read back as that type).
extern ClassID const StreamId;
// IID_IPersistStream, {00000109-0000-0000-C000-000000000046} (0x7F7C80).
extern ClassID const PersistStreamId;

// IID_IPropertySetStorage, {0000013A-0000-0000-C000-000000000046}
// (0x7F7D00).
extern ClassID const PropertySetStorageId;
// FMTID_SummaryInformation, {F29F85E0-4FF9-1068-AB91-08002B27B3D9}
// (0x7F7D10): the summary property set the saved game's description is
// kept in.
extern ClassID const SummaryInformationId;

// StgOpenStorage (ole32, 0x7E15E4) with no priority storage, no exclusions
// and no reserved word: opens the compound file `name` in `mode` and
// stores it (one reference) in `*out`. Answers what the installed handler
// answers; without one there are no compound files here:
// STG_E_FILENOTFOUND with `*out` null.
long Stg_Open_Storage(WideChar const * name, unsigned long mode, Storage ** out);
extern long (*StgOpenStorageHandler)(WideChar const * name, unsigned long mode, Storage ** out);

// StgCreateDocfile (ole32, 0x7E15C8) with no reserved word: makes the
// compound file `name` in `mode` and stores it (one reference) in `*out`.
// Answers what the installed handler answers; without one there are no
// compound files here: STG_E_PATHNOTFOUND with `*out` null.
long Stg_Create_Docfile(WideChar const * name, unsigned long mode, Storage ** out);
extern long (*StgCreateDocfileHandler)(WideChar const * name, unsigned long mode, Storage ** out);

// CoFileTimeNow (ole32, 0x7E15E8): the time now as a FILETIME (100 ns
// steps since 1601, low word first) into `time`; S_OK. The installed
// handler's time when there is one (the tests), else the host's clock.
long File_Time_Now(unsigned * time);
extern void (*FileTimeNowHandler)(unsigned * time);

// WideCharToMultiByte (0x7E124C) with CP_ACP, no flags and no default
// character: narrows `length` units of `text` (-1: up to and with its
// terminator) into `out` (at most `capacity` bytes), each unit to its low
// byte as the other conversions of this port do (text/convert.h), and
// answers the bytes written; 0 when they do not fit (what fits is
// written) or for no units at all. A `capacity` of 0 only counts. Kept
// beside the storage calls that use it (MERGE: with
// Platform::Multi_Byte_To_Wide of platform/ime.h).
int Wide_To_Multi_Byte(WideChar const * text, int length, char * out, int capacity);

} // namespace Platform
