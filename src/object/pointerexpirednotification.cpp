#include "object/pointerexpirednotification.h"

// The four lists are zero-initialized globals in the executable (empty
// vectors with the default CapacityIncrement of 10).
// gamemd 0x7252D0 PointerExpiredNotification::NotifyInvalidObject initializer (?)
// gamemd 0x725310 PointerExpiredNotification::NotifyInvalidObject exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidObject;
// gamemd 0x725350 PointerExpiredNotification::NotifyInvalidType initializer (?)
// gamemd 0x725390 PointerExpiredNotification::NotifyInvalidType exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidType;
// gamemd 0x7253D0 PointerExpiredNotification::NotifyInvalidTag initializer (?)
// gamemd 0x725410 PointerExpiredNotification::NotifyInvalidTag exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidTag;
// gamemd 0x4E7AE0 PointerExpiredNotification::NotifyInvalid_A8E360 initializer (?)
// gamemd 0x4E7B20 PointerExpiredNotification::NotifyInvalid_A8E360 exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalid_A8E360;
// gamemd 0x7255D0 PointerExpiredNotification::NotifyInvalidActionOrEvent initializer (?)
// gamemd 0x725610 PointerExpiredNotification::NotifyInvalidActionOrEvent exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidActionOrEvent;
// gamemd 0x725450 PointerExpiredNotification::NotifyInvalidTrigger initializer (?)
// gamemd 0x725490 PointerExpiredNotification::NotifyInvalidTrigger exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidTrigger;
// gamemd 0x725750 PointerExpiredNotification::NotifyInvalidHouse initializer (?)
// gamemd 0x725790 PointerExpiredNotification::NotifyInvalidHouse exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidHouse;
// gamemd 0x7257D0 PointerExpiredNotification::NotifyInvalidNeuron initializer (?)
// gamemd 0x725810 PointerExpiredNotification::NotifyInvalidNeuron exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidNeuron;
// gamemd 0x7254D0 PointerExpiredNotification::NotifyInvalidAnim initializer (?)
// gamemd 0x725510 PointerExpiredNotification::NotifyInvalidAnim exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidAnim;
// gamemd 0x725550 PointerExpiredNotification::NotifyInvalidFactory initializer (?)
// gamemd 0x725590 PointerExpiredNotification::NotifyInvalidFactory exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidFactory;
// gamemd 0x7256D0 PointerExpiredNotification::NotifyInvalidTeam initializer (?)
// gamemd 0x725710 PointerExpiredNotification::NotifyInvalidTeam exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidTeam;
// gamemd 0x725650 PointerExpiredNotification::NotifyInvalidWaypoint initializer (?)
// gamemd 0x725690 PointerExpiredNotification::NotifyInvalidWaypoint exit routine (?)
PointerExpiredNotification PointerExpiredNotification::NotifyInvalidWaypoint;
