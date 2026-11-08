#include "runtime/vectorclass.h"

// The templates above are header-only; these instantiations put the
// converted members into the library so they compile with it.
template class VectorClass<void *>;
template class DynamicVectorClass<void *>;
