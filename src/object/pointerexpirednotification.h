#pragma once

#include "runtime/vectorclass.h"

class AbstractClass;

// A list of objects that want to hear that a pointer of some kind has
// expired (YRpp Notifications.h). An object registers in a list when it is
// constructed and is told through its PointerExpired slot whenever an
// object of that kind dies. Four such lists exist as globals; the first
// three are YRpp's names, the fourth YRpp does not name.
struct PointerExpiredNotification
{
	DynamicVectorClass<AbstractClass *> Array;  // +0x00

	// Objects that hold ObjectClass pointers. The same storage is what YRpp
	// also calls AbstractClass::Array (0xB0F720): the lower range's header
	// does not declare it, so it lives here.
	static PointerExpiredNotification NotifyInvalidObject;  // 0xB0F720

	// Objects that hold AbstractTypeClass pointers.
	static PointerExpiredNotification NotifyInvalidType;    // 0xB0F670

	// Objects that hold TagClass pointers.
	static PointerExpiredNotification NotifyInvalidTag;     // 0xB0F618

	// (?) The fourth list every ObjectClass registers in (the constructor's
	// first). Named by its address; what expires through it is not known.
	static PointerExpiredNotification NotifyInvalid_A8E360; // 0xA8E360

	// Objects that hold TActionClass and TEventClass pointers (the two
	// classes register themselves), and those that hold TriggerClass
	// pointers (YRpp's names).
	static PointerExpiredNotification NotifyInvalidActionOrEvent; // 0xB0F658
	static PointerExpiredNotification NotifyInvalidTrigger;       // 0xB0F708

	// Objects that hold HouseClass and NeuronClass pointers (YRpp's names).
	// TeamClass registers in the neuron list; nothing converted registers
	// in the house list yet.
	static PointerExpiredNotification NotifyInvalidHouse;   // 0xB0F6C8
	static PointerExpiredNotification NotifyInvalidNeuron;  // 0xB0F6F0

	// The other four lists AbstractClass::AnnounceExpiredPointer walks
	// (YRpp's names): holders of AnimClass, FactoryClass, TeamClass and
	// WaypointClass pointers.
	static PointerExpiredNotification NotifyInvalidAnim;      // 0xB0F5B8
	static PointerExpiredNotification NotifyInvalidFactory;   // 0xB0F640
	static PointerExpiredNotification NotifyInvalidTeam;      // 0xB0F5D8
	static PointerExpiredNotification NotifyInvalidWaypoint;  // 0xB0F5F0
};
