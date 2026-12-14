#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion: the input method (IMM32) and code page
// calls of the owner-drawn dialogs' text input (wave 14a, dialog pass).
// There is no input method on the host: each IMM call goes to the handler
// a test installs; without one it answers what IMM32 answers for no
// composition (0) and records nothing. The code page conversion widens one
// byte to one unit, as the other conversions of this port do
// (text/convert.h), unless a handler is installed.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's. MultiByteToWideChar converts with the system's code page
// (the host widens byte for byte, a stand-in).
namespace Platform {

// ImmNotifyIME (the import thunk 0x7C8A28): tells the input method of
// `context` (an HIMC) about `action` (0x15 NI_COMPOSITIONSTR) with `index`
// (4 CPS_CANCEL) and `value`. Nonzero when done.
int Ime_Notify(void * context, unsigned action, unsigned index, unsigned value);
extern int (*ImeNotifyHandler)(void * context, unsigned action, unsigned index, unsigned value);

// ImmGetCompositionStringA (the import thunk 0x7C8A34): copies the part
// `index` (8 GCS_COMPSTR, 0x80 GCS_CURSORPOS) of the composition of
// `context` into `buffer` (at most `length` bytes; nothing for a null
// buffer) and answers its length in bytes (for GCS_CURSORPOS the cursor's
// position); negative on errors, 0 without a composition.
long Ime_Get_Composition_String(void * context, unsigned index, void * buffer, unsigned length);
extern long (*ImeCompositionHandler)(void * context, unsigned index, void * buffer, unsigned length);

// ImmAssociateContext (the import thunk 0x7C8A1C): `context` (an HIMC;
// null: none) becomes the input method context of `window`; answers the
// one it had. Without a handler nothing is recorded and null answers.
void * Ime_Associate_Context(void * window, void * context);
extern void * (*ImeAssociateHandler)(void * window, void * context);

// MultiByteToWideChar (0x7E11C4) with CP_ACP and no flags: widens `length`
// bytes of `text` (-1: up to and with its terminator) into `out` (at most
// `capacity` units) and answers the units written; 0 when they do not fit
// (what fits is written) or for no bytes at all. A `capacity` of 0 only
// counts.
int Multi_Byte_To_Wide(char const * text, int length, WideChar * out, int capacity);
extern int (*MultiByteToWideHandler)(char const * text, int length, WideChar * out, int capacity);

// Not the executable's (Library Delta 2): a typed byte (an ANSI WM_CHAR)
// as the character the current keyboard layout means, through the
// layout's ANSI code page (GetKeyboardLayout, LOCALE_IDEFAULTANSICODEPAGE,
// MultiByteToWideChar); the byte itself when it cannot be converted.
WideChar Typed_Char_To_Wide(unsigned char byte);
extern WideChar (*TypedCharHandler)(unsigned char byte);

} // namespace Platform
