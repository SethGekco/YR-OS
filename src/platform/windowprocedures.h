#pragma once

#include "platform/systemcall.h"
#include <cstdint>

// Platform shim, not a conversion (wave 28b): how the window and dialog
// procedures the game names reach the system. The game names a procedure
// as the executable does, by an address: the owner-draw procedures by the
// executable's own (OwnerDraw::DefaultHandler and the rest of that enum,
// ui/ownerdraw.h), the others by the C++ function's address (a
// WindowProcedure). On Windows each such procedure gets a __stdcall
// trampoline of its own (one per procedure, made the first time) that hands
// the system's four arguments on to the converted function; an address
// that is neither (a system procedure, what SetWindowLongA answered for a
// control) is the system's already and passes as it is. On the host there
// is no system: both directions answer the address unchanged.
namespace Platform {

// A converted window or dialog procedure (WNDPROC, DLGPROC: __stdcall in
// the executable).
using WindowProcedure = std::intptr_t (OPENYR_CALLBACK *)(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The address the system is given for the game's procedure `procedure`
// (0 stays 0).
std::uintptr_t System_Procedure(std::uintptr_t procedure);

// The game's name for the system's procedure address `system` (what
// GetWindowLongA or SetWindowLongA answered): the procedure a trampoline
// hands on to, any other address as it is.
std::uintptr_t Game_Procedure(std::uintptr_t system);

} // namespace Platform

namespace Platform {

// The converted procedure the executable's address `address` names (the
// owner-draw procedures of OwnerDraw's enum: DefaultHandler 0x610CA0 to
// NewEditDefaultHandler 0x60D520), null for any other address.
WindowProcedure Converted_Procedure_At(std::uintptr_t address);

} // namespace Platform
