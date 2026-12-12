#include "house/connectionpointclass.h"

#include "abstract/abstractclass.h"
#include "locomotion/locomotionclass.h"
#include "platform/storage.h"
#include "scenario/scenarioclass.h"

#include <new>

namespace {

// IID_IConnectionPoint, {B196B286-BAB4-101A-B69C-00AA00341D07} (0x7F7CC0).
ClassID const ConnectionPointId{0xB196B286u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};
// IID_IEnumConnections, {B196B287-...} (0x7F7CB0).
ClassID const EnumConnectionsId{0xB196B287u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};
// IID_IConnectionPointContainer, {B196B284-...} (0x7F7CD0).
ClassID const ConnectionPointContainerId{0xB196B284u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}}; // 0x7F7CD0

// A sink record's interface as the model's COM object.
AbstractClass * SinkOf(ConnectionData const & record)
{
	return static_cast<AbstractClass *>(record.Sink);
}

} // namespace

// gamemd 0x4A0870 ConnectionPointClass::ConnectionPointClass(IID const &, IUnknown *)
ConnectionPointClass::ConnectionPointClass(ClassID const & interfaceId, AbstractClass * container)
	: InterfaceId(interfaceId) // +0x04, four words
	, RefCount(0)              // +0x14
	, Container(container)     // +0x18
	, Sinks()                  // +0x1C: no storage, initialized, a growth of 10, none counted
{
	container->AddRef(); // slot 1
}

// The deleting part of Release (0x4A0540), in line there; the same steps
// stand alone at 0x4A08D0 (no caller: the vtable has no destructor slot).
// gamemd 0x4A08D0 ConnectionPointClass::~ConnectionPointClass()
ConnectionPointClass::~ConnectionPointClass()
{
	Container->Release(); // slot 2
	Sinks.Clear();        // slot 3 of the vector (0x4A0EB0)
	// VectorClass's destructor in line, then operator delete (0x7C8B3D).
}

// gamemd 0x4A04B0 ConnectionPointClass::QueryInterface(IID const &, void **)
long OPENYR_SYSTEM_CALL ConnectionPointClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	void * found = nullptr;
	if (Platform_SameId(interfaceId, ConnectionPointId) || Platform_SameId(interfaceId, Platform::UnknownId)) {
		found = static_cast<IConnectionPoint *>(this);
	}
	*out = found;
	if (found == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // slot 1, through the vtable
	return 0;
}

// gamemd 0x4A0520 ConnectionPointClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL ConnectionPointClass::AddRef()
{
	++LocomotionClass::LocomotorCount; // 0xABCD3C
	return static_cast<unsigned long>(++RefCount); // InterlockedIncrement, +0x14
}

// gamemd 0x4A0540 ConnectionPointClass::Release()
unsigned long OPENYR_SYSTEM_CALL ConnectionPointClass::Release()
{
	--LocomotionClass::LocomotorCount; // 0xABCD3C
	long const left = --RefCount;     // InterlockedDecrement, +0x14
	if (left == 0) {
		delete this;
	}
	return static_cast<unsigned long>(left);
}

// gamemd 0x4A05D0 ConnectionPointClass::GetConnectionInterface(IID *)
long OPENYR_SYSTEM_CALL ConnectionPointClass::GetConnectionInterface(ClassID * interfaceId)
{
	if (interfaceId == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	*interfaceId = InterfaceId; // +0x04, four words
	return 0;
}

// gamemd 0x4A0610 ConnectionPointClass::GetConnectionPointContainer(IConnectionPointContainer **)
long OPENYR_SYSTEM_CALL ConnectionPointClass::GetConnectionPointContainer(void ** out)
{
	return Container->QueryInterface(ConnectionPointContainerId, out); // +0x18, slot 0
}

// gamemd 0x4A0630 ConnectionPointClass::Advise(IUnknown *, unsigned long *)
long OPENYR_SYSTEM_CALL ConnectionPointClass::Advise(AbstractClass * sink, unsigned long * cookie)
{
	if (sink == nullptr || cookie == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	// Scenario->NextUniqueID (0xA8B230, 0x68BCB0); the model's scenario may
	// be absent.
	unsigned long const drawn = ScenarioClass::Instance != nullptr
		? static_cast<unsigned long>(ScenarioClass::Instance->NextUniqueID()) : 0;
	void * connected = nullptr;
	if (static_cast<int>(sink->QueryInterface(InterfaceId, &connected)) < 0) { // slot 0, +0x04
		return static_cast<long>(0x80040202u); // CONNECT_E_CANNOTCONNECT
	}
	ConnectionData record;
	record.Sink = connected;
	record.Cookie = drawn;
	if (!Sinks.AddItem(record)) { // DynamicVectorClass::AddItem in line, +0x1C
		return static_cast<long>(0x80040201u); // CONNECT_E_ADVISELIMIT
	}
	*cookie = drawn;
	return 0;
}

// gamemd 0x4A0700 ConnectionPointClass::Unadvise(unsigned long)
long OPENYR_SYSTEM_CALL ConnectionPointClass::Unadvise(unsigned long cookie)
{
	for (int i = 0; i < Sinks.Count; ++i) { // +0x2C
		if (Sinks.Items[i].Cookie == cookie) { // +0x20
			Sinks.RemoveItem(i); // in line: Count down, the later records moved down one
			return 0;
		}
	}
	return static_cast<long>(0x80040200u); // CONNECT_E_NOCONNECTION
}

// gamemd 0x4A0760 ConnectionPointClass::EnumConnections(IEnumConnections **)
long OPENYR_SYSTEM_CALL ConnectionPointClass::EnumConnections(IEnumConnections ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	auto * const enumerator = new (std::nothrow) EnumConnectionsClass(Sinks); // operator new(0x24)
	if (enumerator == nullptr) {
		return static_cast<long>(0x8007000Eu); // E_OUTOFMEMORY
	}
	void * answered = nullptr;
	long const result = enumerator->QueryInterface(EnumConnectionsId, &answered); // slot 0
	*out = static_cast<IEnumConnections *>(answered);
	return result;
}

// EnumConnections's constructor, in line there (0x4A0760); the same steps
// stand alone at 0x4A02B0 (no caller).
// gamemd 0x4A02B0 EnumConnectionsClass::EnumConnectionsClass(DynamicVectorClass<ConnectionData> const &)
EnumConnectionsClass::EnumConnectionsClass(DynamicVectorClass<ConnectionData> const & sinks)
	: Sinks(sinks) // VectorClass::Clear (0x4A10A0) on the empty vector first, then the copy
	, Index(0)     // +0x1C
	, RefCount(0)  // +0x20
{
	for (int i = 0; i < Sinks.Count; ++i) { // +0x14, read again each step
		SinkOf(Sinks.Items[i])->AddRef(); // slot 1
	}
}

// Clone's constructor, in line there (0x4A0190); the same steps stand
// alone at 0x4A0380 (no caller).
// gamemd 0x4A0380 EnumConnectionsClass::EnumConnectionsClass(EnumConnectionsClass const &)
EnumConnectionsClass::EnumConnectionsClass(EnumConnectionsClass const & other)
	: Sinks(other.Sinks)
	, Index(other.Index)
	, RefCount(0)
{
	for (int i = 0; i < Sinks.Count; ++i) {
		SinkOf(Sinks.Items[i])->AddRef();
	}
}

// The deleting part of Release (0x4A0010), in line there; the same steps
// stand alone at 0x4A0450 (no caller: the vtable has no destructor slot).
// gamemd 0x4A0450 EnumConnectionsClass::~EnumConnectionsClass()
EnumConnectionsClass::~EnumConnectionsClass()
{
	for (int i = 0; i < Sinks.Count; ++i) { // the count read again each step
		SinkOf(Sinks.Items[i])->Release(); // slot 2
	}
	Sinks.Clear(); // slot 3 of the vector
	// VectorClass's destructor in line, then operator delete (0x7C8B3D).
}

// gamemd 0x49FF80 EnumConnectionsClass::QueryInterface(IID const &, void **)
long OPENYR_SYSTEM_CALL EnumConnectionsClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	*out = nullptr;
	if (Platform_SameId(interfaceId, Platform::UnknownId)) {
		*out = static_cast<IEnumConnections *>(this);
	}
	if (Platform_SameId(interfaceId, EnumConnectionsId)) {
		*out = static_cast<IEnumConnections *>(this);
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u);
	}
	AddRef(); // slot 1, through the vtable
	return 0;
}

// gamemd 0x49FFF0 EnumConnectionsClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL EnumConnectionsClass::AddRef()
{
	++LocomotionClass::LocomotorCount; // 0xABCD3C
	return static_cast<unsigned long>(++RefCount); // InterlockedIncrement, +0x20
}

// gamemd 0x4A0010 EnumConnectionsClass::Release()
unsigned long OPENYR_SYSTEM_CALL EnumConnectionsClass::Release()
{
	--LocomotionClass::LocomotorCount; // 0xABCD3C
	long const left = --RefCount;     // InterlockedDecrement, +0x20
	if (left == 0) {
		delete this;
	}
	return static_cast<unsigned long>(left);
}

// gamemd 0x4A00B0 EnumConnectionsClass::Next(unsigned long, CONNECTDATA *, unsigned long *)
long OPENYR_SYSTEM_CALL EnumConnectionsClass::Next(unsigned long count, ConnectionData * connections, unsigned long * fetched)
{
	if (connections == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	if (count >= 2 && fetched == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	if (fetched != nullptr) {
		*fetched = 0;
	}
	unsigned long given = 0;
	while (given < count && Index < Sinks.Count) { // +0x1C, +0x14
		ConnectionData const & record = Sinks.Items[Index]; // +0x08
		SinkOf(record)->AddRef(); // slot 1
		*connections++ = record;
		++Index;
		++given;
	}
	if (fetched != nullptr) {
		*fetched = given;
	}
	return given != 0 ? 0 : static_cast<long>(0x80004005u); // E_FAIL
}

// gamemd 0x4A0160 EnumConnectionsClass::Skip(unsigned long)
long OPENYR_SYSTEM_CALL EnumConnectionsClass::Skip(unsigned long count)
{
	Index += static_cast<int>(count);
	return 0;
}

// gamemd 0x4A0180 EnumConnectionsClass::Reset()
long OPENYR_SYSTEM_CALL EnumConnectionsClass::Reset()
{
	Index = 0;
	return 0;
}

// gamemd 0x4A0190 EnumConnectionsClass::Clone(IEnumConnections **)
long OPENYR_SYSTEM_CALL EnumConnectionsClass::Clone(IEnumConnections ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	auto * const clone = new (std::nothrow) EnumConnectionsClass(*this); // operator new(0x24)
	if (clone == nullptr) {
		return static_cast<long>(0x8007000Eu);
	}
	clone->RefCount = 0; // written again before the reference
	clone->AddRef();     // slot 1
	*out = clone;
	return 0;
}
