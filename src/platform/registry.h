#pragma once

// Platform shim, not a conversion: the Windows registry functions the
// executable imports from ADVAPI32 (RegOpenKeyExA 0x7E100C,
// RegQueryValueExA 0x7E1008, RegDeleteValueA 0x7E1010, RegCloseKey
// 0x7E1004). The values the table in memory holds (empty at start;
// Registry_Set_Value fills it: the tests, or a front end that wants to
// hand the game a value) answer first, as a test's handler would. A key
// the table does not hold is, on Windows, the real registry's (the real
// calls with the executable's arguments; their handles are the system's
// and the access mask counts); the host has no registry, so there it is
// not found. The answers are the Windows error codes: 0 (ERROR_SUCCESS),
// 2 (ERROR_FILE_NOT_FOUND) for a key or value that is not there, 234
// (ERROR_MORE_DATA) when the value does not fit the buffer (on Windows
// also what else the system answers, 5 ERROR_ACCESS_DENIED among them).
namespace Platform {

// HKEY_CLASSES_ROOT and HKEY_LOCAL_MACHINE as the executable passes them.
constexpr unsigned RegistryClassesRoot = 0x80000000u;
constexpr unsigned RegistryLocalMachine = 0x80000002u;
// REG_DWORD.
constexpr unsigned RegistryDword = 4;

// A key of the table exists when a value was set under it. `key`
// receives a handle for the calls below (null when the answer is not 0).
// The table does not check the access mask.
long Registry_Open_Key(unsigned root, char const * path, unsigned access, void ** key);
// The value's type and bytes; `*size` is the buffer's size on the way in
// and the value's on the way out (also when it does not fit, the bytes
// then not written).
long Registry_Query_Value(void * key, char const * name, unsigned * type, void * data, unsigned * size);
long Registry_Delete_Value(void * key, char const * name);
long Registry_Close_Key(void * key);

// Not a Windows call: sets a value (and so its key), replacing one there.
void Registry_Set_Value(unsigned root, char const * path, char const * name, unsigned type, void const * data,
	unsigned size);
// Not a Windows call: whether the value is there (in the table, or on
// Windows in the registry).
bool Registry_Has_Value(unsigned root, char const * path, char const * name);
// Not a Windows call: empties the table (never the registry).
void Registry_Clear();

} // namespace Platform
