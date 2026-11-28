#pragma once

// Not a game function: the COM support's error raise, _com_issue_error
// (0x7DC720, ledger/library.tsv: "throw _com_error"). The executable's
// interface holders call it with an HRESULT (E_POINTER 0x80004003 for an
// empty holder, most often); it throws a C++ _com_error that no game code
// catches, so the game ends there (WinMain's exception filter writes the
// crash dump). Code that raises it keeps the call on the executable's path;
// a guard that carries on instead is a FIX (runtime/fixes.h).
//
// Modelling: the exception is ComError carrying the HRESULT; no IErrorInfo
// (the executable passes none either).

namespace ComSupport {

struct ComError
{
	long Result;
};

// E_POINTER, what an empty holder's operator-> raises.
inline constexpr long PointerError = static_cast<long>(0x80004003u);

// Throws ComError{result}.
[[noreturn]] void Issue_Error(long result);

} // namespace ComSupport
