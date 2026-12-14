#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion (wave 28d): the OLE32, OLEAUT32 and
// USER32 calls of platform/com.h, platform/storage.h and
// platform/serverregistration.h on Windows (_WIN32), in plain types. Only
// comsystem.cpp includes the SDK's headers: their IStream and
// IConnectionPoint would collide with com.h's. The system's interfaces
// travel as `void *` (their IUnknown pointer as the system answered it);
// each function makes the one call its comment names on it, with the
// arguments given. Declared on every build, defined on Windows only.
namespace Platform::ComSystem {

// IUnknown::AddRef and Release on a system interface.
unsigned long Add_Ref(void * unknown);
unsigned long Release(void * unknown);

// OleInitialize(reserved) (0x7E15D4), OleUninitialize (0x7E15D0).
long Ole_Initialize(void * reserved);
void Ole_Uninitialize();

// CoRegisterClassObject (0x7E15D8): `object`, a class object that is
// binary COM (the game's TiberianSunClassFactory), registered for
// `classId` as it is; with none, a class object of the shim's own (an
// IClassFactory whose CreateInstance answers CLASS_E_CLASSNOTAVAILABLE:
// the game's TClassFactory objects and what they make are its own C++
// classes, not binary COM, and the game makes them in process through
// platform/com.h). CoRevokeClassObject (0x7E15CC).
long Register_Class_Object(ClassID const & classId, void * object, unsigned context, unsigned flags,
	unsigned long * registration);
long Revoke_Class_Object(unsigned long registration);

// RegisterActiveObject (OLEAUT32 ordinal 33, 0x7E1370), RevokeActiveObject
// (ordinal 34, 0x7E1384) and CoDisconnectObject (0x7E15DC) with the
// arguments given; `object` is binary COM (the Application object, the
// map object's face).
long Register_Active_Object(void * object, ClassID const & classId, unsigned flags, unsigned long * registration);
long Revoke_Active_Object(unsigned long registration, void * reserved);
long Co_Disconnect_Object(void * object, unsigned long reserved);

// CoCreateInstance (0x7E15FC) with the arguments given: an object of a
// component outside the game (Blowfish.dll's cipher), binary COM.
long Co_Create_Instance(ClassID const & classId, void * outer, unsigned context, ClassID const & interfaceId, void ** out);
// Not the executable's (Library Delta 2): `dll` loaded and kept for the
// run, its DllGetClassObject's class object for `classId` registered in
// process (CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE). True when it was.
bool Register_Dll_Class(char const * dll, ClassID const & classId);

// SysAllocString (OLEAUT32 ordinal 2, 0x7E1368), SysStringLen,
// SysFreeString.
WideChar * Sys_Alloc_String(WideChar const * text);
unsigned Sys_String_Len(WideChar const * text);
void Sys_Free_String(WideChar * text);

// USER32: IsWindow; PostMessageA (0x7E14AC), PostQuitMessage (0x7E1444),
// CloseWindow (0x7E13C4), IsDialogMessageA (0x7E14F4),
// TranslateAcceleratorA (0x7E14F8), TranslateMessage (0x7E14BC),
// DispatchMessageA (0x7E14C0), DefWindowProcA (0x7E1394). `message` is a
// Platform::Message, the system's MSG.
bool Is_Window(void * window);
int Post_Message(void * window, unsigned message, unsigned long wParam, long lParam);
void Post_Quit_Message(int code);
int Close_Window(void * window);
int Is_Dialog_Message(void * dialog, void * message);
int Translate_Accelerator(void * window, void * accelerator, void * message);
int Translate_Message(void const * message);
long Dispatch_Message(void const * message);
long Def_Window_Proc(void * window, unsigned message, unsigned long wParam, long lParam);

// StgCreateDocfile (0x7E15C8, no reserved word), StgOpenStorage
// (0x7E15E4: no priority storage, no exclusions, no reserved word); the
// storage's IStorage in `*storage`.
long Stg_Create_Docfile(WideChar const * name, unsigned long mode, void ** storage);
long Stg_Open_Storage(WideChar const * name, unsigned long mode, void ** storage);

// IStorage: CreateStream, OpenStream, Commit; QueryInterface for
// IPropertySetStorage.
long Storage_Create_Stream(void * storage, WideChar const * name, unsigned long mode, unsigned long reserved1,
	unsigned long reserved2, void ** stream);
long Storage_Open_Stream(void * storage, WideChar const * name, void * reserved1, unsigned long mode,
	unsigned long reserved2, void ** stream);
long Storage_Commit(void * storage, unsigned long flags);
long Storage_Property_Sets(void * storage, void ** sets);

// IStream: every method after IUnknown's (`target` of CopyTo a system
// stream).
long Stream_Read(void * stream, void * buffer, unsigned long count, unsigned long * read);
long Stream_Write(void * stream, void const * buffer, unsigned long count, unsigned long * written);
long Stream_Seek(void * stream, long long move, unsigned long origin, unsigned long long * position);
long Stream_Set_Size(void * stream, unsigned long long size);
long Stream_Copy_To(void * stream, void * target, unsigned long long count, unsigned long long * read,
	unsigned long long * written);
long Stream_Commit(void * stream, unsigned long flags);
long Stream_Revert(void * stream);
long Stream_Lock_Region(void * stream, unsigned long long offset, unsigned long long count, unsigned long kind);
long Stream_Unlock_Region(void * stream, unsigned long long offset, unsigned long long count, unsigned long kind);
long Stream_Stat(void * stream, void * statistics, unsigned long flags);
long Stream_Clone(void * stream, void ** clone);

// IPropertySetStorage: Create, Open. IPropertyStorage: ReadMultiple,
// WriteMultiple (`specs` PROPSPECs, `values` PROPVARIANTs: the shim's
// PropertySpec and PropertyVariant, field for field).
long Property_Sets_Create(void * sets, ClassID const & formatId, ClassID const * classId, unsigned long flags,
	unsigned long mode, void ** properties);
long Property_Sets_Open(void * sets, ClassID const & formatId, unsigned long mode, void ** properties);
long Properties_Read(void * properties, unsigned long count, void const * specs, void * values);
long Properties_Write(void * properties, unsigned long count, void const * specs, void const * values,
	unsigned long firstId);

// CoFileTimeNow (0x7E15E8); WideCharToMultiByte (0x7E124C) with CP_ACP,
// no flags, no default character.
long File_Time_Now(unsigned * time);
int Wide_To_Multi_Byte(WideChar const * text, int length, char * out, int capacity);

// StringFromGUID2 (0x7E15E0); LoadTypeLib (OLEAUT32 ordinal 161,
// 0x7E1360), the library's ITypeLib in `*library`.
int String_From_GUID(ClassID const & id, WideChar * out, int capacity);
long Load_Type_Lib(WideChar const * file, void ** library);

} // namespace Platform::ComSystem
