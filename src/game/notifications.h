#pragma once

#include "runtime/vectorclass.h"

class AbstractClass;

// Two more of the lists of objects told when a pointer dies (YRpp
// Notifications.h, PointerExpiredNotification; the object-side lists,
// NotifyInvalidObject, NotifyInvalidType and NotifyInvalidTag, are statics
// of PointerExpiredNotification in object/pointerexpirednotification.h).
// Each is a DynamicVectorClass<AbstractClass*> at a fixed address in the
// executable; the names are YRpp's. MERGE: into PointerExpiredNotification
// when that header takes them.
extern DynamicVectorClass<AbstractClass *> NotifyInvalidActionOrEvent;  // 0xB0F658  TActionClass and TEventClass
extern DynamicVectorClass<AbstractClass *> NotifyInvalidTrigger;        // 0xB0F708  TriggerClass
