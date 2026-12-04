#include "target/targetindex.h"

// The registry itself; the IndexClass constructor (0x52B080) leaves it
// empty, as the executable's zeroed storage does.
// gamemd 0x6E6A50 TargetIndex initializer (?)
// gamemd 0x6E6A80 TargetIndex exit routine (?)
IndexClass<AbstractClass *> TargetIndex;
