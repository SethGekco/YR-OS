#pragma once

// Platform shim, not a conversion: two more input method (IMM32) calls of
// the owner-drawn dialogs' text input (wave 26, w26b13), beside
// platform/ime.h. There is no input method on the host: each call goes to
// the handler a test installs; without one it answers 0 and writes
// nothing.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// ImmGetCandidateListA (the import thunk 0x7C8A2E): the candidate list
// `index` of `context` (an HIMC) copied into `list` (a CANDIDATELIST, at
// most `size` bytes; with a size of 0 nothing is copied); answers the
// bytes the list needs (copied), 0 when there is none.
unsigned Ime_Get_Candidate_List(void * context, unsigned index, void * list, unsigned size);
extern unsigned (*ImeCandidateListHandler)(void * context, unsigned index, void * list, unsigned size);

// ImmSetOpenStatus (the import thunk 0x7C8A3A): the input method of
// `context` opened or closed; nonzero on success.
int Ime_Set_Open_Status(void * context, int open);
extern int (*ImeOpenStatusHandler)(void * context, int open);

} // namespace Platform
