#include "target/targetindex.h"

// The registry itself; the IndexClass constructor (0x52B080) leaves it
// empty, as the executable's zeroed storage does.
IndexClass<AbstractClass *> TargetIndex;
