#include "ipx/connmanclass.h"

// gamemd 0x543100 ConnManClass::~ConnManClass() (deleting)
// The table pointer 0x7EC1D4 is all it sets (the derived class has the
// placeholder); the free with flag 1 is the delete expression's.
ConnManClass::~ConnManClass() = default;
