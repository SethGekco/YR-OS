#pragma once

#include "core/basicstructures.h"
#include "platform/systemcall.h"

// Platform shim, not a conversion (wave 23b, for the automation server's
// registration 0x6BB390): the registry writes, the class id's text and the
// type library load the executable imports.
//   RegCreateKeyExA (ADVAPI32, 0x7E1018) and RegSetValueExA (0x7E1014):
//   the host has no registry. Without a handler a created key is kept in a
//   table of its own (Registry_Key_Created) and its handle accepted by
//   Registry_Write_Value, which puts the value into platform/registry.h's
//   table (Registry_Set_Value), so Registry_Open_Key and
//   Registry_Query_Value see it. The handles are closed with
//   Registry_Close_Key (platform/registry.h, RegCloseKey 0x7E1004), which
//   takes any non-null handle; nothing is freed.
//   StringFromGUID2 (OLE32, 0x7E15E0): a class id's text, computed.
//   LoadTypeLib (OLEAUT32 ordinal 161, 0x7E1360): goes to the handler;
//   without one nothing is loaded.
// Wave 28d: on Windows (_WIN32), without a handler, RegCreateKeyExA,
// RegSetValueExA, RegDeleteKeyA (0x7E1020), StringFromGUID2 and
// LoadTypeLib are the real calls with the executable's arguments (the
// keys the system's, closed with Registry_Close_Key; the type library in
// an adapter whose Release releases the system's); Registry_Key_Created
// answers whether the system's key is there and Registry_Clear_Created
// does nothing. What is said here and below of no handler is the host's.
namespace Platform {

// RegCreateKeyExA with no class, options 0 (REG_OPTION_NON_VOLATILE), no
// security attributes and no disposition asked: the key `path` under
// `root` (made when it is not there) opened for `access`; its handle in
// `key`. The Windows error code: 0 (ERROR_SUCCESS), 6
// (ERROR_INVALID_HANDLE) without a path or a place for the handle.
long Registry_Create_Key(unsigned root, char const * path, unsigned access, void ** key);
extern long (*RegistryCreateKeyHandler)(unsigned root, char const * path, unsigned access, void ** key);

// RegSetValueExA (reserved 0): the value `name` (null: the key's default
// value) of `type` (1 REG_SZ) set to `size` bytes of `data`. 0, or 6
// (ERROR_INVALID_HANDLE) for a handle Registry_Create_Key did not give.
long Registry_Write_Value(void * key, char const * name, unsigned type, void const * data, unsigned size);
extern long (*RegistryWriteValueHandler)(void * key, char const * name, unsigned type, void const * data,
	unsigned size);

// Not a Windows call: whether Registry_Create_Key (without a handler) made
// or opened the key (a key without values included).
bool Registry_Key_Created(unsigned root, char const * path);
// Not a Windows call: forgets the created keys (their handles become
// invalid for Registry_Write_Value).
void Registry_Clear_Created();

// REG_SZ, and the access the game asks for (KEY_ALL_ACCESS).
constexpr unsigned RegistryString = 1;
constexpr unsigned RegistryAllAccess = 0xF003F;

// StringFromGUID2: `id` as "{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}"
// (upper-case hex digits, 38 units and the terminator) into `out`; the
// units written with the terminator (39), 0 when `capacity` is smaller.
int String_From_GUID(ClassID const & id, WideChar * out, int capacity);

// A type library as far as the game uses one: IUnknown (it only releases
// the library it loaded).
struct ITypeLib
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                       // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                      // +0x08

protected:
	~ITypeLib() = default;
};

// LoadTypeLib: the type library in `file` loaded (and, for a file name
// without a path, registered by Windows) into `library`; an HRESULT.
// Without a handler `library` is left as it is and 0x80029C4A
// (TYPE_E_CANTLOADLIBRARY) answers.
long Load_Type_Lib(WideChar const * file, ITypeLib ** library);
extern long (*LoadTypeLibHandler)(WideChar const * file, ITypeLib ** library);

// RegDeleteKeyA (ADVAPI32, wave 26 for 0x6BB760): the key `path` under
// `root` deleted. Without a handler a key Registry_Create_Key made is
// forgotten (its handle becomes invalid) and 0 answers, else 2
// (ERROR_FILE_NOT_FOUND); the values set under it stay in
// platform/registry.h's table (nothing reads them after).
long Registry_Delete_Key(unsigned root, char const * path);
extern long (*RegistryDeleteKeyHandler)(unsigned root, char const * path);

} // namespace Platform
