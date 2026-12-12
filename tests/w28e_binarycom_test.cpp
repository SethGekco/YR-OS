// Binary COM on 32-bit Windows (platform/systemcall.h, OPENYR_SYSTEM_CALL):
// the game's objects as the system and another program's library call
// them, and that library's objects as the game calls them. On Windows,
// through ole32 and oleaut32, with this test's own declarations of the
// slots (the SDK's IUnknown, IClassFactory and connection point
// interfaces; IApplication and IGameMap by the executable's vtables
// 0x7E36D4 and 0x7E1964; WOLAPI's IChat by hand, its vtable an array of
// __stdcall functions):
//
// - the Application class's factory (TiberianSunClassFactory, registered
//   with CoRegisterClassObject as binary COM) found and used by the
//   system's CoGetClassObject and CoCreateInstance; the Application
//   object's slots and the map object (IGameMap, IsCellMapped slot 3)
//   called through them;
// - the running-object table: the Application object and the map object
//   registered (the same class id twice, as WinMain does), the first
//   found again with GetActiveObject, both revoked; CoDisconnectObject;
// - WOLAPI: a stand-in chat object (CLSID_Chat registered with the
//   system) made by the game's CoCreateInstance; its GetVersion (+0x50),
//   PumpMessages (+0x0C) and RequestChannelPlayerCount (+0xFC) called by
//   the game; the game's chat sink connected by AtlAdvise (0x7A2EA0:
//   QueryInterface for IConnectionPointContainer, FindConnectionPoint,
//   Advise) and called back by the stand-in through its OnNetStatus slot
//   (+0x4C).
//
// On the host the map's slots are called directly. Expected values by
// hand.
#include "cell/cellclass.h"
#include "game/applicationclass.h"
#include "game/globals.h"
#include "game/tiberiansunclassfactory.h"
#include "display/displayclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "platform/window.h"
#include "session/wol.h"
#include "wol/eventsinks.h"
#include "wol/flowinit.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <vector>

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
#include <ocidl.h>
#undef IStream
#undef IConnectionPoint
#undef IEnumConnections
#undef IEnumConnectionPoints
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The map: (3, 4) mapped (AltFlags bit 3), (2, 2) not, the rest absent.
struct Cells
{
	Cells() : Pointers(0x40000, nullptr)
	{
		MapClass & map = MapClass::Instance;
		Saved = map.Cells.Items;
		Mapped.MapCoords = CellStruct{3, 4};
		Mapped.AltFlags = 0x8;
		Plain.MapCoords = CellStruct{2, 2};
		Plain.AltFlags = 0x7 | 0x10;
		Pointers[4 * 0x200 + 3] = &Mapped;
		Pointers[2 * 0x200 + 2] = &Plain;
		map.Cells.Items = Pointers.data();
	}
	~Cells() { MapClass::Instance.Cells.Items = Saved; }
	Cells(Cells const &) = delete;
	Cells & operator=(Cells const &) = delete;

	std::vector<CellClass *> Pointers;
	CellClass Mapped;
	CellClass Plain;
	CellClass ** Saved = nullptr;
};

void TestFace()
{
	Cells cells;
	IGameMap & face = DisplayClass::Instance;
	Check("map: (3, 4) mapped", face.IsCellMapped(CellStruct{3, 4}) == 1);
	Check("map: (2, 2) not", face.IsCellMapped(CellStruct{2, 2}) == 0);
	Check("map: off the map, the invalid cell's coordinates", face.IsCellMapped(CellStruct{-1, 0}) == 0
		&& MapClass::InvalidCell.MapCoords.X == -1 && MapClass::InvalidCell.MapCoords.Y == 0);
}

#ifdef _WIN32

GUID const & Native(ClassID const & id)
{
	return *reinterpret_cast<GUID const *>(&id);
}

// {B45A4A81-86DA-11D1-B706-00A024DDAFD1} (0x7E9520), as WinMain.
ClassID const ApplicationClassId{0xB45A4A81u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
GUID const SystemIUnknown{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
GUID const SystemIClassFactory{0x00000001u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

// IApplication (vtable 0x7E36D4) after IUnknown's three slots.
struct SystemApplication : IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE Get_Name(BSTR * out) = 0;          // 3
	virtual HRESULT STDMETHODCALLTYPE Get_Short_Name(BSTR * out) = 0;    // 4
	virtual HRESULT STDMETHODCALLTYPE Unknown_5() = 0;                   // 5
	virtual HRESULT STDMETHODCALLTYPE Get_Scenario_Name(BSTR * out) = 0; // 6
	virtual HRESULT STDMETHODCALLTYPE Get_Elapsed_Time(int * out) = 0;   // 7
	virtual HRESULT STDMETHODCALLTYPE Get_Swizzle_Manager(void ** out) = 0; // 8
	virtual HRESULT STDMETHODCALLTYPE Get_Application(void ** out) = 0;  // 9
	virtual HRESULT STDMETHODCALLTYPE Get_Parent(void ** out) = 0;       // 10
};

// IGameMap (the map object's vtable 0x7E1964) after IUnknown's.
struct SystemCell
{
	short X;
	short Y;
};
struct SystemGameMap : IUnknown
{
	virtual unsigned STDMETHODCALLTYPE Is_Visible(SystemCell cell) = 0; // 3, 0x5656D0
};

bool Text(BSTR text, wchar_t const * expected)
{
	std::size_t const length = std::wcslen(expected);
	return text != nullptr && ::SysStringLen(text) == length
		&& std::memcmp(text, expected, length * sizeof(wchar_t)) == 0;
}

void TestApplication()
{
	Cells cells;
	Check("OLE up", Platform_OleInitialize(nullptr) >= 0);

	unsigned long number = 0;
	Check("factory registered", Platform_CoRegisterClassObject(ApplicationClassId, &TiberianSunClassFactory::Instance,
		[](ClassID const &, void ** out) { *out = nullptr; return static_cast<long>(0x80004005u); }, 1, 1, &number,
		true) == 0);

	IClassFactory * factory = nullptr;
	HRESULT result = ::CoGetClassObject(Native(ApplicationClassId), CLSCTX_INPROC_SERVER, nullptr, SystemIClassFactory,
		reinterpret_cast<void **>(&factory));
	Check("CoGetClassObject: the game's factory itself", result == S_OK
		&& static_cast<void *>(factory) == static_cast<void *>(&TiberianSunClassFactory::Instance));
	if (factory != nullptr) {
		Check("factory: LockServer", factory->LockServer(TRUE) == S_OK);
		void * made = nullptr;
		Check("factory: an outer object refused", factory->CreateInstance(reinterpret_cast<IUnknown *>(&made),
			Native(ApplicationClass::IID_IApplication), &made) == CLASS_E_NOAGGREGATION && made == nullptr);
		factory->Release();
	}

	SystemApplication * application = nullptr;
	result = ::CoCreateInstance(Native(ApplicationClassId), nullptr, CLSCTX_INPROC_SERVER,
		Native(ApplicationClass::IID_IApplication), reinterpret_cast<void **>(&application));
	Check("CoCreateInstance: the Application object", result == S_OK
		&& static_cast<void *>(application) == static_cast<void *>(&Game::Application));
	if (application != nullptr) {
		BSTR name = nullptr;
		Check("Get_Name: Tiberian Sun", application->Get_Name(&name) == S_OK && Text(name, L"Tiberian Sun"));
		::SysFreeString(name);
		name = nullptr;
		Check("Get_Short_Name: Sun", application->Get_Short_Name(&name) == S_OK && Text(name, L"Sun"));
		::SysFreeString(name);
		Check("Unknown_5: 0", application->Unknown_5() == S_OK);
		Check("Get_Name: no out", application->Get_Name(nullptr) == E_POINTER);
		void * self = nullptr;
		Check("Get_Application: itself", application->Get_Application(&self) == S_OK && self == application);
		Check("counts: 1", application->AddRef() == 1 && application->Release() == 1);

		SystemGameMap * map = nullptr;
		Check("QueryInterface IGameMap: the map object",
			application->QueryInterface(Native(ApplicationClass::IID_IGameMap), reinterpret_cast<void **>(&map)) == S_OK
			&& static_cast<void *>(map) == static_cast<void *>(&DisplayClass::Instance));
		if (map != nullptr) {
			Check("Is_Visible: (3, 4) mapped", map->Is_Visible(SystemCell{3, 4}) == 1);
			Check("Is_Visible: (2, 2) not", map->Is_Visible(SystemCell{2, 2}) == 0);
			IUnknown * unknown = nullptr;
			Check("map: IUnknown is the map", map->QueryInterface(SystemIUnknown, reinterpret_cast<void **>(&unknown))
				== S_OK && static_cast<void *>(unknown) == static_cast<void *>(&DisplayClass::Instance));
			Check("map: counts 1", map->AddRef() == 1 && map->Release() == 1);
		}
		application->Release();
	}

	SystemGameMap * map = nullptr;
	result = ::CoCreateInstance(Native(ApplicationClassId), nullptr, CLSCTX_INPROC_SERVER,
		Native(ApplicationClass::IID_IGameMap), reinterpret_cast<void **>(&map));
	Check("CoCreateInstance IGameMap: the map object", result == S_OK
		&& static_cast<void *>(map) == static_cast<void *>(&DisplayClass::Instance));
	if (map != nullptr) {
		Check("created map: (3, 4) mapped", map->Is_Visible(SystemCell{3, 4}) == 1);
	}

	// The running-object table, as WinMain fills it: the Application
	// object, then the map object under the same class id.
	unsigned long first = 0xFFFFFFFFul;
	unsigned long second = 0xFFFFFFFFul;
	Check("rot: the Application object", Platform_RegisterActiveObject(&Game::Application, ApplicationClassId, 1,
		&first) == 0 && Platform_IsActiveObjectRegistered(first));
	Check("rot: the map object", Platform_RegisterActiveObject(static_cast<IGameMap *>(&DisplayClass::Instance), ApplicationClassId, 1, &second) == 0
		&& Platform_IsActiveObjectRegistered(second) && second != first);
	IUnknown * active = nullptr;
	result = ::GetActiveObject(Native(ApplicationClassId), nullptr, &active);
	Check("GetActiveObject: found", result == S_OK && active != nullptr);
	if (active != nullptr) {
		SystemApplication * found = nullptr;
		Check("found: an IApplication", active->QueryInterface(Native(ApplicationClass::IID_IApplication),
			reinterpret_cast<void **>(&found)) == S_OK && found != nullptr);
		if (found != nullptr) {
			BSTR name = nullptr;
			Check("found: Get_Short_Name", found->Get_Short_Name(&name) == S_OK && Text(name, L"Sun"));
			::SysFreeString(name);
			found->Release();
		}
		active->Release();
	}
	Check("rot: revoked", Platform_RevokeActiveObject(first, nullptr) == S_OK && Platform_RevokeActiveObject(second, nullptr)
		== S_OK && !Platform_IsActiveObjectRegistered(first) && !Platform_IsActiveObjectRegistered(second));
	active = nullptr;
	Check("GetActiveObject: gone", ::GetActiveObject(Native(ApplicationClassId), nullptr, &active) != S_OK
		&& active == nullptr);
	Check("rot: a number not registered", Platform_RevokeActiveObject(first, nullptr) != S_OK);
	Check("CoDisconnectObject: the Application", Platform_CoDisconnectObject(&Game::Application, 0) == S_OK
		&& Platform_LastDisconnectedObject() == &Game::Application);

	Check("factory revoked", Platform_CoRevokeClassObject(number) == S_OK);
	factory = nullptr;
	Check("CoGetClassObject: gone", ::CoGetClassObject(Native(ApplicationClassId), CLSCTX_INPROC_SERVER, nullptr,
		SystemIClassFactory, reinterpret_cast<void **>(&factory)) != S_OK);
	Platform_RegisteredClassObjects().clear();
	Platform_RevokedClassObjects().clear();
	Platform_ClearComClasses();
	Platform_OleUninitialize();
}

// ---- WOLAPI ---------------------------------------------------------------

// A stand-in for WOLAPI's chat object, built by hand: its vtable an array
// of __stdcall functions taking the object first (the system's layout);
// the slots the test does not expect to be called abort.
struct FakeChat
{
	void * const * Vtable;
	LONG References;
	int Pumps;
	int Flag;
	int Count;
};

class FakePoint;
class FakeContainer;
FakePoint & Point();
FakeContainer & Container();

bool Same(REFIID left, ClassID const & right)
{
	return std::memcmp(&left, &right, sizeof(GUID)) == 0;
}

HRESULT STDMETHODCALLTYPE Chat_QueryInterface(FakeChat * self, REFIID id, void ** out);
ULONG STDMETHODCALLTYPE Chat_AddRef(FakeChat * self)
{
	return static_cast<ULONG>(++self->References);
}
ULONG STDMETHODCALLTYPE Chat_Release(FakeChat * self)
{
	return static_cast<ULONG>(--self->References);
}
HRESULT STDMETHODCALLTYPE Chat_PumpMessages(FakeChat * self); // slot 3, +0x0C
HRESULT STDMETHODCALLTYPE Chat_GetVersion(FakeChat *, unsigned long * version) // slot 20, +0x50
{
	*version = 0x10010;
	return S_OK;
}
HRESULT STDMETHODCALLTYPE Chat_RequestChannelPlayerCount(FakeChat * self, int flag, int count) // slot 63, +0xFC
{
	self->Flag = flag;
	self->Count = count;
	return S_OK;
}
void Unexpected()
{
	std::printf("FAIL an IChat slot the test does not expect\n");
	std::fflush(stdout);
	std::abort();
}

void * ChatSlots[64];
FakeChat TheChat{ChatSlots, 0, 0, 0, 0};

void FillChatSlots()
{
	for (void *& slot : ChatSlots) {
		slot = reinterpret_cast<void *>(&Unexpected);
	}
	ChatSlots[0] = reinterpret_cast<void *>(&Chat_QueryInterface);
	ChatSlots[1] = reinterpret_cast<void *>(&Chat_AddRef);
	ChatSlots[2] = reinterpret_cast<void *>(&Chat_Release);
	ChatSlots[3] = reinterpret_cast<void *>(&Chat_PumpMessages);
	ChatSlots[20] = reinterpret_cast<void *>(&Chat_GetVersion);
	ChatSlots[63] = reinterpret_cast<void *>(&Chat_RequestChannelPlayerCount);
}

class FakePoint final : public SystemIConnectionPoint
{
public:
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void ** out) override
	{
		*out = nullptr;
		return E_NOINTERFACE;
	}
	ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++References); }
	ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(--References); }
	HRESULT STDMETHODCALLTYPE GetConnectionInterface(IID *) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE GetConnectionPointContainer(IConnectionPointContainer **) override { return E_NOTIMPL; }
	// As a library's connection point: the sink asked for the event
	// interface and kept.
	HRESULT STDMETHODCALLTYPE Advise(IUnknown * sink, DWORD * cookie) override
	{
		void * events = nullptr;
		HRESULT const result = sink->QueryInterface(Native(WOL::IID_IChatEvent), &events);
		if (FAILED(result)) {
			return static_cast<HRESULT>(0x80040202u); // CONNECT_E_CANNOTCONNECT
		}
		Sink = static_cast<IUnknown *>(events);
		*cookie = 7;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE Unadvise(DWORD) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE EnumConnections(SystemIEnumConnections **) override { return E_NOTIMPL; }

	LONG References = 0;
	IUnknown * Sink = nullptr;
};

class FakeContainer final : public IConnectionPointContainer
{
public:
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void ** out) override
	{
		*out = nullptr;
		return E_NOINTERFACE;
	}
	ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++References); }
	ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(--References); }
	HRESULT STDMETHODCALLTYPE EnumConnectionPoints(SystemIEnumConnectionPoints **) override { return E_NOTIMPL; }
	HRESULT STDMETHODCALLTYPE FindConnectionPoint(REFIID id, SystemIConnectionPoint ** point) override
	{
		if (!Same(id, WOL::IID_IChatEvent)) {
			*point = nullptr;
			return static_cast<HRESULT>(0x80040200u); // CONNECT_E_NOCONNECTION
		}
		*point = &Point();
		Point().AddRef();
		return S_OK;
	}

	LONG References = 0;
};

FakePoint & Point()
{
	static FakePoint point;
	return point;
}

FakeContainer & Container()
{
	static FakeContainer container;
	return container;
}

HRESULT STDMETHODCALLTYPE Chat_QueryInterface(FakeChat * self, REFIID id, void ** out)
{
	if (Same(id, WOL::IID_IChat) || std::memcmp(&id, &SystemIUnknown, sizeof(GUID)) == 0) {
		*out = self;
		Chat_AddRef(self);
		return S_OK;
	}
	if (Same(id, WOL::IID_IConnectionPointContainer)) {
		*out = static_cast<IConnectionPointContainer *>(&Container());
		Container().AddRef();
		return S_OK;
	}
	*out = nullptr;
	return E_NOINTERFACE;
}

// The library's pump: the connected sink told the network status 0x1234
// through its slot 19 (+0x4C, OnNetStatus), called as the library would.
HRESULT STDMETHODCALLTYPE Chat_PumpMessages(FakeChat * self)
{
	++self->Pumps;
	if (Point().Sink != nullptr) {
		using NetStatus = HRESULT(STDMETHODCALLTYPE *)(void * sink, int res);
		void * const * const slots = *reinterpret_cast<void * const * const *>(Point().Sink);
		reinterpret_cast<NetStatus>(slots[0x4C / 4])(Point().Sink, 0x1234);
	}
	return S_OK;
}

class ChatFactory final : public IClassFactory
{
public:
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void ** out) override
	{
		if (std::memcmp(&id, &SystemIUnknown, sizeof(GUID)) == 0
			|| std::memcmp(&id, &SystemIClassFactory, sizeof(GUID)) == 0) {
			*out = static_cast<IClassFactory *>(this);
			return S_OK;
		}
		*out = nullptr;
		return E_NOINTERFACE;
	}
	ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
	ULONG STDMETHODCALLTYPE Release() override { return 1; }
	HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown * outer, REFIID id, void ** out) override
	{
		++Made;
		if (outer != nullptr) {
			*out = nullptr;
			return CLASS_E_NOAGGREGATION;
		}
		return Chat_QueryInterface(&TheChat, id, out);
	}
	HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { return S_OK; }

	int Made = 0;
};

int EventsSet = 0;

bool CountEvent(void *)
{
	++EventsSet;
	return true;
}

void TestWolapi()
{
	FillChatSlots();
	Check("OLE up", Platform_OleInitialize(nullptr) >= 0);
	ChatFactory factory;
	DWORD cookie = 0;
	Check("the stand-in library registered", ::CoRegisterClassObject(Native(WOL::CLSID_Chat), &factory,
		CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &cookie) == S_OK);

	// The game's CoCreateInstance (0x7E15FC): a class it did not register
	// is the system's.
	WOL::IChat * chat = nullptr;
	Check("CoCreateInstance: the library's chat object", Platform_CoCreateInstance(WOL::CLSID_Chat, nullptr, 1,
		WOL::IID_IChat, reinterpret_cast<void **>(&chat)) == 0 && static_cast<void *>(chat) == &TheChat
		&& factory.Made == 1 && TheChat.References == 1);
	if (chat == nullptr) {
		::CoRevokeClassObject(cookie);
		Platform_OleUninitialize();
		return;
	}

	unsigned long version = 0;
	Check("GetVersion (+0x50)", chat->GetVersion(&version) == 0 && version == 0x10010);

	// The sink connected as the start does (0x785370 with AtlAdvise).
	WOL::ChatEventSinkObject * const sink = new WOL::ChatEventSinkObject();
	unsigned long connection = 0;
	long const advised = WOL::Advise_Sink(chat, static_cast<WOL::IChatEvent *>(sink), WOL::IID_IChatEvent, &connection);
	Check("AtlAdvise: connected", advised == 0 && connection == 7
		&& static_cast<void *>(Point().Sink) == static_cast<void *>(static_cast<WOL::IChatEvent *>(sink)));
	Check("AtlAdvise: the container and the point released", Container().References == 0 && Point().References == 0);
	Check("AtlAdvise: the chat object's count back", TheChat.References == 1);

	// The library calls the sink back while the game pumps it.
	bool const savedAwaiting = WOL::AwaitingConnection;
	int const savedError = WOL::ConnectError;
	auto const savedHandler = Platform::SetEventHandler;
	Platform::SetEventHandler = &CountEvent;
	WOL::AwaitingConnection = true;
	WOL::ConnectError = 0;
	Check("PumpMessages (+0x0C)", chat->PumpMessages() == 0 && TheChat.Pumps == 1);
	Check("OnNetStatus (+0x4C) called back: the error kept, the event set", WOL::ConnectError == 0x1234
		&& EventsSet == 1);
	WOL::AwaitingConnection = savedAwaiting;
	WOL::ConnectError = savedError;
	Platform::SetEventHandler = savedHandler;

	Check("RequestChannelPlayerCount (+0xFC)", chat->RequestChannelPlayerCount(1, 6) == 0 && TheChat.Flag == 1
		&& TheChat.Count == 6);

	// The sink's own IUnknown slots as the library calls them.
	IUnknown * const events = Point().Sink;
	Check("sink: counted", events->AddRef() == 2 && events->Release() == 1);
	void * again = nullptr;
	Check("sink: IUnknown", events->QueryInterface(SystemIUnknown, &again) == S_OK && again == events);
	events->Release();
	Check("sink: another id refused", events->QueryInterface(Native(WOL::IID_IChat), &again) == E_NOINTERFACE
		&& again == nullptr);
	Point().Sink = nullptr;
	events->Release(); // the last reference: the sink goes

	Check("Release", chat->Release() == 0);
	Check("the stand-in library revoked", ::CoRevokeClassObject(cookie) == S_OK);
	Platform_OleUninitialize();
}

#endif

} // namespace

int main()
{
	TestFace();
#ifdef _WIN32
	TestApplication();
	TestWolapi();
#endif
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w28e_binarycom_test: all passed\n");
	return 0;
}
