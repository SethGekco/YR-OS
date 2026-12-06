// The COM shim's Windows path (wave 28d, platform/com.h): OleInitialize
// and OleUninitialize, the class object's registration with the system,
// the message calls and SysAllocString. On Windows each default is
// checked against the effect it leaves (a class object the system finds,
// a message in the queue or at the window procedure, a minimized window,
// a BSTR's length); the game's own classes are still made in process. On
// the host the stand-ins' records. Expected values by hand.
#include "platform/com.h"
#include "w28d_common.h"

#include <cstdint>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
// The SDK's IStream and connection point interfaces renamed: com.h
// declares the game's own under those names.
#define IStream SystemIStream
#define IConnectionPoint SystemIConnectionPoint
#define IEnumConnections SystemIEnumConnections
#define IEnumConnectionPoints SystemIEnumConnectionPoints
#include <windows.h>
#include <ole2.h>
#include <oleauto.h>
#undef IStream
#undef IConnectionPoint
#undef IEnumConnections
#undef IEnumConnectionPoints
#endif

using W28d::Check;
using W28d::Mutate;

namespace {

ClassID const TestClass{0x7D28D001u, 0x28D0, 0x4D28, {0x8D, 0x00, 0x57, 0x28, 0xD0, 0x0C, 0x0E, 0x01}};
ClassID const AnyInterface{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

int Made = 0;
char Object = 0;

long Make(ClassID const &, void ** out)
{
	++Made;
	*out = &Object;
	return 0;
}

void * Handle(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

#ifdef _WIN32

unsigned LastMessage = 0;
WPARAM LastWParam = 0;
int Handled = 0;

LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message >= WM_USER) {
		LastMessage = message;
		LastWParam = wParam;
		++Handled;
		return 0;
	}
	return ::DefWindowProcA(window, message, wParam, lParam);
}

void TestOle()
{
	int const count = Platform_OleInitializeCount();
	Check("OleInitialize: S_OK, then S_FALSE", Platform_OleInitialize(nullptr) == 0 && Platform_OleInitialize(nullptr) == 1
		&& Platform_OleInitializeCount() == count + 2);

	unsigned long registration = 0;
	Check("CoRegisterClassObject: taken", Platform_CoRegisterClassObject(TestClass, &Object, &Make, 1, 1, &registration) == 0
		&& registration != 0 && Platform_RegisteredClassObjects().size() == 1);
	IClassFactory * factory = nullptr;
	GUID const & id = *reinterpret_cast<GUID const *>(&TestClass);
	Check("CoGetClassObject: the system finds it", ::CoGetClassObject(id, CLSCTX_INPROC_SERVER, nullptr, IID_IClassFactory,
		reinterpret_cast<void **>(&factory)) == S_OK && factory != nullptr);
	if (factory != nullptr) {
		void * made = nullptr;
		Check("class object: makes nothing", factory->CreateInstance(nullptr, IID_IUnknown, &made) == CLASS_E_CLASSNOTAVAILABLE
			&& made == nullptr);
		factory->Release();
	}
	void * out = nullptr;
	Check("CoCreateInstance: in process", Platform_CoCreateInstance(TestClass, nullptr, 1, AnyInterface, &out) == 0
		&& out == &Object && Made == 1);
	Check("CoRevokeClassObject", Platform_CoRevokeClassObject(registration) == 0);
	factory = nullptr;
	Check("revoked: the system no longer finds it", FAILED(::CoGetClassObject(id, CLSCTX_INPROC_SERVER, nullptr,
		IID_IClassFactory, reinterpret_cast<void **>(&factory))));
	Platform_RegisteredClassObjects().clear();
	Platform_RevokedClassObjects().clear();
	Platform_ClearComClasses();

	// A class the game does not register: the system's CoCreateInstance
	// (the global interface table, a class of OLE32 itself).
	ClassID const table{0x00000323u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	ClassID const unknownId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	out = nullptr;
	long const made = Platform_CoCreateInstance(table, nullptr, 1, unknownId, &out);
	Check("CoCreateInstance: a system class made by the system", made == 0 && out != nullptr);
	if (out != nullptr) {
		static_cast<IUnknown *>(out)->Release();
	}
	ClassID const nobody{0x0123ABCDu, 0x4567, 0x89EF, {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF}};
	out = &Object;
	void * direct = nullptr;
	Check("CoCreateInstance: an unknown class, the system's answer", Platform_CoCreateInstance(nobody, nullptr, 1, unknownId, &out)
		== ::CoCreateInstance(*reinterpret_cast<GUID const *>(&nobody), nullptr, CLSCTX_INPROC_SERVER, IID_IUnknown, &direct)
			+ Mutate && out == nullptr);

	WideChar * const text = Platform_SysAllocString(u"w28d");
	Check("SysAllocString: a BSTR", text != nullptr && Platform_SysStringLen(text) == 4u + Mutate
		&& ::SysStringByteLen(reinterpret_cast<BSTR>(text)) == 8);
	Platform_SysFreeString(text);

	Platform_OleUninitialize();
	Platform_OleUninitialize();
	Check("OleUninitialize: counted", Platform_OleInitializeCount() == count);
}

bool Peek(HWND window, UINT message, MSG * got)
{
	return ::PeekMessageA(got, window, message, message, PM_REMOVE) != FALSE;
}

void TestMessages()
{
	WNDCLASSA type{};
	type.lpfnWndProc = &Procedure;
	type.hInstance = ::GetModuleHandleA(nullptr);
	type.lpszClassName = "w28d-com";
	::RegisterClassA(&type);
	HWND const window = ::CreateWindowExA(0, "w28d-com", "abc", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr,
		type.hInstance, nullptr);
	Check("window: made", window != nullptr);
	Platform_PostedMessages().clear();
	Platform_DispatchedMessages().clear();
	Platform_DefaultMessages().clear();

	Check("DefWindowProcA: the text's length", Platform_DefWindowProc(window, WM_GETTEXTLENGTH, 0, 0) == 3
		&& Platform_DefaultMessages().empty());

	MSG got{};
	Check("PostMessageA: in the queue", Platform_PostMessage(window, WM_USER + 5, 7, 9) == 1
		&& Peek(window, WM_USER + 5, &got) && got.wParam == 7 && got.lParam == 9 && Platform_PostedMessages().empty());

	Platform::Message message;
	message.Window = window;
	message.Id = WM_USER + 5;
	message.WParam = 11;
	Platform_DispatchMessage(&message);
	Check("DispatchMessageA: at the procedure", Handled == 1 && LastMessage == WM_USER + 5 && LastWParam == 11
		&& Platform_DispatchedMessages().empty());

	Platform::Message key;
	key.Window = window;
	key.Id = WM_KEYDOWN;
	key.WParam = 'A';
	key.LParam = 0x001E0001;
	Platform_TranslateMessage(&key);
	Check("TranslateMessage: a WM_CHAR posted", Peek(window, WM_CHAR, &got) && got.hwnd == window);

	message.Id = WM_USER + 6;
	Check("IsDialogMessageA: taken and handed on", Platform_IsDialogMessage(window, &message) != 0 && Handled == 2
		&& LastMessage == WM_USER + 6);
	Check("TranslateAcceleratorA: no table", Platform_TranslateAccelerator(window, nullptr, &message)
		== ::TranslateAcceleratorA(window, nullptr, reinterpret_cast<MSG *>(&message)));

	Platform_CloseWindow(window);
	Check("CloseWindow: minimized", ::IsIconic(window) != FALSE);

	// Modelling: a window a test made up is recorded as on the host.
	Check("made up: recorded", Platform_PostMessage(Handle(0x1234), WM_USER, 1, 2) == 1
		&& Platform_PostedMessages().size() == 1 && Platform_DefWindowProc(Handle(0x1234), WM_USER, 0, 0) == 0
		&& Platform_DefaultMessages().size() == 1);
	Platform_PostedMessages().clear();
	Platform_DefaultMessages().clear();

	Platform_PostQuitMessage(5);
	Check("PostQuitMessage: WM_QUIT queued", Peek(nullptr, WM_QUIT, &got) && got.wParam == 5);

	::DestroyWindow(window);
	::UnregisterClassA("w28d-com", type.hInstance);
	while (::PeekMessageA(&got, nullptr, 0, 0, PM_REMOVE)) {
	}
}

#else

void TestHost()
{
	int const count = Platform_OleInitializeCount();
	Check("host: OleInitialize counted", Platform_OleInitialize(nullptr) == 0 && Platform_OleInitialize(nullptr) == 1
		&& Platform_OleInitializeCount() == count + 2);
	unsigned long registration = 0;
	Check("host: registered in process", Platform_CoRegisterClassObject(TestClass, &Object, &Make, 1, 1, &registration) == 0
		&& registration != 0);
	void * out = nullptr;
	Check("host: made", Platform_CoCreateInstance(TestClass, nullptr, 1, AnyInterface, &out) == 0 && out == &Object
		&& Made == 1 + Mutate);
	Check("host: revoked", Platform_CoRevokeClassObject(registration) == 0 && Platform_RevokedClassObjects().back() == registration);
	ClassID const nobody{0x0123ABCDu, 0x4567, 0x89EF, {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF}};
	out = &Object;
	Check("host: an unknown class, REGDB_E_CLASSNOTREG", Platform_CoCreateInstance(nobody, nullptr, 1, AnyInterface, &out)
		== static_cast<long>(0x80040154u) && out == nullptr);
	Check("host: an unknown class with an outer object, CLASS_E_NOAGGREGATION",
		Platform_CoCreateInstance(nobody, &Object, 1, AnyInterface, &out) == static_cast<long>(0x80040110u));
	Platform_RegisteredClassObjects().clear();
	Platform_RevokedClassObjects().clear();
	Platform_ClearComClasses();
	Platform_OleUninitialize();
	Platform_OleUninitialize();
	Platform_PostedMessages().clear();
	Check("host: posted recorded", Platform_PostMessage(Handle(0x44), 0x400u, 1, 2) == 1
		&& Platform_PostedMessages().size() == 1 && Platform_PostedMessages()[0].Id == 0x400u);
	Platform_PostedMessages().clear();
	WideChar * const text = Platform_SysAllocString(u"w28d");
	Check("host: BSTR", Platform_SysStringLen(text) == 4);
	Platform_SysFreeString(text);
}

#endif

} // namespace

int main()
{
#ifdef _WIN32
	TestOle();
	TestMessages();
#else
	TestHost();
#endif
	return W28d::Result("w28d_com_test");
}
