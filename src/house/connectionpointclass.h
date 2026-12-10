#pragma once

#include "platform/com.h"
#include "runtime/lowervectors.h"
#include "runtime/vectorclass.h"

class AbstractClass;

// A COM connection point of the game's own (wave 19a): the class name is
// the executable's RTTI name (vtable 0x7E5CE4, 0x34 bytes); YRpp does not
// declare it, so the field names are chosen by behavior. A house makes
// one in its constructor (HouseClass::unknown_1607C, listed in its
// WaypointPath) for the interface {56272740-89BB-11D1-B707-00A024DDAFD1}
// (0x7E9550). Its sinks are kept as ConnectionData records (the vector's
// vtables are 0x7E5C84, VectorClass, and 0x7E5CC4, DynamicVectorClass).
//
// The model's COM objects are AbstractClass objects (IUnknown's three
// slots lead their vtable): the container and every sink are called
// through AbstractClass's QueryInterface, AddRef and Release.
class ConnectionPointClass final : public IConnectionPoint
{
public:
	// A point for `interfaceId` of `container`, which gets a reference
	// (AddRef, slot 1); no sinks (an empty vector with a growth of 10),
	// no reference of its own yet.
	ConnectionPointClass(ClassID const & interfaceId, AbstractClass * container);

	// Slot 0: `this` with a reference (AddRef through the vtable) for
	// IConnectionPoint {B196B286-...} (0x7F7CC0) and IUnknown (0x7F7C90),
	// 0; otherwise `*out` null and 0x80004002 (E_NOINTERFACE). 0x80004003
	// (E_POINTER) without `out`.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slot 1: the game's count of COM objects (LocomotionClass::
	// LocomotorCount, 0xABCD3C) and RefCount go up (InterlockedIncrement);
	// answers the new RefCount.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;

	// Slot 2: both counts go down; at no references left the container is
	// released (its slot 2), the sink list cleared (its slot 3) and freed,
	// and the object deleted. Quirk kept: the sinks themselves are not
	// released. Answers the RefCount left.
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// Slot 3: the interface id the point was made for; 0, or 0x80004003
	// (E_POINTER) without `interfaceId`.
	long OPENYR_SYSTEM_CALL GetConnectionInterface(ClassID * interfaceId) override;

	// Slot 4: what the container answers when asked for
	// IConnectionPointContainer ({B196B284-...}, 0x7F7CD0) into `out`.
	virtual long OPENYR_SYSTEM_CALL GetConnectionPointContainer(void ** out);

	// Slot 5: a cookie drawn first (ScenarioClass::NextUniqueID; 0 without
	// a scenario, as AbstractClass::Create_ID), then the sink asked for
	// the point's interface: refused, 0x80040202 (CONNECT_E_CANNOTCONNECT);
	// else that interface and the cookie are appended, the cookie handed
	// out, 0. A list that cannot take it answers 0x80040201
	// (CONNECT_E_ADVISELIMIT); quirk kept: the interface's reference is
	// then kept. 0x80004003 (E_POINTER) without `sink` or `cookie`.
	virtual long OPENYR_SYSTEM_CALL Advise(AbstractClass * sink, unsigned long * cookie);

	// Slot 6: the first sink advised under `cookie` taken out of the list,
	// 0; 0x80040200 (CONNECT_E_NOCONNECTION) when none was. Quirk kept: the
	// sink is not released.
	virtual long OPENYR_SYSTEM_CALL Unadvise(unsigned long cookie);

	// Slot 7: a new enumerator of the sinks (operator new(0x24), its
	// constructor in line: a copy of the list, each sink given a
	// reference, at its start), asked for IEnumConnections into `out`
	// (which gives it its reference); 0x80004003 (E_POINTER) without `out`,
	// 0x8007000E (E_OUTOFMEMORY) without memory.
	virtual long OPENYR_SYSTEM_CALL EnumConnections(IEnumConnections ** out);

	ClassID InterfaceId;                        // +0x04 (?) the interface the point connects
	long RefCount = 0;                          // +0x14 (?)
	AbstractClass * Container = nullptr;        // +0x18 (?) the container's IUnknown
	DynamicVectorClass<ConnectionData> Sinks;   // +0x1C (?) the advised sinks with their cookies

private:
	// Only Release deletes.
	~ConnectionPointClass();
};

// The enumerator a connection point's EnumConnections hands out: the RTTI
// name (vtable 0x7E5CA4, 0x24 bytes); field names by behavior. A copy of
// the point's sinks, each held with a reference, and a position in them.
class EnumConnectionsClass final : public IEnumConnections
{
public:
	// A copy of `sinks` (DynamicVectorClass's copy, in line), position 0,
	// no reference yet; then every sink counted gets one (AddRef, slot 1).
	explicit EnumConnectionsClass(DynamicVectorClass<ConnectionData> const & sinks);

	// Slot 0: `*out` cleared first; `this` with a reference (AddRef
	// through the vtable) for IUnknown (0x7F7C90) and IEnumConnections
	// {B196B287-...} (0x7F7CB0), 0; otherwise 0x80004002 (E_NOINTERFACE).
	// 0x80004003 (E_POINTER) without `out`.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slot 1: the game's count of COM objects (0xABCD3C) and RefCount go
	// up; answers the new RefCount.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;

	// Slot 2: both counts go down; at no references left every sink is
	// released (slot 2 of each), the list cleared (its slot 3) and freed,
	// and the object deleted. Answers the RefCount left.
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// Slot 3: up to `count` records from the position on into
	// `connections`, each sink given a reference, moving the position;
	// their number into `*fetched` when given (cleared first). 0x80004003
	// (E_POINTER) without `connections`; 0x80070057 (E_INVALIDARG) without
	// `fetched` when `count` is 2 or more. Quirk kept: 0 (S_OK) when any
	// record was given, else 0x80004005 (E_FAIL), not S_FALSE, also when
	// fewer than `count` were.
	long OPENYR_SYSTEM_CALL Next(unsigned long count, ConnectionData * connections, unsigned long * fetched) override;

	// Slot 4: the position moves on by `count`, unchecked; 0.
	long OPENYR_SYSTEM_CALL Skip(unsigned long count) override;

	// Slot 5: the position back to 0; 0.
	long OPENYR_SYSTEM_CALL Reset() override;

	// Slot 6: a new enumerator (operator new(0x24), in line) with this
	// one's position and a copy of its sinks (each given a reference),
	// handed out with one reference, 0; 0x80004003 (E_POINTER) without
	// `out`, 0x8007000E (E_OUTOFMEMORY) without memory.
	long OPENYR_SYSTEM_CALL Clone(IEnumConnections ** out) override;

	DynamicVectorClass<ConnectionData> Sinks; // +0x04 (?) the copy
	int Index = 0;                            // +0x1C (?) the position of the next record
	long RefCount = 0;                        // +0x20 (?)

private:
	// Clone's copy.
	EnumConnectionsClass(EnumConnectionsClass const & other);

	// Only Release deletes.
	~EnumConnectionsClass();
};
