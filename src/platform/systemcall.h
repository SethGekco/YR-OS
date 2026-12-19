#pragma once

// Platform shim, not a conversion: the calling convention of a function
// the system hands over (GetProcAddress's answer, an export of a DLL):
// WINAPI, __stdcall, on 32-bit Windows, where the callee takes its
// arguments off the stack and a caller that does it again unbalances it;
// empty elsewhere (64-bit and the host have one convention). A pointer
// type for such a function puts it before the star:
// `using Proc = int (OPENYR_SYSTEM_CALL *)(void * process);`.
// A test's stand-in for such a function is declared with it as well.
// A COM interface as the executable's IDL-made headers declare it
// (MIDL_INTERFACE, __declspec(novtable)): its own constructor and
// destructor store no vtable, so a class built on it stores only its own
// (AbstractClass's constructors store none for IPersistStream or
// IRTTITypeInfo, AircraftClass's none for IFlyControl). Only Microsoft's
// compiler has the attribute; it changes no behavior.
#if defined(_MSC_VER)
#define OPENYR_NOVTABLE __declspec(novtable)
#else
#define OPENYR_NOVTABLE
#endif

#if defined(_WIN32) && (defined(__i386__) || defined(_M_IX86))
#define OPENYR_SYSTEM_CALL __stdcall
#else
#define OPENYR_SYSTEM_CALL
#endif

// The executable's conventions where they are not the build's own, for the
// byte match (tools/vc6) only: OPENYR_CALLBACK for a function the system
// calls back (WNDPROC, DLGPROC, WNDENUMPROC, a thread's start routine:
// CALLBACK, __stdcall), OPENYR_FASTCALL for a function of the audio
// library's C code made a member here (the object in ECX, the first
// argument in EDX). The platform calls them through its own pointer types,
// marked alike, so the other builds keep their one convention: only
// Microsoft's 32-bit compiler gets them, and they change no behavior.
#if defined(_MSC_VER) && defined(_M_IX86)
#define OPENYR_CALLBACK __stdcall
#define OPENYR_FASTCALL __fastcall
#else
#define OPENYR_CALLBACK
#define OPENYR_FASTCALL
#endif
