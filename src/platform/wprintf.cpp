#include "platform/wprintf.h"

#include "runtime/fpu.h"

#include <cstdio>
#include <cstring>
#include <string>

int Platform_Vswprintf(WideChar * out, std::size_t capacity, WideChar const * format, std::va_list args)
{
	if (out == nullptr || capacity == 0) {
		return 0;
	}
	std::size_t used = 0;
	auto const put = [&](WideChar c) {
		if (used + 1 < capacity) {
			out[used++] = c;
		}
	};
	auto const pad = [&](int count) {
		for (; count > 0; --count) {
			put(u' ');
		}
	};

	for (WideChar const * p = format; *p != 0; ++p) {
		if (*p != u'%') {
			put(*p);
			continue;
		}
		++p;
		if (*p == u'%') {
			put(u'%');
			continue;
		}
		// Flags, width, precision and size, gathered as a narrow spec for
		// the host's formatter.
		std::string spec = "%";
		bool leftAlign = false;
		for (; *p == u'-' || *p == u'+' || *p == u' ' || *p == u'#' || *p == u'0'; ++p) {
			leftAlign = leftAlign || *p == u'-';
			spec += static_cast<char>(*p);
		}
		int width = -1;
		if (*p == u'*') {
			width = va_arg(args, int);
			if (width < 0) {
				leftAlign = true;
				width = -width;
			}
			++p;
		} else if (*p >= u'0' && *p <= u'9') {
			width = 0;
			for (; *p >= u'0' && *p <= u'9'; ++p) {
				width = width * 10 + (*p - u'0');
			}
		}
		int precision = -1;
		if (*p == u'.') {
			++p;
			precision = 0;
			if (*p == u'*') {
				precision = va_arg(args, int);
				++p;
			} else {
				for (; *p >= u'0' && *p <= u'9'; ++p) {
					precision = precision * 10 + (*p - u'0');
				}
			}
		}
		enum class Size { None, Short, Long, LongLong } size = Size::None;
		if (*p == u'h') {
			size = Size::Short;
			++p;
		} else if (*p == u'l') {
			size = Size::Long;
			++p;
			if (*p == u'l') {
				size = Size::LongLong;
				++p;
			}
		} else if (*p == u'I' && p[1] == u'6' && p[2] == u'4') {
			size = Size::LongLong;
			p += 3;
		}
		WideChar const conversion = *p;
		if (conversion == 0) {
			break;
		}

		auto const emit_text = [&](std::u16string const & text) {
			int const length = static_cast<int>(text.size());
			if (!leftAlign) {
				pad(width - length);
			}
			for (WideChar c : text) {
				put(c);
			}
			if (leftAlign) {
				pad(width - length);
			}
		};

		switch (conversion) {
		case u's':
		case u'S': {
			bool const narrow = size == Size::Short || (conversion == u'S' && size != Size::Long);
			std::u16string text;
			if (narrow) {
				char const * s = va_arg(args, char const *);
				if (s == nullptr) {
					s = "(null)";
				}
				for (; *s != '\0' && (precision < 0 || static_cast<int>(text.size()) < precision); ++s) {
					text += static_cast<WideChar>(static_cast<unsigned char>(*s));
				}
			} else {
				WideChar const * s = va_arg(args, WideChar const *);
				if (s == nullptr) {
					s = u"(null)";
				}
				for (; *s != 0 && (precision < 0 || static_cast<int>(text.size()) < precision); ++s) {
					text += *s;
				}
			}
			emit_text(text);
			break;
		}
		case u'c':
		case u'C': {
			int const c = va_arg(args, int);
			bool const narrow = size == Size::Short || (conversion == u'C' && size != Size::Long);
			emit_text(std::u16string(1, narrow ? static_cast<WideChar>(static_cast<unsigned char>(c)) : static_cast<WideChar>(c)));
			break;
		}
		case u'd':
		case u'i':
		case u'u':
		case u'x':
		case u'X':
		case u'o': {
			if (width >= 0) {
				spec += std::to_string(width);
			}
			if (precision >= 0) {
				spec += "." + std::to_string(precision);
			}
			char buffer[96];
			if (size == Size::LongLong) {
				spec += "ll";
				spec += static_cast<char>(conversion);
				std::snprintf(buffer, sizeof(buffer), spec.c_str(), va_arg(args, long long));
			} else {
				// The game's long is 32 bits, like its int.
				if (size == Size::Short) {
					spec += "h";
				}
				spec += static_cast<char>(conversion);
				std::snprintf(buffer, sizeof(buffer), spec.c_str(), va_arg(args, int));
			}
			for (char const * s = buffer; *s != '\0'; ++s) {
				put(static_cast<WideChar>(static_cast<unsigned char>(*s)));
			}
			break;
		}
		case u'p': {
			char buffer[32];
			std::snprintf(buffer, sizeof(buffer), "%p", va_arg(args, void *));
			for (char const * s = buffer; *s != '\0'; ++s) {
				put(static_cast<WideChar>(static_cast<unsigned char>(*s)));
			}
			break;
		}
		case u'e':
		case u'E':
		case u'f':
		case u'g':
		case u'G': {
			if (width >= 0) {
				spec += std::to_string(width);
			}
			if (precision >= 0) {
				spec += "." + std::to_string(precision);
			}
			spec += static_cast<char>(conversion);
			char buffer[128];
			double const value = va_arg(args, double);
			{
				FPU::Nearest const nearest; // the C runtime's float to text
				std::snprintf(buffer, sizeof(buffer), spec.c_str(), value);
			}
			for (char const * s = buffer; *s != '\0'; ++s) {
				put(static_cast<WideChar>(static_cast<unsigned char>(*s)));
			}
			break;
		}
		default:
			// An unknown conversion is copied as it stands.
			put(conversion);
			break;
		}
	}
	out[used] = 0;
	return static_cast<int>(used);
}
