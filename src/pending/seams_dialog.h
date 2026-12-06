#pragma once

// Not game functions: the forwarding seams of the dialog pass (wave 14a;
// AGENTS.md, runtime/pending.h). A callee of the dialog, shell and movie
// code that belongs to another agent's class and was not converted yet was
// reached through a free function here, Seam::Class_Method(args...), whose
// whole body was Pending::Call<R>(0xADDRESS, args...). The call aborted
// unless a test had installed a handler of that exact signature. When the
// owner converted the function, the callers called it and the forwarder
// went.
//
// No forwarder is open here: every callee is converted (the ledger lists no
// pending seams).

// No forwarder is open: GScreenClass::UpdatePrimarySurface (0x4F4780),
// the last one, was converted in wave 14b (DisplayClass, display/
// displaybuttons.cpp) and Load_Title_Picture calls it.
