#include "object/pointerexpirednotification.h"

// The four lists are zero-initialized globals in the executable (empty
// vectors with the default CapacityIncrement of 10).
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidObject;
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidType;
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidTag;
PointerExpiredNotification PointerExpiredNotification::NotifyInvalid_A8E360;
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidActionOrEvent;
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidTrigger;
