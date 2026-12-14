#include "platform/comsystem.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ole2.h>
#include <oleauto.h>
#include <propidl.h>

namespace Platform::ComSystem {

namespace {

// The shim's ids and texts are the system's, byte for byte.
static_assert(sizeof(ClassID) == sizeof(GUID), "ClassID is a GUID");
static_assert(sizeof(WideChar) == sizeof(WCHAR), "WideChar is a WCHAR");

GUID const & Native(ClassID const & id)
{
	return *reinterpret_cast<GUID const *>(&id);
}

OLECHAR const * Native(WideChar const * text)
{
	return reinterpret_cast<OLECHAR const *>(text);
}

// The class object CoRegisterClassObject is given in place of a game's
// TClassFactory (whose methods, and those of the objects it makes, are C++
// member calls, not the system's __stdcall slots). Modelling:
// CreateInstance makes nothing (CLASS_E_CLASSNOTAVAILABLE): the game
// itself makes those objects in process (Platform_CoCreateInstance); only
// another component of the process could ask the system for them.
class ClassObject final : public IClassFactory
{
public:
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void ** out) override
	{
		if (out == nullptr) {
			return E_POINTER;
		}
		if (IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, IID_IClassFactory)) {
			*out = static_cast<IClassFactory *>(this);
			AddRef();
			return S_OK;
		}
		*out = nullptr;
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return static_cast<ULONG>(::InterlockedIncrement(&References));
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		LONG const left = ::InterlockedDecrement(&References);
		if (left == 0) {
			delete this;
		}
		return static_cast<ULONG>(left);
	}

	HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown * outer, REFIID, void ** out) override
	{
		if (out == nullptr) {
			return E_POINTER;
		}
		*out = nullptr;
		return outer != nullptr ? CLASS_E_NOAGGREGATION : CLASS_E_CLASSNOTAVAILABLE;
	}

	HRESULT STDMETHODCALLTYPE LockServer(BOOL) override
	{
		return S_OK;
	}

private:
	LONG References = 1;
};

} // namespace

unsigned long Add_Ref(void * unknown)
{
	return static_cast<IUnknown *>(unknown)->AddRef();
}

unsigned long Release(void * unknown)
{
	return static_cast<IUnknown *>(unknown)->Release();
}

long Ole_Initialize(void * reserved)
{
	return ::OleInitialize(reserved); // 0x7E15D4
}

void Ole_Uninitialize()
{
	::OleUninitialize(); // 0x7E15D0
}

long Co_Create_Instance(ClassID const & classId, void * outer, unsigned context, ClassID const & interfaceId, void ** out)
{
	return ::CoCreateInstance(Native(classId), static_cast<IUnknown *>(outer), context, Native(interfaceId), out); // 0x7E15FC
}

bool Register_Dll_Class(char const * dll, ClassID const & classId)
{
	HMODULE const module = ::LoadLibraryA(dll);
	if (module == nullptr) {
		return false;
	}
	using GetClassObject = HRESULT(STDAPICALLTYPE *)(REFCLSID, REFIID, LPVOID *);
	// Through the generic function type, which converts to any without a warning.
	auto const get = reinterpret_cast<GetClassObject>(
		reinterpret_cast<void (*)()>(::GetProcAddress(module, "DllGetClassObject")));
	IUnknown * factory = nullptr;
	if (get == nullptr || FAILED(get(Native(classId), IID_IClassFactory, reinterpret_cast<void **>(&factory)))
		|| factory == nullptr) {
		::FreeLibrary(module);
		return false;
	}
	DWORD cookie = 0;
	HRESULT const result = ::CoRegisterClassObject(Native(classId), factory, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &cookie);
	factory->Release(); // the system holds its own reference when it took the object
	// The module stays loaded for the run: its class object is in use.
	return SUCCEEDED(result);
}

long Register_Class_Object(ClassID const & classId, void * object, unsigned context, unsigned flags,
	unsigned long * registration)
{
	DWORD cookie = 0;
	HRESULT result = S_OK;
	if (object != nullptr) {
		result = ::CoRegisterClassObject(Native(classId), static_cast<IUnknown *>(object), context, flags, &cookie); // 0x7E15D8
	} else {
		ClassObject * const own = new ClassObject;
		result = ::CoRegisterClassObject(Native(classId), own, context, flags, &cookie);
		own->Release(); // the system holds its own reference when it took the object
	}
	if (SUCCEEDED(result)) {
		*registration = cookie;
	}
	return result;
}

long Register_Active_Object(void * object, ClassID const & classId, unsigned flags, unsigned long * registration)
{
	DWORD number = 0;
	HRESULT const result = ::RegisterActiveObject(static_cast<IUnknown *>(object), Native(classId), flags, &number); // ordinal 33
	if (SUCCEEDED(result)) {
		*registration = number;
	}
	return result;
}

long Revoke_Active_Object(unsigned long registration, void * reserved)
{
	return ::RevokeActiveObject(registration, reserved); // ordinal 34
}

long Co_Disconnect_Object(void * object, unsigned long reserved)
{
	return ::CoDisconnectObject(static_cast<IUnknown *>(object), reserved); // 0x7E15DC
}

long Revoke_Class_Object(unsigned long registration)
{
	return ::CoRevokeClassObject(registration); // 0x7E15CC
}

WideChar * Sys_Alloc_String(WideChar const * text)
{
	return reinterpret_cast<WideChar *>(::SysAllocString(Native(text))); // 0x7E1368, ordinal 2
}

unsigned Sys_String_Len(WideChar const * text)
{
	return ::SysStringLen(const_cast<BSTR>(Native(text)));
}

void Sys_Free_String(WideChar * text)
{
	::SysFreeString(reinterpret_cast<BSTR>(text));
}

bool Is_Window(void * window)
{
	return ::IsWindow(static_cast<HWND>(window)) != FALSE;
}

int Post_Message(void * window, unsigned message, unsigned long wParam, long lParam)
{
	return ::PostMessageA(static_cast<HWND>(window), message, wParam, lParam); // 0x7E14AC
}

void Post_Quit_Message(int code)
{
	::PostQuitMessage(code); // 0x7E1444
}

int Close_Window(void * window)
{
	return ::CloseWindow(static_cast<HWND>(window)); // 0x7E13C4
}

int Is_Dialog_Message(void * dialog, void * message)
{
	return ::IsDialogMessageA(static_cast<HWND>(dialog), static_cast<MSG *>(message)); // 0x7E14F4
}

int Translate_Accelerator(void * window, void * accelerator, void * message)
{
	return ::TranslateAcceleratorA(static_cast<HWND>(window), static_cast<HACCEL>(accelerator),
		static_cast<MSG *>(message)); // 0x7E14F8
}

int Translate_Message(void const * message)
{
	return ::TranslateMessage(static_cast<MSG const *>(message)); // 0x7E14BC
}

long Dispatch_Message(void const * message)
{
	return ::DispatchMessageA(static_cast<MSG const *>(message)); // 0x7E14C0
}

long Def_Window_Proc(void * window, unsigned message, unsigned long wParam, long lParam)
{
	return ::DefWindowProcA(static_cast<HWND>(window), message, wParam, lParam); // 0x7E1394
}

long Stg_Create_Docfile(WideChar const * name, unsigned long mode, void ** storage)
{
	IStorage * made = nullptr;
	HRESULT const result = ::StgCreateDocfile(Native(name), mode, 0, &made); // 0x7E15C8
	*storage = made;
	return result;
}

long Stg_Open_Storage(WideChar const * name, unsigned long mode, void ** storage)
{
	IStorage * opened = nullptr;
	HRESULT const result = ::StgOpenStorage(Native(name), nullptr, mode, nullptr, 0, &opened); // 0x7E15E4
	*storage = opened;
	return result;
}

long Storage_Create_Stream(void * storage, WideChar const * name, unsigned long mode, unsigned long reserved1,
	unsigned long reserved2, void ** stream)
{
	IStream * made = nullptr;
	HRESULT const result = static_cast<IStorage *>(storage)->CreateStream(Native(name), mode, reserved1, reserved2, &made);
	*stream = made;
	return result;
}

long Storage_Open_Stream(void * storage, WideChar const * name, void * reserved1, unsigned long mode,
	unsigned long reserved2, void ** stream)
{
	IStream * opened = nullptr;
	HRESULT const result = static_cast<IStorage *>(storage)->OpenStream(Native(name), reserved1, mode, reserved2, &opened);
	*stream = opened;
	return result;
}

long Storage_Commit(void * storage, unsigned long flags)
{
	return static_cast<IStorage *>(storage)->Commit(flags);
}

long Storage_Property_Sets(void * storage, void ** sets)
{
	return static_cast<IStorage *>(storage)->QueryInterface(IID_IPropertySetStorage, sets);
}

long Stream_Read(void * stream, void * buffer, unsigned long count, unsigned long * read)
{
	return static_cast<IStream *>(stream)->Read(buffer, count, read);
}

long Stream_Write(void * stream, void const * buffer, unsigned long count, unsigned long * written)
{
	return static_cast<IStream *>(stream)->Write(buffer, count, written);
}

long Stream_Seek(void * stream, long long move, unsigned long origin, unsigned long long * position)
{
	LARGE_INTEGER distance;
	distance.QuadPart = move;
	ULARGE_INTEGER now;
	now.QuadPart = 0;
	HRESULT const result = static_cast<IStream *>(stream)->Seek(distance, origin, &now);
	if (position != nullptr) {
		*position = now.QuadPart;
	}
	return result;
}

long Stream_Set_Size(void * stream, unsigned long long size)
{
	ULARGE_INTEGER bytes;
	bytes.QuadPart = size;
	return static_cast<IStream *>(stream)->SetSize(bytes);
}

long Stream_Copy_To(void * stream, void * target, unsigned long long count, unsigned long long * read,
	unsigned long long * written)
{
	ULARGE_INTEGER bytes;
	bytes.QuadPart = count;
	ULARGE_INTEGER in;
	ULARGE_INTEGER out;
	in.QuadPart = 0;
	out.QuadPart = 0;
	HRESULT const result = static_cast<IStream *>(stream)->CopyTo(static_cast<IStream *>(target), bytes, &in, &out);
	if (read != nullptr) {
		*read = in.QuadPart;
	}
	if (written != nullptr) {
		*written = out.QuadPart;
	}
	return result;
}

long Stream_Commit(void * stream, unsigned long flags)
{
	return static_cast<IStream *>(stream)->Commit(flags);
}

long Stream_Revert(void * stream)
{
	return static_cast<IStream *>(stream)->Revert();
}

long Stream_Lock_Region(void * stream, unsigned long long offset, unsigned long long count, unsigned long kind)
{
	ULARGE_INTEGER from;
	ULARGE_INTEGER bytes;
	from.QuadPart = offset;
	bytes.QuadPart = count;
	return static_cast<IStream *>(stream)->LockRegion(from, bytes, kind);
}

long Stream_Unlock_Region(void * stream, unsigned long long offset, unsigned long long count, unsigned long kind)
{
	ULARGE_INTEGER from;
	ULARGE_INTEGER bytes;
	from.QuadPart = offset;
	bytes.QuadPart = count;
	return static_cast<IStream *>(stream)->UnlockRegion(from, bytes, kind);
}

long Stream_Stat(void * stream, void * statistics, unsigned long flags)
{
	static_assert(sizeof(STATSTG) == 0x48, "a STATSTG is 0x48 bytes");
	return static_cast<IStream *>(stream)->Stat(static_cast<STATSTG *>(statistics), flags);
}

long Stream_Clone(void * stream, void ** clone)
{
	IStream * made = nullptr;
	HRESULT const result = static_cast<IStream *>(stream)->Clone(&made);
	*clone = made;
	return result;
}

long Property_Sets_Create(void * sets, ClassID const & formatId, ClassID const * classId, unsigned long flags,
	unsigned long mode, void ** properties)
{
	IPropertyStorage * made = nullptr;
	HRESULT const result = static_cast<IPropertySetStorage *>(sets)->Create(Native(formatId),
		classId != nullptr ? &Native(*classId) : nullptr, flags, mode, &made);
	*properties = made;
	return result;
}

long Property_Sets_Open(void * sets, ClassID const & formatId, unsigned long mode, void ** properties)
{
	IPropertyStorage * opened = nullptr;
	HRESULT const result = static_cast<IPropertySetStorage *>(sets)->Open(Native(formatId), mode, &opened);
	*properties = opened;
	return result;
}

long Properties_Read(void * properties, unsigned long count, void const * specs, void * values)
{
	static_assert(sizeof(PROPSPEC) == 8 && sizeof(PROPVARIANT) == 16, "PROPSPEC 8 and PROPVARIANT 16 bytes");
	return static_cast<IPropertyStorage *>(properties)->ReadMultiple(count, static_cast<PROPSPEC const *>(specs),
		static_cast<PROPVARIANT *>(values));
}

long Properties_Write(void * properties, unsigned long count, void const * specs, void const * values,
	unsigned long firstId)
{
	return static_cast<IPropertyStorage *>(properties)->WriteMultiple(count, static_cast<PROPSPEC const *>(specs),
		static_cast<PROPVARIANT const *>(values), firstId);
}

long File_Time_Now(unsigned * time)
{
	FILETIME now;
	HRESULT const result = ::CoFileTimeNow(&now); // 0x7E15E8
	time[0] = now.dwLowDateTime;
	time[1] = now.dwHighDateTime;
	return result;
}

int Wide_To_Multi_Byte(WideChar const * text, int length, char * out, int capacity)
{
	return ::WideCharToMultiByte(CP_ACP, 0, reinterpret_cast<WCHAR const *>(text), length, out, capacity, nullptr,
		nullptr); // 0x7E124C
}

int String_From_GUID(ClassID const & id, WideChar * out, int capacity)
{
	return ::StringFromGUID2(Native(id), reinterpret_cast<OLECHAR *>(out), capacity); // 0x7E15E0
}

long Load_Type_Lib(WideChar const * file, void ** library)
{
	ITypeLib * loaded = nullptr;
	HRESULT const result = ::LoadTypeLib(Native(file), &loaded); // 0x7E1360, ordinal 161
	*library = loaded;
	return result;
}

} // namespace Platform::ComSystem

#endif
