#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion: stands in for the two ole32 imports
// LocomotionClass::CreateInstance (0x41C250) calls. The game registers a
// class factory per locomotor with the COM library and creates locomotors
// by class id; here a creator function is registered per class id instead.

// What a registered creator does: makes a new object of its class and
// answers the interface `interfaceId` of it in `*out` (with one reference),
// returning 0 (S_OK) or a failure HRESULT with `*out` null.
using Platform_ComCreator = long (*)(ClassID const & interfaceId, void ** out);

// Registers `creator` for `classId` (replacing an earlier registration).
void Platform_RegisterComClass(ClassID const & classId, Platform_ComCreator creator);

// Forgets every registration (the tests).
void Platform_ClearComClasses();

// CoCreateInstance: 0x80004003 (E_POINTER) for a null `out`; `*out` is
// cleared first; 0x80040110 (CLASS_E_NOAGGREGATION) with an outer object;
// 0x80040154 (REGDB_E_CLASSNOTREG) for a class nobody registered; else the
// creator's answer. `context` (CLSCTX) is not looked at: every class lives
// in this process.
long Platform_CoCreateInstance(ClassID const & classId, void * outer, unsigned context, ClassID const & interfaceId, void ** out);

// OleRun: an object in this process is always running; 0 (S_OK), or
// 0x80070057 (E_INVALIDARG) for null.
long Platform_OleRun(void * unknown);

// Whether two ids are the same 16 bytes.
bool Platform_SameId(ClassID const & left, ClassID const & right);

// The stream the save-game code reads and writes objects through (the
// platform's IStream, {0000000C-0000-0000-C000-000000000046}). Only the two
// methods the game calls are declared, in the interface's order after
// IUnknown: Read is slot 3 (+0x0C) and Write slot 4 (+0x10); both answer an
// HRESULT (negative as a 32-bit value on failure) and store the number of
// bytes moved in the last argument when it is given (the game always
// passes null). The game never keeps or releases a stream it is handed, so
// the IUnknown part is left out.
struct IStream
{
	virtual long Read(void * buffer, unsigned long count, unsigned long * read) = 0;                  // +0x0C
	virtual long Write(void const * buffer, unsigned long count, unsigned long * written) = 0;        // +0x10

protected:
	~IStream() = default;
};

// OleLoadFromStream: reads the class id an object was saved under (16
// bytes: 0x8003001E, STG_E_READFAULT, when the stream has fewer), makes an
// object of that class (Platform_CoCreateInstance, asked for
// `interfaceId`), and has it load itself from the stream. `*out` gets the
// interface, with one reference, also when the load failed; the load's
// HRESULT is the answer. 0x80070057 (E_INVALIDARG) without a stream or
// `out`. Every class of this registry is a locomotor, one object standing
// for all its interfaces, so the new object is loaded as a
// LocomotionClass.
long Platform_OleLoadFromStream(IStream * stream, ClassID const & interfaceId, void ** out);

class LocomotionClass;

// OleSaveToStream: writes the class id the object names (its GetClassID,
// 16 bytes) and has the object save itself to the stream with the dirty
// flag cleared (Save(stream, TRUE)). 0x80070057 (E_INVALIDARG) without an
// object or a stream; a failed GetClassID or write is the answer as it
// comes; otherwise the Save's HRESULT. Like Platform_OleLoadFromStream it
// takes every object for a locomotor.
long Platform_OleSaveToStream(LocomotionClass * object, IStream * stream);
