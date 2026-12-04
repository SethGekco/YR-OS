#include "trigger/destroyedobjects.h"

// Empty at start, as the executable's zeroed storage; the vector grows by
// its increment of 10 on the first Destroy.
// gamemd 0x725850 DestroyedObjects initializer (?)
// gamemd 0x725890 DestroyedObjects exit routine (?)
DynamicVectorClass<AbstractClass *> DestroyedObjects;
