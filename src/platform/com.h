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
