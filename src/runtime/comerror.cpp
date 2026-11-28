// The COM support's error raise (runtime/comerror.h), a runtime callee
// replaced per ledger/library.tsv (0x7DC720 is not a game function).

#include "runtime/comerror.h"

void ComSupport::Issue_Error(long result)
{
	throw ComError{result};
}
