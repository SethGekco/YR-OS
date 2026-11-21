#pragma once

// Not game functions: the lower range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

namespace Seam {

// (?) The active mouse kept up (0x7B84D0, WWMouseClass's; a free
// function: unless the flag at 0xB7816C is set, WWMouseClass::ActiveMouse,
// when there is one, is updated by 0x7BA090). Handler signature void().
// Audio::Service (0x406F70) calls it last.
void WWMouseClass_UpdateActive();

} // namespace Seam
