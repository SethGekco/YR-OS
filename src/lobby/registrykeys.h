#pragma once

// Platform shim, not a conversion: the Windows registry calls the modem
// description reader needs (RegOpenKeyExA 0x7E100C relative to an open
// key, RegEnumKeyExA 0x7E101C, RegQueryInfoKeyA 0x7E1000, RegQueryValueExA
// 0x7E1008, RegCloseKey 0x7E1004). platform/registry has no key
// enumeration and opens only from a root, so this is a key tree of its own
// for the lobby pass (wave 22a). MERGE into platform/registry (NEEDS: key
// enumeration, the key information and opens relative to an open key).
//
// The keys the tree in memory holds (empty at start; the tests, or a
// front end, add keys and values) answer first, as a test's handler would:
// a handle of the tree, or a root the tree holds keys under (from it a
// path the tree holds). Any other key is, on Windows, the real
// registry's: the real calls with the executable's arguments, handles the
// system's, the access mask counted, the answers the system's. The host
// has no registry, so there such a key is not found. Key names are compared
// without regard to case and enumerated in that order. Classes are not
// modelled (every key's class is empty). Every open makes a handle that
// RegCloseKey frees; a root (HKEY_LOCAL_MACHINE, 0x80000002) is its
// constant cast to a pointer and needs no closing. The answers are the
// Windows codes: 0 (ERROR_SUCCESS), 2 (ERROR_FILE_NOT_FOUND), 6
// (ERROR_INVALID_HANDLE), 234 (ERROR_MORE_DATA), 259
// (ERROR_NO_MORE_ITEMS).
namespace RegistryKeys {

constexpr unsigned LocalMachine = 0x80000002u;
// REG_SZ.
constexpr unsigned String = 1;

// The handle of root `root` (HKEY_CLASSES_ROOT 0x80000000 .. 0x80000006).
void * Root(unsigned root);

// RegOpenKeyExA: the key `path` (its parts split at '\\') below `key`;
// a new handle in `*result` (null on failure). An empty or null path
// opens `key` itself again. The access mask is not checked.
long Open_Key(void * key, char const * path, unsigned access, void ** result);

// RegQueryInfoKeyA with the parts the game reads: the class (always empty;
// `*classSize` 0), the number of subkeys and the longest subkey name and
// class (characters, without the NUL). Null pointers are skipped.
long Query_Info_Key(void * key, char * className, unsigned * classSize, unsigned * subKeys,
	unsigned * maxSubKeyLength, unsigned * maxClassLength);

// RegEnumKeyExA: subkey `index`'s name into `name` (`*nameSize`
// characters with the NUL on the way in, the name's length on the way
// out; 234 when it does not fit, nothing written), its class (empty: a
// NUL when `*classSize` has room, `*classSize` 0). 259 past the last.
long Enum_Key(void * key, unsigned index, char * name, unsigned * nameSize, char * className, unsigned * classSize);

// RegQueryValueExA: the value's type and bytes; `*size` the buffer's size
// on the way in and the value's on the way out (also when it does not fit:
// 234, the bytes not written).
long Query_Value(void * key, char const * name, unsigned * type, void * data, unsigned * size);

// RegCloseKey: a handle freed (a root answers 0 too).
long Close_Key(void * key);

// Not Windows calls, for the tests and a front end.

// The key `path` below root `root` made (with every key on the way).
void Add_Key(unsigned root, char const * path);
// A value set (its key made), replacing one there.
void Set_Value(unsigned root, char const * path, char const * name, unsigned type, void const * data, unsigned size);
// A REG_SZ value: `text` and its NUL.
void Set_String(unsigned root, char const * path, char const * name, char const * text);
// Every key removed (from the tree; never from the registry). Handles
// still open become invalid.
void Clear();
// How many handles of the tree are open.
int Open_Handles();

} // namespace RegistryKeys
