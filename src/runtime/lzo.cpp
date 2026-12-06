#include "runtime/lzo.h"

#include "runtime/fixes.h"

#include <cstring>

namespace LZO {

namespace {

// The dictionary slot of a hash: times 0x9F5F (computed by shifts in the
// executable: ((dv << 8) - dv) * 5 << 5, less dv), over 32, the low 14
// bits.
unsigned Index(unsigned dv)
{
	return ((dv * 0x9F5Fu) >> 5) & 0x3FFFu;
}

// The hash of the three bytes at `p`.
unsigned First(unsigned char const * p)
{
	return ((((unsigned)p[2] << 5) ^ p[1]) << 5) ^ p[0];
}

// The hash of the three bytes at `p` from that of p - 1 (the executable's
// rolling step: the old byte and the hash shifted down, the new byte in at
// bit 10).
unsigned Next(unsigned dv, unsigned char const * p)
{
	return (dv >> 5) ^ ((unsigned)p[-1] >> 5) ^ ((unsigned)p[2] << 10);
}

// A run length beyond what the code byte holds: a zero byte for each 255
// (the executable stores (n - 1) / 255 zeros with rep stos and takes 255
// off as many times), then the rest.
unsigned char * Extend(unsigned char * op, unsigned length)
{
	if (length > 0xFF) {
		unsigned const zeros = (length - 1) / 0xFF;
		std::memset(op, 0, zeros);
		op += zeros;
		length -= zeros * 0xFF;
	}
	*op++ = static_cast<unsigned char>(length);
	return op;
}

} // namespace

// gamemd 0x55BB90 LZO::lzo1x_1_compress(unsigned char const *, unsigned int, unsigned char *, unsigned int *, void *) (?)
int lzo1x_1_compress(unsigned char const * in, unsigned int length, unsigned char * out, unsigned int * outLength,
	void * work)
{
	// A __fastcall: `in` in ECX, `length` in EDX, which the call to the
	// compressor proper passes on as they are.
	int result = 0;
	if (length == 0) {
		*outLength = 0;
	} else if (length <= 0xD) {
		unsigned char * op = out;
		*op++ = static_cast<unsigned char>(length + 0x11);
		do {
			*op++ = *in++;
		} while (--length != 0);
		*outLength = static_cast<unsigned int>(op - out);
	} else {
		result = lzo1x_1_do_compress(in, length, out, outLength, work); // 0x55BC00
		if (result != 0) {
			return result; // never: it answers 0
		}
	}
	// The end marker: an M4 match of offset 0.
	unsigned char * const end = out + *outLength;
	end[0] = 0x11;
	end[1] = 0;
	end[2] = 0;
	*outLength += 3;
	return result;
}

// gamemd 0x55BC00 LZO::lzo1x_1_do_compress(unsigned char const *, unsigned int, unsigned char *, unsigned int *, void *) (?)
int lzo1x_1_do_compress(unsigned char const * in, unsigned int length, unsigned char * out, unsigned int * outLength,
	void * work)
{
	unsigned char const ** const dict = static_cast<unsigned char const **>(work);
	unsigned char const * const inEnd = in + length;
	unsigned char const * const ipLimit = inEnd - 0xD;
	unsigned char * op = out;
	unsigned char const * ii = in; // the first byte not written yet

	// The first four positions go into the dictionary; the loop then
	// starts at the fifth with the fourth's hash (so its first look-up
	// finds the fourth position, one byte back).
	unsigned dv = First(in);
	dict[Index(dv)] = in;
	unsigned char const * ip = in + 1;
	dv = Next(dv, ip);
	dict[Index(dv)] = ip;
	++ip;
	dv = Next(dv, ip);
	dict[Index(dv)] = ip;
	++ip;
	dv = Next(dv, ip);
	dict[Index(dv)] = ip;
	++ip;

	for (;;) {
		unsigned const index = Index(dv);
		unsigned char const * mPos = dict[index];
		dict[index] = ip;
		int mOff = 0;
		bool match = false;
		if (mPos >= in) { // unsigned compare: a slot never written is null
			mOff = static_cast<int>(ip - mPos);
			match = mOff > 0 && mOff <= 0xBFFF && mPos[0] == ip[0] && mPos[1] == ip[1] && mPos[2] == ip[2];
		}
		if (match) {
			unsigned const literals = static_cast<unsigned>(ip - ii);
			unsigned char const * m = mPos + 3;
			bool code = true; // the literals still to be written
			if (mOff > 0x800) {
				if (literals == 3) {
					// Three literals ride in the low bits of the last
					// match's code byte; the fourth byte is not compared
					// first.
					op[-2] |= 3;
					*op++ = ii[0];
					*op++ = ii[1];
					*op++ = ii[2];
					ii += 3;
					code = false;
				} else if (*m != ip[3]) {
					match = false; // a far match must have four bytes
				}
			}
			if (match) {
				if (code && literals != 0) {
					if (literals <= 3) {
						op[-2] |= static_cast<unsigned char>(literals);
					} else if (literals <= 0x12) {
						*op++ = static_cast<unsigned char>(literals - 3);
					} else {
						*op++ = 0;
						op = Extend(op, literals - 0x12);
					}
					for (unsigned n = literals; n != 0; --n) {
						*op++ = *ii++;
					}
				}

				// The match's length: bytes 3 to 8 one by one, then on to
				// the end of the input.
				unsigned char const * p = ip + 3;
				bool longMatch = true;
				for (int i = 0; i < 6; ++i) {
					unsigned char const a = *p++;
					unsigned char const b = *m++;
					if (a != b) {
						longMatch = false;
						break;
					}
				}
				if (longMatch) {
					while (p < inEnd && *m == *p) {
						++m;
						++p;
					}
					unsigned mLen = static_cast<unsigned>(p - ii);
					if (mOff <= 0x4000) {
						--mOff;
						if (mLen <= 0x21) {
							*op++ = static_cast<unsigned char>((mLen - 2) | 0x20);
						} else {
							*op++ = 0x20;
							op = Extend(op, mLen - 0x21);
						}
					} else {
						mOff -= 0x4000;
						unsigned char const high = static_cast<unsigned char>((mOff >> 11) & 8);
						if (mLen <= 9) {
							*op++ = static_cast<unsigned char>(high | (mLen - 2) | 0x10);
						} else {
							*op++ = static_cast<unsigned char>(high | 0x10);
							op = Extend(op, mLen - 9);
						}
					}
					*op++ = static_cast<unsigned char>(mOff << 2);
					*op++ = static_cast<unsigned char>(mOff >> 6);
				} else {
					// The byte that differed ends the match.
					--p;
					unsigned const mLen = static_cast<unsigned>(p - ii);
					if (mOff <= 0x800) {
						--mOff;
						*op++ = static_cast<unsigned char>(((mOff & 7) << 2) | ((mLen + 7) << 5));
						*op++ = static_cast<unsigned char>(mOff >> 3);
					} else {
						if (mOff <= 0x4000) {
							--mOff;
							*op++ = static_cast<unsigned char>((mLen - 2) | 0x20);
						} else {
							mOff -= 0x4000;
							*op++ = static_cast<unsigned char>(((mOff >> 11) & 8) | (mLen - 2) | 0x10);
						}
						*op++ = static_cast<unsigned char>(mOff << 2);
						*op++ = static_cast<unsigned char>(mOff >> 6);
					}
				}
				ip = p;
				ii = ip;
				if (ip >= ipLimit) {
					break;
				}
				dv = First(ip);
				continue;
			}
		}
		// No match here: on to the next byte.
		++ip;
		if (ip >= ipLimit) {
			break;
		}
		dv = Next(dv, ip);
	}

	// The last literal run.
	int const left = static_cast<int>(inEnd - ii);
	if (left > 0) {
		unsigned const t = static_cast<unsigned>(left);
		if (op == out && t <= 0xEE) {
			*op++ = static_cast<unsigned char>(t + 0x11);
		} else if (t <= 3) {
			op[-2] |= static_cast<unsigned char>(t);
		} else if (t <= 0x12) {
			*op++ = static_cast<unsigned char>(t - 3);
		} else {
			*op++ = 0;
			op = Extend(op, t - 0x12);
		}
		for (unsigned n = t; n != 0; --n) {
			*op++ = *ii++;
		}
	}
	*outLength = static_cast<unsigned int>(op - out);
	return 0;
}

// gamemd 0x55C0E0 LZO::lzo1x_decompress(unsigned char const *, unsigned int, unsigned char *, unsigned int *, void *) (?)
int lzo1x_decompress(unsigned char const * in, unsigned int length, unsigned char * out, unsigned int * outLength,
	void * work)
{
	(void)work;
	unsigned char const * ip = in;
	unsigned char const * const ipEnd = in + length;
	unsigned char * op = out;
	// FIX LzoDamagedStream: the executable trusts the stream: it reads
	// and writes as the codes say, past its `length` bytes, past the room
	// and before `out` for a damaged one (undefined). This stops there and
	// answers -1, `*outLength` as given being the room (the executable
	// never reads it).
	constexpr bool Guarded = Fixes::Enabled;
	unsigned char * const opEnd = Guarded ? out + *outLength : nullptr;
	*outLength = 0;

	// The guards: input left to read, and room for output.
	bool damaged = false;
	auto readable = [&](unsigned long count) {
		if (Guarded && static_cast<unsigned long>(ipEnd - ip) < count) {
			damaged = true;
		}
		return !damaged;
	};
	auto writable = [&](unsigned long count) {
		if (Guarded && static_cast<unsigned long>(opEnd - op) < count) {
			damaged = true;
		}
		return !damaged;
	};
	auto stop = [&]() {
		*outLength = static_cast<unsigned int>(op - out);
		return -1;
	};
	// A run length past the code byte: `base` plus 255 for each zero byte
	// and the byte after them.
	auto runLength = [&](unsigned base) {
		unsigned t = base;
		while (readable(1) && *ip == 0) {
			t += 0xFF;
			++ip;
		}
		if (readable(1)) {
			t += *ip++;
		}
		return t;
	};
	// `count` bytes copied from `from` (a match: it may overlap the
	// output; byte by byte as the executable does).
	auto copyMatch = [&](unsigned char const * from, unsigned long count) {
		if ((Guarded && from < out) || !writable(count)) {
			damaged = true;
			return false;
		}
		while (count-- != 0) {
			*op++ = *from++;
		}
		return true;
	};

	if (!readable(1)) {
		return stop();
	}
	unsigned t;
	enum class Next { Top, AfterRun, Match, MatchDone } next;
	if (*ip > 0x11) {
		// The stream opens with a literal run of *ip - 17 bytes.
		t = *ip++ - 0x11u;
		if (!readable(t) || !writable(t)) {
			return stop();
		}
		std::memcpy(op, ip, t);
		op += t;
		ip += t;
		next = Next::AfterRun;
	} else {
		next = Next::Top;
	}

	for (;;) {
		if (next == Next::Top) {
			if (!readable(1)) {
				return stop();
			}
			t = *ip++;
			if (t >= 0x10) {
				next = Next::Match;
				continue;
			}
			// A literal run: 3 more than the code (15 more, and the
			// extension, for 0).
			if (t == 0) {
				t = runLength(0xF);
			}
			if (!readable(t + 3) || !writable(t + 3)) {
				return stop();
			}
			std::memcpy(op, ip, t + 3);
			op += t + 3;
			ip += t + 3;
			next = Next::AfterRun;
			continue;
		}
		if (next == Next::AfterRun) {
			if (!readable(1)) {
				return stop();
			}
			t = *ip++;
			if (t >= 0x10) {
				next = Next::Match;
				continue;
			}
			// Right after a literal run a short code is a 3-byte match
			// 0x801 or more back.
			if (!readable(1)) {
				return stop();
			}
			unsigned long const back = 0x801 + (t >> 2) + (static_cast<unsigned long>(*ip++) << 2);
			if (Guarded && static_cast<unsigned long>(op - out) < back || !copyMatch(op - back, 3)) {
				return stop();
			}
			next = Next::MatchDone;
			continue;
		}
		if (next == Next::Match) {
			unsigned char const * from;
			unsigned long count;
			if (t >= 0x40) {
				// M2: 3 to 8 bytes, at most 0x800 back.
				if (!readable(1)) {
					return stop();
				}
				unsigned long const back = 1 + ((t >> 2) & 7) + (static_cast<unsigned long>(*ip++) << 3);
				if (Guarded && static_cast<unsigned long>(op - out) < back) {
					return stop();
				}
				from = op - back;
				count = (t >> 5) - 1 + 2;
			} else if (t >= 0x20) {
				// M3: at most 0x4000 back.
				t &= 0x1F;
				if (t == 0) {
					t = runLength(0x1F);
				}
				if (!readable(2)) {
					return stop();
				}
				unsigned long const back = 1 + (ip[0] >> 2) + (static_cast<unsigned long>(ip[1]) << 6);
				ip += 2;
				if (Guarded && static_cast<unsigned long>(op - out) < back) {
					return stop();
				}
				from = op - back;
				count = t + 2;
			} else if (t >= 0x10) {
				// M4: 0x4000 to 0xBFFF back; offset 0 is the end.
				unsigned long back = static_cast<unsigned long>(t & 8) << 11;
				t &= 7;
				if (t == 0) {
					t = runLength(7);
				}
				if (!readable(2)) {
					return stop();
				}
				back += (ip[0] >> 2) + (static_cast<unsigned long>(ip[1]) << 6);
				ip += 2;
				if (back == 0) {
					// The end marker: done, 0 when every byte was read.
					*outLength = static_cast<unsigned int>(op - out);
					return ip != ipEnd ? -1 : 0;
				}
				back += 0x4000;
				if (Guarded && static_cast<unsigned long>(op - out) < back) {
					return stop();
				}
				from = op - back;
				count = t + 2;
			} else {
				// M1: 2 bytes, at most 0x400 back (after a match's
				// trailing literals).
				if (!readable(1)) {
					return stop();
				}
				unsigned long const back = 1 + (t >> 2) + (static_cast<unsigned long>(*ip++) << 2);
				if (Guarded && static_cast<unsigned long>(op - out) < back) {
					return stop();
				}
				from = op - back;
				count = 2;
			}
			if (!copyMatch(from, count)) {
				return stop();
			}
			next = Next::MatchDone;
			continue;
		}
		// After a match: up to 3 literals in the low bits of the code
		// two bytes back, then the next code (whose short form is an M1
		// match here).
		t = ip[-2] & 3u;
		if (t == 0) {
			next = Next::Top;
			continue;
		}
		if (!readable(t) || !writable(t)) {
			return stop();
		}
		std::memcpy(op, ip, t);
		op += t;
		ip += t;
		if (!readable(1)) {
			return stop();
		}
		t = *ip++;
		next = Next::Match; // codes below 0x10 are M1 here
	}
}

} // namespace LZO
