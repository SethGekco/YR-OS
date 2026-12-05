#pragma once

struct ModemRegistryEntry;

// The modem descriptions the null-modem manager reads from the Windows
// registry (wave 22a, lobby pass). Every registry call goes through the
// lobby's key tree (lobby/registrykeys.h). Named by behavior.
namespace ModemRegistry {

// (?) The subkey of `key` named `name` (ignoring case, _stricmp) opened for
// reading (0x7741C0, a __fastcall: `key` in ECX, `name` in EDX): the
// key's subkeys are counted (RegQueryInfoKeyA) and enumerated by index
// into a buffer of the longest name + 16 (the class buffer of the longest
// class + 1, whose size the enumeration overwrites and never restores -
// quirk kept, unseen here as classes are empty); the first whose name is
// `name` and that opens (RegOpenKeyExA, KEY_READ) is the answer. `close`
// closes `key` on the way out, found or not - but not when the key
// information cannot be read (quirk kept). Null when none.
void * Open_Subkey(void * key, char const * name, bool close);

// (?) The key below `key` (ECX), at any depth, whose REG_SZ value
// `valueName` (EDX) is `value` (a byte compare) (0x5BB580): each subkey in
// turn (enumerated into a 256-byte name; an enumeration that fails ends
// the search with null) is opened by name (Open_Subkey without closing
// `key`; one that does not open is passed over) and its value read (256
// bytes); a match answers that key, still open. Otherwise the search goes
// down into it, and it is closed after; a match found there is the
// answer. Recursive.
void * Find_Key_With_Value(void * key, char const * valueName, char const * value);

// (?) The registry's modem `index` (0 to 9 in the game) described in
// `self` (ModemRegistryEntry's constructor 0x5BB6E0, thiscall; it answers
// `self`). See the definition.
ModemRegistryEntry * Construct(ModemRegistryEntry * self, int index);

// (?) The first Plug and Play modem's FriendlyName (0x774310, `buffer`
// in ECX, `size` in EDX; no caller reaches it): HKEY_LOCAL_MACHINE
// Enum\Root\Modem\0000 opened step by step (Open_Subkey, each parent
// closed after the first), the value read into 256 bytes (the key closed
// either way) and its byte count, or `size` when that is smaller (a
// signed compare), copied to `buffer` (no NUL added beyond the value's
// own); true. False when a key does not open or the value cannot be read.
bool Friendly_Name(char * buffer, int size);

} // namespace ModemRegistry
