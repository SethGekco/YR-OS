#pragma once

// Platform shim, not a conversion: the Windows registry functions the
// executable imports from ADVAPI32 (RegOpenKeyExA 0x7E100C,
// RegQueryValueExA 0x7E1008, RegDeleteValueA 0x7E1010, RegCloseKey
// 0x7E1004). The host has no registry: the values live in a table in
// memory, empty at start, that Registry_Set_Value fills (the tests, or a
// front end that wants to hand the game a value). The answers are the
// Windows error codes: 0 (ERROR_SUCCESS), 2 (ERROR_FILE_NOT_FOUND) for a
// key or value that is not there, 234 (ERROR_MORE_DATA) when the value
// does not fit the buffer.
namespace Platform {

// HKEY_CLASSES_ROOT and HKEY_LOCAL_MACHINE as the executable passes them.
constexpr unsigned RegistryClassesRoot = 0x80000000u;
constexpr unsigned RegistryLocalMachine = 0x80000002u;
// REG_DWORD.
constexpr unsigned RegistryDword = 4;

// A key exists when a value was set under it. `key` receives a handle for
// the calls below (null when the answer is not 0). The access mask is not
// checked.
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
// Not a Windows call: whether the value is there.
bool Registry_Has_Value(unsigned root, char const * path, char const * name);
// Not a Windows call: empties the table.
void Registry_Clear();

} // namespace Platform
