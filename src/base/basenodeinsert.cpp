// The base-node list's insert (wave 18b, lower range): the template body
// of runtime/vectorclass.h instantiated for the AI's base plan.
#include "base/baseclass.h"

#include "runtime/vectorclass.h"

// gamemd 0x50EB70 DynamicVectorClass<BaseNodeClass>::InsertAfter(BaseNodeClass const &, int) (?)
template bool DynamicVectorClass<BaseNodeClass>::InsertAfter(BaseNodeClass const &, int);
