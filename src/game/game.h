#pragma once

#include "runtime/structures.h"

// Free functions of the game that YRpp lists under Game:: (Unsorted.h). The
// variables are in game/globals.h.
namespace Game {

// Half of [AudioVisual] Gravity: the rate floating things (parachutes,
// debris) fall at. The executable leaves the product on the x87 stack;
// halving is exact, so a double carries it.
double GetFloaterGravity();

// (?) What is added to the depth of an explosion animation at `coords`: -15
// wherever it is (the position is not looked at). Named by behavior: every
// caller hands the answer to the AnimClass constructor as its ZAdjust.
int GetExplosionZAdjust(CoordStruct coords);

// The audio clock: what the installed AudioGetTimeCallback (globals.h)
// answers, 0 while none is installed.
unsigned long long AudioGetTime();

// (?) Asks about the processor: runs the two tests of platform/cpu.h
// (CPU::DetectMMX, then CPU::DetectCMOV), stores whether MMX is there in
// `*hasMMX` and the processor family (CPU::Family, read as a signed byte)
// in `*family`, and, when `vendor` is not null, copies up to `size`
// characters of the vendor text into it (strncpy: zero-filled, not
// terminated when the text is as long as the buffer). The family's address
// arrives in ECX and the flag's in EDX; neither is checked for null. Named
// by behavior.
void IdentifyProcessor(int * family, bool * hasMMX, char * vendor, int size);

// (?) A predicate that always answers no (`xor al, al; ret`); whatever it
// once asked is compiled out. The map's cell allocation calls it and drops
// the answer; the light sources' update chooses its next pause by it (50
// rather than 1). Named by behavior.
bool AlwaysFalse();

// (?) Ends the program with exit code `code` (the C runtime's exit,
// 0x7CBDDC: atexit functions and static destructors run). A __fastcall
// function (the code in ECX). Named by behavior.
[[noreturn]] void Exit(int code);

// (?) The shutdown before an emergency exit: ShutdownState becomes 1 and
// WM_DESTROY (2) is posted to the main window; while the window exists
// the message pump (0x5D4D50) runs until ShutdownState is no longer 1.
// Then the automation object's registration is revoked (once; it becomes
// -1), the object is disconnected and OLE closed; the mouse is released
// (slot 5) and deleted, the pointer cleared; an allocated MouseShape is
// freed (see the body) and no longer allocated; WM_QUIT is posted (code
// 0), and the network interface (0x5DA720) and the game's data (0x6BE1C0)
// are freed. Named by behavior.
void ShutDown();

// (?) Clears 0xA8D610 and deletes the network interface (YRpp
// WinsockInterfaceClass::Instance, 0x887628; not declared here), clearing
// the pointer. Not converted (34 bytes; the class is not declared): a
// pending seam (runtime/pending.h) whose test handler has the signature
// void(). Named by behavior.
void FreeNetworkInterface();

// (?) Frees the game's data at the end (2,697 bytes, 42 callees, among
// them 0x5DA720). Not converted: a pending seam whose test handler has
// the signature void(). Named by behavior.
void FreeGameData();

// (?) WinMain's "Init Encryption Keys" step (0x6BD71D .. 0x6BD7C5 inside
// WinMain 0x6BB9A0, not a function of its own; WinMain is not converted):
// the key text built into the game (0x7E1A80, a [PublicKey] block) is read
// through a RAMFileClass into an INIClass (Load without comments), and
// MixFileClass::ArchiveKey becomes its GetPKey(true): the exponent 65537
// and a 319-bit modulus. The log lines around it are compiled out. Named
// by behavior.
void InitEncryptionKeys();

// The game's idle work while something waits on the clock (YRpp's name):
// the sound and the network sessions are serviced (323 bytes, with the
// 2,352 bytes of 0x48D1E0 for an internet game). Not converted: a pending
// seam (runtime/pending.h) whose test handler has the signature void().
// Fade_Palette_To gets its address from NukeStrikeAt (0x4251F0).
void CallBack();

} // namespace Game
