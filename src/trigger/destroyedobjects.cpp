#include "trigger/destroyedobjects.h"

// Empty at start, as the executable's zeroed storage; the vector grows by
// its increment of 10 on the first Destroy.
DynamicVectorClass<AbstractClass *> DestroyedObjects;
