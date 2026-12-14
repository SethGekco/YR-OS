#pragma once

#include "core/basicstructures.h"
#include "platform/cominterfaces.h"
#include "platform/systemcall.h"
#include "platform/window.h"

#include <cstring>
#include <vector>

// Platform shim, not a conversion: stands in for the COM library calls the
// converted code makes. LocomotionClass::CreateInstance (0x41C250) creates
// locomotors by class id: the game registers a class factory per locomotor
// with the COM library; here a creator function is registered per class id
// instead. Game::ShutDown (0x6BEC60) takes the game's automation object
// off the running-object table and closes the library; it posts two window
// messages on the way, which live here too (the posted-message queue), as
// does the one CloseWindow call (DisplayClass::InitGUI).
//
// Wave 28d, on Windows (_WIN32): the game's persistent classes are this
// program's own C++ objects, not binary COM, so their creation, loading,
// saving and running stay in process as described below. The system calls
// the executable makes are real (platform/comsystem.h): OleInitialize and
// OleUninitialize (the count kept as well); CoRegisterClassObject (the
// Application class's factory, binary COM, registered itself; for the
// others a class object of the shim's own, whose CreateInstance makes
// nothing; the creator registered in process as here, only when the
// system took the class) and CoRevokeClassObject (the records kept);
// RegisterActiveObject, RevokeActiveObject and CoDisconnectObject (the
// Application object and the map object's face, binary COM; the records
// kept); PostMessageA, PostQuitMessage, CloseWindow, IsDialogMessageA,
// TranslateAcceleratorA, TranslateMessage, DispatchMessageA and
// DefWindowProcA for the system's windows and no window (the handlers
// still first); SysAllocString, SysStringLen and SysFreeString.
// Modelling: a window a test made up (not null, no window of the system)
// is answered and recorded as on the host, as a handler would. A class id
// the game did not register (WOLAPI's, the browser's) is the system's to
// make: binary COM of another program (session/wol.h, wol/eventsinks.h).

// What a registered creator does: makes a new object of its class and
// answers the interface `interfaceId` of it in `*out` (with one reference),
// returning 0 (S_OK) or a failure HRESULT with `*out` null.
using Platform_ComCreator = long (*)(ClassID const & interfaceId, void ** out);

// Registers `creator` for `classId` (replacing an earlier registration).
void Platform_RegisterComClass(ClassID const & classId, Platform_ComCreator creator);

// Forgets every registration (the tests).
void Platform_ClearComClasses();

// CoCreateInstance: 0x80004003 (E_POINTER) for a null `out`; `*out` is
// cleared first. A class registered here (the game's own): 0x80040110
// (CLASS_E_NOAGGREGATION) with an outer object, else the creator's answer;
// `context` (CLSCTX) is not looked at for those. Any other class: on
// Windows (_WIN32) the system's CoCreateInstance (0x7E15FC) with the
// arguments given, an object of a component outside the game (Blowfish.dll's
// cipher) that is binary COM; on the host CLASS_E_NOAGGREGATION with an
// outer object, else 0x80040154 (REGDB_E_CLASSNOTREG).
long Platform_CoCreateInstance(ClassID const & classId, void * outer, unsigned context, ClassID const & interfaceId, void ** out);

// OleRun: an object in this process is always running; 0 (S_OK), or
// 0x80070057 (E_INVALIDARG) for null. Modelling: also for a system object
// (the system's OleRun asks it for IRunnableObject and answers S_OK when it
// has none, as an in-process server's object like the cipher has none).
long Platform_OleRun(void * unknown);

// Whether two ids are the same 16 bytes: IsEqualGUID, a memcmp of the
// whole id (in line in the executable, `repe cmpsd` over four words).
inline bool Platform_SameId(ClassID const & left, ClassID const & right)
{
	return std::memcmp(&left, &right, sizeof(ClassID)) == 0;
}

// The stream the save-game code reads and writes objects through (the
// platform's IStream, {0000000C-0000-0000-C000-000000000046}). Only the two
// methods the game calls are declared, in the interface's order after
// IUnknown: Read is slot 3 (+0x0C) and Write slot 4 (+0x10); both answer an
// HRESULT (negative as a 32-bit value on failure) and store the number of
// bytes moved in the last argument when it is given (the game always
// passes null). The game never keeps or releases a stream it is handed, so
// the IUnknown part is left out (which puts Read at +0x00 here). Both are
// __stdcall, as every COM method is (OPENYR_SYSTEM_CALL).
struct IStream
{
	virtual long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) = 0;                  // +0x0C
	virtual long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) = 0;        // +0x10

protected:
	~IStream() = default;
};

// A connection point ({B196B286-BAB4-101A-B69C-00AA00341D07}) as far as
// the game calls one: IUnknown, then GetConnectionInterface (slot 3,
// +0x0C), which names the event interface it connects. The game's own is
// ConnectionPointClass (house/connectionpointclass.h), which declares the
// interface's other four slots; a house makes one (HouseClass::
// WaypointPath holds them). Like every COM method in the executable, each
// slot of these interfaces is __stdcall, `this` on the stack
// (OPENYR_SYSTEM_CALL).
struct IConnectionPoint
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                       // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                      // +0x08
	virtual long OPENYR_SYSTEM_CALL GetConnectionInterface(ClassID * interfaceId) = 0;          // +0x0C

protected:
	~IConnectionPoint() = default;
};

// A connection point's sink record (runtime/lowervectors.h).
struct ConnectionData;

// The enumerator of a connection point's sinks (IEnumConnections,
// {B196B287-BAB4-101A-B69C-00AA00341D07}): IUnknown, then Next (slot 3,
// +0x0C), Skip (4), Reset (5) and Clone (6). The game's own is
// EnumConnectionsClass (house/connectionpointclass.h).
struct IEnumConnections
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0;                    // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                                          // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                                         // +0x08
	virtual long OPENYR_SYSTEM_CALL Next(unsigned long count, ConnectionData * connections, unsigned long * fetched) = 0; // +0x0C
	virtual long OPENYR_SYSTEM_CALL Skip(unsigned long count) = 0;                                                  // +0x10
	virtual long OPENYR_SYSTEM_CALL Reset() = 0;                                                                    // +0x14
	virtual long OPENYR_SYSTEM_CALL Clone(IEnumConnections ** out) = 0;                                             // +0x18

protected:
	~IEnumConnections() = default;
};

// The enumerator of a container's connection points
// ({B196B285-BAB4-101A-B69C-00AA00341D07}): IUnknown, then Next (slot 3,
// +0x0C), Skip (4), Reset (5) and Clone (6). The game's own is
// EnumConnectionPointsClass (house/enumconnectionpointsclass.h).
struct IEnumConnectionPoints
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0;                       // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                                             // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                                            // +0x08
	virtual long OPENYR_SYSTEM_CALL Next(unsigned long count, IConnectionPoint ** points, unsigned long * fetched) = 0; // +0x0C
	virtual long OPENYR_SYSTEM_CALL Skip(unsigned long count) = 0;                                                     // +0x10
	virtual long OPENYR_SYSTEM_CALL Reset() = 0;                                                                       // +0x14
	virtual long OPENYR_SYSTEM_CALL Clone(IEnumConnectionPoints ** out) = 0;                                           // +0x18

protected:
	~IEnumConnectionPoints() = default;
};

// OleLoadFromStream: reads the class id an object was saved under (16
// bytes: 0x8003001E, STG_E_READFAULT, when the stream has fewer), makes an
// object of that class (Platform_CoCreateInstance, asked for
// `interfaceId`), and has it load itself from the stream. `*out` gets the
// interface, with one reference, also when the load failed; the load's
// HRESULT is the answer. 0x80070057 (E_INVALIDARG) without a stream or
// `out`. The object is loaded through its IPersistStream (asked of it,
// used and released); when it has none, it is released, `*out` emptied,
// and that HRESULT is the answer.
long Platform_OleLoadFromStream(IStream * stream, ClassID const & interfaceId, void ** out);

// OleSaveToStream: writes the class id the object names (its GetClassID,
// 16 bytes) and has the object save itself to the stream with the dirty
// flag cleared (Save(stream, TRUE)). 0x80070057 (E_INVALIDARG) without an
// object or a stream; a failed GetClassID or write is the answer as it
// comes; otherwise the Save's HRESULT. A locomotor's IPersistStream or a
// game object's (the one an AbstractClass answers for itself): the saved
// game's object writer (Game::Save_All) passes every object through it.
long Platform_OleSaveToStream(COM::IPersistStream * object, IStream * stream);

// The same load for a game object: the saved game's object reader
// (Game::Load_All) makes every object through it, its factory answering
// the object itself (AbstractClass::QueryInterface answers `this` for
// IUnknown and IPersistStream), so the new object is loaded as an
// AbstractClass (its Load slot, +0x14 of the IPersistStream part).
long Platform_OleLoadObjectFromStream(IStream * stream, ClassID const & interfaceId, void ** out);

// RegisterActiveObject (OLEAUT32 ordinal 33, 0x7E1370) and
// RevokeActiveObject (ordinal 34, 0x7E1384): 0x80070057 (E_INVALIDARG)
// for a null object or `registration`. On Windows the system's
// running-object table (`object` binary COM: the Application object, the
// map object's face), its answers and numbers. On the host this
// process's: Register answers 0 (S_OK) with a fresh number in
// `*registration` (counting up from 1; never 0xFFFFFFFF, which the game
// keeps for "none"), `classId` and `flags` not kept; Revoke answers S_OK
// and forgets the registration, 0x80070057 for a number not registered.
// Either way the registrations made and not revoked are recorded.
long Platform_RegisterActiveObject(void * object, ClassID const & classId, unsigned flags, unsigned long * registration);
long Platform_RevokeActiveObject(unsigned long registration, void * reserved);
// Whether `registration` is on the table (the tests).
bool Platform_IsActiveObjectRegistered(unsigned long registration);

// CoRegisterClassObject (ole32, 0x7E15D8): the class object `classObject`
// (an IClassFactory) of `classId` registered by WinMain (System::WinMain
// 0x6BB9A0; CLSCTX `context` and REGCLS `flags`, neither kept). The
// host's registry makes objects through creator functions, not class
// objects, so `creator` (what CoCreateInstance is to run for the class:
// the class object's CreateInstance without an outer object) is
// registered in its place (Platform_RegisterComClass), and the class
// object is remembered with its number for the tests. Answers 0 (S_OK)
// with a fresh number in `*registration` (counting up from 1); 0x80070057
// (E_INVALIDARG) for a null class object or `registration`, nothing
// registered and `*registration` left as it was. On Windows the system
// registers `classObject` itself when `binary` (the Application class's
// TiberianSunClassFactory, binary COM), else a class object of the
// shim's own; its number is the one answered.
struct Platform_ClassObject
{
	ClassID Id;
	void * Object;
	unsigned long Registration;
};
long Platform_CoRegisterClassObject(ClassID const & classId, void * classObject, Platform_ComCreator creator,
	unsigned context, unsigned flags, unsigned long * registration, bool binary = false);
// The registrations made, oldest first (the tests read and clear it).
std::vector<Platform_ClassObject> & Platform_RegisteredClassObjects();

// CoRevokeClassObject (ole32, 0x7E15CC): the class object WinMain
// registered as `registration` (CoRegisterClassObject) taken back. The
// number is remembered, in order, for the tests, and the answer is 0
// (S_OK); the class's creator stays registered (the registry outlives the
// game's shutdown, the only caller).
long Platform_CoRevokeClassObject(unsigned long registration);

// Not the executable's (Library Delta 2): a system DLL that cannot be
// registered used in process (platform/comsystem.h Register_Dll_Class);
// false off Windows.
bool Platform_RegisterDllClass(char const * dll, ClassID const & classId);
extern bool (*Platform_RegisterDllClassHandler)(char const * dll, ClassID const & classId);
std::vector<unsigned long> & Platform_RevokedClassObjects();

// CoDisconnectObject (ole32, 0x7E15DC): 0x80070057 (E_INVALIDARG) for
// null; on Windows the system's (`object` binary COM) and its answer; on
// the host no other process ever holds one of this process's objects, so
// nothing is cut and the answer is 0 (S_OK). The object is remembered for
// the tests.
long Platform_CoDisconnectObject(void * object, unsigned long reserved);
void const * Platform_LastDisconnectedObject();

// OleInitialize (ole32, 0x7E15D4) and OleUninitialize (0x7E15D0): a count
// of the initializations. Initialize answers 0 (S_OK) for the first, 1
// (S_FALSE) for every later one; Uninitialize takes one back (nothing at
// 0).
long Platform_OleInitialize(void * reserved);
void Platform_OleUninitialize();
int Platform_OleInitializeCount();

// PostMessageA (user32, 0x7E14AC) and PostQuitMessage (0x7E1444): the
// message goes to the end of this thread's posted-message queue
// (PostQuitMessage posts WM_QUIT, 0x12, its code as wParam, to no window).
// PostMessage answers 1 (TRUE). Nothing takes messages off the queue but
// the tests (the message pump's queue reader, Peek_Message 0x53E770,
// converted in wave 15a, asks Platform::Peek_Window_Message instead).
struct Platform_PostedMessage
{
	void * Window;
	unsigned Id;
	unsigned long WParam;
	long LParam;
};
int Platform_PostMessage(void * window, unsigned message, unsigned long wParam, long lParam);
void Platform_PostQuitMessage(int code);
// The queue, oldest first (the tests read and clear it).
std::vector<Platform_PostedMessage> & Platform_PostedMessages();

// CloseWindow (user32, 0x7E13C4): minimizes `window` (it does not destroy
// it). There are no windows on the host: a non-null window is remembered
// for the tests and the answer is 1 (TRUE); null answers 0.
int Platform_CloseWindow(void * window);
void const * Platform_LastMinimizedWindow();

// The user32 calls the message pump (0x5D4D50) makes on each message:
// IsDialogMessageA (0x7E14F4), TranslateAcceleratorA (0x7E14F8),
// TranslateMessage (0x7E14BC) and DispatchMessageA (0x7E14C0). There are
// no dialogs, accelerator tables or window procedures on the host: the
// first two answer what the handler a test installs answers, 0 (not
// taken) without one; the last two append the message to a record the
// tests read and clear, and answer 0.
int Platform_IsDialogMessage(void * dialog, Platform::Message * message);
int Platform_TranslateAccelerator(void * window, void * accelerator, Platform::Message * message);
int Platform_TranslateMessage(Platform::Message const * message);
long Platform_DispatchMessage(Platform::Message const * message);
extern int (*Platform_IsDialogMessageHandler)(void * dialog, Platform::Message * message);
extern int (*Platform_TranslateAcceleratorHandler)(void * window, void * accelerator, Platform::Message * message);
// The messages translated and dispatched, oldest first.
std::vector<Platform::Message> & Platform_TranslatedMessages();
std::vector<Platform::Message> & Platform_DispatchedMessages();

// DefWindowProcA (user32, 0x7E1394): Windows' default handling of a
// window message. There are no windows on the host: the message is
// appended to a record the tests read and clear, and the answer is 0.
long Platform_DefWindowProc(void * window, unsigned message, unsigned long wParam, long lParam);
std::vector<Platform::Message> & Platform_DefaultMessages();

// SysAllocString (oleaut32 ordinal 2, the import at 0x7E1368): a new BSTR
// holding `text` up to its terminator: the length in bytes in the four
// bytes before the answer, the units, a terminator. Null for null text.
// SysStringLen (ordinal 7) answers its length in units (0 for null);
// SysFreeString (ordinal 6) frees one (nothing for null).
WideChar * Platform_SysAllocString(WideChar const * text);
unsigned Platform_SysStringLen(WideChar const * text);
void Platform_SysFreeString(WideChar * text);
