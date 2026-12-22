///////////////////////////////////////////////////////////////////////////////
// \author (c) Marco Paland (info@paland.com)
//             2014-2018, PALANDesign Hannover, Germany
//
// \license The MIT License (MIT)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
//
// \brief Tiny printf, sprintf and snprintf implementation, optimized for speed on
//        embedded systems with a very limited resources.
//        Use this instead of bloated standard/newlib printf.
//        These routines are thread safe and reentrant!
//
///////////////////////////////////////////////////////////////////////////////

#pragma once

#include <cstdarg>
#include <cstddef>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <module/vargs.h>

namespace utils {
// Whose formatting to follow: the C standard's, or the quirks of the Vita's sceClib functions
enum class FormatStyle {
  standard,
  clib,
};

// ntoa conversion buffer size, this must be big enough to hold
// one converted numeric number including padded zeros (dynamically created on stack)
// 32 byte is a good default
#define PRINTF_NTOA_BUFFER_SIZE    32U

// define this to support floating point (%f, %e and %g)
#define PRINTF_SUPPORT_FLOAT

// define this to support long long types (%llu or %p)
#define PRINTF_SUPPORT_LONG_LONG

// define this to support the ptrdiff_t type (%t)
// ptrdiff_t is normally defined in <stddef.h> as long or long long type
#define PRINTF_SUPPORT_PTRDIFF_T


///////////////////////////////////////////////////////////////////////////////

// internal flag definitions
#define FLAGS_ZEROPAD   (1U <<  0U)
#define FLAGS_LEFT      (1U <<  1U)
#define FLAGS_PLUS      (1U <<  2U)
#define FLAGS_SPACE     (1U <<  3U)
#define FLAGS_HASH      (1U <<  4U)
#define FLAGS_UPPERCASE (1U <<  5U)
#define FLAGS_CHAR      (1U <<  6U)
#define FLAGS_SHORT     (1U <<  7U)
#define FLAGS_LONG_LONG (1U <<  9U)
#define FLAGS_PRECISION (1U << 10U)
#define FLAGS_WIDTH     (1U << 11U)


// output function type
typedef void (*out_fct_type)(char character, void* buffer, size_t idx, size_t maxlen);


// wrapper (used as buffer) for output function type
typedef struct {
  void  (*fct)(char character, void* arg);
  void* arg;
} out_fct_wrap_type;


// internal buffer output
static inline void _out_buffer(char character, void* buffer, size_t idx, size_t maxlen)
{
  if (idx < maxlen) {
    ((char*)buffer)[idx] = character;
  }
}


// internal null output
static inline void _out_null(char character, void* buffer, size_t idx, size_t maxlen)
{
  (void)character; (void)buffer; (void)idx; (void)maxlen;
}


// internal output function wrapper
static inline void _out_fct(char character, void* buffer, size_t idx, size_t maxlen)
{
  (void)idx; (void)maxlen;
  // buffer is the output fct pointer
  ((out_fct_wrap_type*)buffer)->fct(character, ((out_fct_wrap_type*)buffer)->arg);
}


// internal strlen
// \return The length of the string (excluding the terminating 0)
static inline unsigned int _strlen(const char* str)
{
  const char* s;
  for (s = str; *s; ++s);
  return (unsigned int)(s - str);
}


// internal test if char is a digit (0-9)
// \return true if char is a digit
static inline bool _is_digit(char ch)
{
  return (ch >= '0') && (ch <= '9');
}


// internal ASCII string to unsigned int conversion
static inline unsigned int _atoi(const char** str)
{
  unsigned int i = 0U;
  while (_is_digit(**str)) {
    i = i * 10U + (unsigned int)(*((*str)++) - '0');
  }
  return i;
}


// internal itoa format
static inline size_t _ntoa_format(out_fct_type out, char* buffer, size_t idx, size_t maxlen, char* buf, size_t len, bool negative, unsigned int base, unsigned int prec, unsigned int width, unsigned int flags)
{
  const size_t start_idx = idx;

  // Zero has no hexadecimal or octal prefix, even with the alternate form.
  if ((base == 16U || base == 8U) && (len == 0U || (len == 1U && buf[0] == '0'))) {
    flags &= ~FLAGS_HASH;
  }

  // pad leading zeros
  while (!(flags & FLAGS_LEFT) && (len < prec) && (len < PRINTF_NTOA_BUFFER_SIZE)) {
    buf[len++] = '0';
  }
  while (!(flags & FLAGS_LEFT) && (flags & FLAGS_ZEROPAD) && (len < width) && (len < PRINTF_NTOA_BUFFER_SIZE)) {
    buf[len++] = '0';
  }

  // handle hash
  if (flags & FLAGS_HASH) {
    if (((len == prec) || (len == width)) && (len > 0U)) {
      len--;
      if ((base == 16U) && (len > 0U)) {
        len--;
      }
    }
    if ((base == 16U) && !(flags & FLAGS_UPPERCASE) && (len < PRINTF_NTOA_BUFFER_SIZE)) {
      buf[len++] = 'x';
    }
    if ((base == 16U) &&  (flags & FLAGS_UPPERCASE) && (len < PRINTF_NTOA_BUFFER_SIZE)) {
      buf[len++] = 'X';
    }
    if (len < PRINTF_NTOA_BUFFER_SIZE) {
      buf[len++] = '0';
    }
  }

  // handle sign
  if ((len == width) && (negative || (flags & FLAGS_PLUS) || (flags & FLAGS_SPACE))) {
    len--;
  }
  if (len < PRINTF_NTOA_BUFFER_SIZE) {
    if (negative) {
      buf[len++] = '-';
    }
    else if (flags & FLAGS_PLUS) {
      buf[len++] = '+';  // ignore the space if the '+' exists
    }
    else if (flags & FLAGS_SPACE) {
      buf[len++] = ' ';
    }
  }

  // pad spaces up to given width
  if (!(flags & FLAGS_LEFT) && !(flags & FLAGS_ZEROPAD)) {
    for (size_t i = len; i < width; i++) {
      out(' ', buffer, idx++, maxlen);
    }
  }

  // reverse string
  for (size_t i = 0U; i < len; i++) {
    out(buf[len - i - 1U], buffer, idx++, maxlen);
  }

  // append pad spaces up to given width
  if (flags & FLAGS_LEFT) {
    while (idx - start_idx < width) {
      out(' ', buffer, idx++, maxlen);
    }
  }

  return idx;
}


// internal itoa for 'long' type
static inline size_t _ntoa_long(out_fct_type out, char* buffer, size_t idx, size_t maxlen, unsigned long value, bool negative, unsigned long base, unsigned int prec, unsigned int width, unsigned int flags)
{
  char buf[PRINTF_NTOA_BUFFER_SIZE];
  size_t len = 0U;

  // write if precision != 0 and value is != 0
  if (!(flags & FLAGS_PRECISION) || value) {
    do {
      const char digit = (char)(value % base);
      buf[len++] = digit < 10 ? '0' + digit : (flags & FLAGS_UPPERCASE ? 'A' : 'a') + digit - 10;
      value /= base;
    } while (value && (len < PRINTF_NTOA_BUFFER_SIZE));
  }

  return _ntoa_format(out, buffer, idx, maxlen, buf, len, negative, (unsigned int)base, prec, width, flags);
}


// internal itoa for 'long long' type
#if defined(PRINTF_SUPPORT_LONG_LONG)
static inline size_t _ntoa_long_long(out_fct_type out, char* buffer, size_t idx, size_t maxlen, unsigned long long value, bool negative, unsigned long long base, unsigned int prec, unsigned int width, unsigned int flags)
{
  char buf[PRINTF_NTOA_BUFFER_SIZE];
  size_t len = 0U;

  // write if precision != 0 and value is != 0
  if (!(flags & FLAGS_PRECISION) || value) {
    do {
      const char digit = (char)(value % base);
      buf[len++] = digit < 10 ? '0' + digit : (flags & FLAGS_UPPERCASE ? 'A' : 'a') + digit - 10;
      value /= base;
    } while (value && (len < PRINTF_NTOA_BUFFER_SIZE));
  }

  return _ntoa_format(out, buffer, idx, maxlen, buf, len, negative, (unsigned int)base, prec, width, flags);
}
#endif  // PRINTF_SUPPORT_LONG_LONG


#if defined(PRINTF_SUPPORT_FLOAT)
// Floating point the way the Vita's sceClib formats it. Its digits come from a decimal exponent that it
// estimates from the binary exponent and corrects when the value reaches the next power of ten,
// except when that power is a positive multiple of 4. So a value from 10^4 up to 2^14, from 10^8 up
// to 2^27 and so on gets an exponent one too small, and the value over that power, its leading 1,
// is lost: 12345.678 gives 2345.678. It keeps 24 significant digits, as three chunks of 8, and zeros
// after them.
static constexpr int VITA_FLOAT_DIGITS = 24;

// The double nearest 10^n
static inline double _pow10(int n)
{
  char text[8];
  std::snprintf(text, sizeof(text), "1e%d", n);
  return std::strtod(text, nullptr);
}

// Gives the 24 digits of value, which is above 0, with the point after the first, and the exponent
// of the first
static inline int _vita_digits(double value, char digits[VITA_FLOAT_DIGITS])
{
  uint64_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  const int binary_exponent = static_cast<int>((bits >> 52) & 0x7FF) - 1023;
  int exponent = static_cast<int>(std::floor(binary_exponent * 0.30102999566398119521));
  if (value >= _pow10(exponent + 1) && !(exponent + 1 > 0 && (exponent + 1) % 4 == 0)) {
    exponent++;
  }

  // The first chunk holds the units digit and 7 more. With the exponent one too small it holds 9
  // digits, of which the lowest 8 stay, and its leading zeros then move to the end.
  double scaled = value / _pow10(exponent) * 1e7;
  uint64_t chunk = static_cast<uint64_t>(scaled);
  const bool overflow = chunk >= 100000000U;
  double rest = scaled - static_cast<double>(chunk);
  chunk %= 100000000U;
  for (int i = 0; i < VITA_FLOAT_DIGITS; i += 8) {
    if (i > 0) {
      scaled = rest * 1e8;
      chunk = static_cast<uint64_t>(scaled);
      rest = scaled - static_cast<double>(chunk);
    }
    for (int j = 7; j >= 0; j--) {
      digits[i + j] = static_cast<char>('0' + chunk % 10U);
      chunk /= 10U;
    }
  }
  int zeros = 0;
  while (overflow && zeros < 7 && digits[zeros] == '0') {
    zeros++;
  }
  std::memmove(digits, digits + zeros, VITA_FLOAT_DIGITS - zeros);
  std::memset(digits + VITA_FLOAT_DIGITS - zeros, '0', zeros);
  return exponent - zeros;
}

// Rounds the digits half up to count of them, which leaves a 1 in front on a carry, and gives
// whether it carried
static inline bool _round_digits(std::string &digits, int count)
{
  if (count < 0) {
    digits.clear();
    return false;
  }
  if (static_cast<size_t>(count) >= digits.size()) {
    digits.append(count - digits.size(), '0');
    return false;
  }
  const bool up = digits[count] >= '5';
  digits.resize(count);
  if (!up) {
    return false;
  }
  for (int i = count - 1; i >= 0; i--) {
    if (digits[i] != '9') {
      digits[i]++;
      return false;
    }
    digits[i] = '0';
  }
  digits.insert(digits.begin(), '1');
  return true;
}

// The digits and the exponent of the first of a value that isn't negative
static inline void _float_digits(double value, std::string &digits, int &exponent)
{
  char buf[VITA_FLOAT_DIGITS];
  if (value == 0.0) {
    std::memset(buf, '0', sizeof(buf));
    exponent = 0;
  }
  else {
    exponent = _vita_digits(value, buf);
  }
  digits.assign(buf, sizeof(buf));
}

// The fixed notation of value with prec digits after the point, without the point when prec is 0,
// and the exponent of its first digit after rounding
static inline std::string _fixed(double value, unsigned int prec, bool hash, int *first = nullptr)
{
  std::string digits;
  int exponent;
  _float_digits(value, digits, exponent);
  const int count = exponent + 1 + static_cast<int>(prec);
  if (count > 0) {
    exponent += _round_digits(digits, count);
  }
  else if (count == 0 && digits[0] >= '5') {
    digits = "1";
    exponent++;
  }
  else {
    digits.clear();
    exponent = -static_cast<int>(prec) - 1;
  }
  if (first) {
    *first = exponent;
  }
  std::string whole, fraction;
  if (exponent >= 0) {
    whole = digits.substr(0, exponent + 1);
    fraction = digits.substr(std::min(digits.size(), static_cast<size_t>(exponent + 1)));
  }
  else {
    whole = "0";
    fraction = std::string(-exponent - 1, '0') + digits;
  }
  fraction.resize(prec, '0');
  return (prec || hash) ? whole + '.' + fraction : whole;
}

// The exponential notation of value with prec digits after the point
static inline std::string _exponential(double value, unsigned int prec, bool hash, bool upper, bool strip)
{
  std::string digits;
  int exponent;
  _float_digits(value, digits, exponent);
  if (_round_digits(digits, static_cast<int>(prec) + 1)) {
    exponent++;
    digits.pop_back();
  }
  std::string fraction = digits.substr(1);
  if (strip) {
    fraction.erase(fraction.find_last_not_of('0') + 1);
  }
  std::string text(1, digits[0]);
  if (!fraction.empty() || hash) {
    text += '.' + fraction;
  }
  text += upper ? 'E' : 'e';
  text += exponent < 0 ? '-' : '+';
  const unsigned int magnitude = static_cast<unsigned int>(exponent < 0 ? -exponent : exponent);
  if (magnitude < 10U) {
    text += '0';
  }
  text += std::to_string(magnitude);
  return text;
}

// The %g notation: exponential below 10^-4 and from 10^prec on, fixed otherwise, without its
// trailing zeros unless the # flag is set. The fixed notation keeps the zeros up to the place of its
// first digit, which a Vita can make 0.
static inline std::string _general(double value, unsigned int prec, bool hash)
{
  if (prec == 0U) {
    prec = 1U;
  }
  std::string digits;
  int exponent;
  _float_digits(value, digits, exponent);
  if (value != 0.0) {
    exponent += _round_digits(digits, static_cast<int>(prec));
  }
  if (exponent < -4 || exponent >= static_cast<int>(prec)) {
    return _exponential(value, prec - 1U, hash, false, !hash);
  }
  int first;
  std::string text = _fixed(value, prec - 1U - exponent, hash, &first);
  if (hash || text.find('.') == std::string::npos) {
    return text;
  }
  const size_t point = text.find('.');
  size_t end = text.find_last_not_of('0') + 1;
  if (value != 0.0 && first < 0) {
    end = std::max(end, point + 1 + static_cast<size_t>(-first));
  }
  if (end == point + 1) {
    end = point;
  }
  return text.substr(0, end);
}

// Writes a floating point conversion of value the way sceClib does: f, e, E or g
static inline size_t _clib_ftoa(out_fct_type out, char* buffer, size_t idx, size_t maxlen, double value, unsigned int prec, unsigned int width, unsigned int flags, char conversion)
{
  if (!(flags & FLAGS_PRECISION)) {
    prec = 6U;
  }
  const bool negative = std::signbit(value);
  if (negative) {
    value = -value;
  }
  const bool hash = (flags & FLAGS_HASH) != 0U;
  std::string text;
  bool finite = true;
  if (std::isnan(value)) {
    text = "nan";
    finite = false;
  }
  else if (std::isinf(value)) {
    text = "inf";
    finite = false;
  }
  else if (conversion == 'e' || conversion == 'E') {
    text = _exponential(value, prec, hash, conversion == 'E', false);
  }
  else if (conversion == 'g') {
    text = _general(value, prec, hash);
  }
  else {
    text = _fixed(value, prec, hash);
  }

  std::string sign;
  if (negative) {
    sign = "-";
  }
  else if (flags & FLAGS_PLUS) {
    sign = "+";
  }
  else if (flags & FLAGS_SPACE) {
    sign = " ";
  }
  const size_t length = sign.size() + text.size();
  const size_t pad = width > length ? width - length : 0U;
  const bool zeros = finite && (flags & FLAGS_ZEROPAD) && !(flags & FLAGS_LEFT);
  if (!(flags & FLAGS_LEFT) && !zeros) {
    for (size_t i = 0U; i < pad; i++) {
      out(' ', buffer, idx++, maxlen);
    }
  }
  for (const char c : sign) {
    out(c, buffer, idx++, maxlen);
  }
  if (zeros) {
    for (size_t i = 0U; i < pad; i++) {
      out('0', buffer, idx++, maxlen);
    }
  }
  for (const char c : text) {
    out(c, buffer, idx++, maxlen);
  }
  if (flags & FLAGS_LEFT) {
    for (size_t i = 0U; i < pad; i++) {
      out(' ', buffer, idx++, maxlen);
    }
  }
  return idx;
}

// Writes text with the sign or prefix in front of it and padding up to width: zeros between the
// two with the 0 flag, spaces otherwise
static inline size_t _out_padded(out_fct_type out, char* buffer, size_t idx, size_t maxlen, const std::string &prefix, const std::string &text, unsigned int width, unsigned int flags, bool zeros)
{
  const size_t length = prefix.size() + text.size();
  const size_t pad = width > length ? width - length : 0U;
  zeros = zeros && (flags & FLAGS_ZEROPAD) && !(flags & FLAGS_LEFT);
  if (!(flags & FLAGS_LEFT) && !zeros) {
    for (size_t i = 0U; i < pad; i++) {
      out(' ', buffer, idx++, maxlen);
    }
  }
  for (const char c : prefix) {
    out(c, buffer, idx++, maxlen);
  }
  if (zeros) {
    for (size_t i = 0U; i < pad; i++) {
      out('0', buffer, idx++, maxlen);
    }
  }
  for (const char c : text) {
    out(c, buffer, idx++, maxlen);
  }
  if (flags & FLAGS_LEFT) {
    for (size_t i = 0U; i < pad; i++) {
      out(' ', buffer, idx++, maxlen);
    }
  }
  return idx;
}

// Writes the %a or %A of value the way sceClib does: the hex digits of the fraction without their
// trailing zeros, or as many as the precision cut off, and the binary exponent. A denormal has a
// leading 0 and the exponent -1022, and the # flag adds nothing.
static inline size_t _clib_atoa(out_fct_type out, char* buffer, size_t idx, size_t maxlen, double value, unsigned int prec, unsigned int width, unsigned int flags, bool upper)
{
  uint64_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  std::string prefix = (bits >> 63) ? "-" : (flags & FLAGS_PLUS) ? "+" : (flags & FLAGS_SPACE) ? " " : "";
  if (std::isnan(value) || std::isinf(value)) {
    const char *text = std::isnan(value) ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
    return _out_padded(out, buffer, idx, maxlen, prefix, text, width, flags, false);
  }
  const int biased = static_cast<int>((bits >> 52) & 0x7FF);
  const uint64_t mantissa = bits & ((UINT64_C(1) << 52) - 1U);
  const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  std::string fraction;
  for (int shift = 48; shift >= 0; shift -= 4) {
    fraction += digits[(mantissa >> shift) & 0xFU];
  }
  if (flags & FLAGS_PRECISION) {
    fraction.resize(prec, '0');
  }
  else {
    fraction.erase(fraction.find_last_not_of('0') + 1);
  }
  const int exponent = biased == 0 ? (mantissa ? -1022 : 0) : biased - 1023;
  std::string text(1, biased == 0 ? '0' : '1');
  if (!fraction.empty()) {
    text += '.' + fraction;
  }
  text += upper ? 'P' : 'p';
  text += exponent < 0 ? '-' : '+';
  text += std::to_string(exponent < 0 ? -exponent : exponent);
  prefix += upper ? "0X" : "0x";
  return _out_padded(out, buffer, idx, maxlen, prefix, text, width, flags, true);
}

// Writes the %p of a guest pointer the way sceClib does: 0x and its lowercase hex digits, at least
// as many as the precision, and zeros after the 0x with the 0 flag
static inline size_t _clib_ptoa(out_fct_type out, char* buffer, size_t idx, size_t maxlen, uint32_t value, unsigned int prec, unsigned int width, unsigned int flags)
{
  std::string text;
  do {
    text.insert(text.begin(), "0123456789abcdef"[value & 0xFU]);
    value >>= 4U;
  } while (value);
  if ((flags & FLAGS_PRECISION) && text.size() < prec) {
    text.insert(0, prec - text.size(), '0');
  }
  return _out_padded(out, buffer, idx, maxlen, "0x", text, width, flags, !(flags & FLAGS_PRECISION));
}

// Writes a floating point conversion of value: f, F, e, E, g or G, which the host's own snprintf
// formats
static inline size_t _ftoa(out_fct_type out, char* buffer, size_t idx, size_t maxlen, double value, unsigned int prec, unsigned int width, unsigned int flags, char conversion)
{
  std::string spec = "%";
  if (flags & FLAGS_LEFT) {
    spec += '-';
  }
  if (flags & FLAGS_PLUS) {
    spec += '+';
  }
  if (flags & FLAGS_SPACE) {
    spec += ' ';
  }
  if (flags & FLAGS_HASH) {
    spec += '#';
  }
  if (flags & FLAGS_ZEROPAD) {
    spec += '0';
  }
  if (width) {
    spec += std::to_string(width);
  }
  if (flags & FLAGS_PRECISION) {
    spec += '.' + std::to_string(prec);
  }
  spec += conversion;
  const int length = std::snprintf(nullptr, 0, spec.c_str(), value);
  if (length <= 0) {
    return idx;
  }
  std::string text(static_cast<size_t>(length), '\0');
  std::snprintf(text.data(), text.size() + 1U, spec.c_str(), value);
  for (const char c : text) {
    out(c, buffer, idx++, maxlen);
  }
  return idx;
}
#endif  // PRINTF_SUPPORT_FLOAT


// internal vsnprintf
static inline int _vsnprintf(out_fct_type out, char* buffer, const size_t maxlen, const char* format, CPUState &cpu, MemState &mem, module::vargs &va, FormatStyle style = FormatStyle::standard, size_t* written = nullptr)
{
  unsigned int flags, width, precision, n;
  size_t idx = 0U;
  // The characters written that the count leaves out
  size_t uncounted = 0U;

  if (!buffer) {
    // use null output function
    out = _out_null;
  }

  while (*format)
  {
    // format specifier?  %[flags][width][.precision][length]
    if (*format != '%') {
      // no
      out(*format, buffer, idx++, maxlen);
      format++;
      continue;
    }
    else {
      // yes, evaluate it
      format++;
    }

    // evaluate flags
    flags = 0U;
    do {
      switch (*format) {
        case '0': flags |= FLAGS_ZEROPAD; format++; n = 1U; break;
        case '-': flags |= FLAGS_LEFT;    format++; n = 1U; break;
        case '+': flags |= FLAGS_PLUS;    format++; n = 1U; break;
        case ' ': flags |= FLAGS_SPACE;   format++; n = 1U; break;
        case '#': flags |= FLAGS_HASH;    format++; n = 1U; break;
        default :                                   n = 0U; break;
      }
    } while (n);

    // evaluate width field
    width = 0U;
    if (_is_digit(*format)) {
      width = _atoi(&format);
    }
    else if (*format == '*') {
      const int w = va.next<int>(cpu, mem);
      if (w < 0) {
        flags |= FLAGS_LEFT;    // reverse padding
        width = (unsigned int)-w;
      }
      else {
        width = (unsigned int)w;
      }
      format++;
    }

    // evaluate precision field
    precision = 0U;
    if (*format == '.') {
      flags |= FLAGS_PRECISION;
      format++;
      if (_is_digit(*format)) {
        precision = _atoi(&format);
      }
      else if (*format == '*') {
        // A negative precision is taken as if it were left out
        const int prec = va.next<int>(cpu, mem);
        if (prec >= 0) {
          precision = (unsigned int)prec;
        }
        else {
          flags &= ~FLAGS_PRECISION;
        }
        format++;
      }
    }

    // Vita uses 32-bit long, size_t and ptrdiff_t even on a 64-bit host.
    // Only ll and j consume a 64-bit integer from the guest argument list.
    switch (*format) {
      case 'l' :
        format++;
        if (*format == 'l') {
          flags |= FLAGS_LONG_LONG;
          format++;
        }
        break;
      case 'h' :
        flags |= FLAGS_SHORT;
        format++;
        if (*format == 'h') {
          flags |= FLAGS_CHAR;
          format++;
        }
        break;
#if defined(PRINTF_SUPPORT_PTRDIFF_T)
      case 't' :
        format++;
        break;
#endif
      case 'j' :
        flags |= FLAGS_LONG_LONG;
        format++;
        break;
      case 'z' :
        format++;
        break;
      // A long double is a double on the Vita
      case 'L' :
        format++;
        break;
      default :
        break;
    }

    // An incomplete conversion at the end contributes no characters.
    if (!*format) {
      break;
    }

    // evaluate specifier
    switch (*format) {
      case 'd' :
      case 'i' :
      case 'u' :
      case 'x' :
      case 'X' :
      case 'o' : {
        // set the base
        unsigned int base;
        if (*format == 'x' || *format == 'X') {
          base = 16U;
        }
        else if (*format == 'o') {
          base =  8U;
        }
        else {
          base = 10U;
          flags &= ~FLAGS_HASH;   // no hash for dec format
        }
        // uppercase
        if (*format == 'X') {
          flags |= FLAGS_UPPERCASE;
        }

        // no plus or space flag for u, x, X, o
        if ((*format != 'i') && (*format != 'd')) {
          flags &= ~(FLAGS_PLUS | FLAGS_SPACE);
        }

        // convert the integer
        if ((*format == 'i') || (*format == 'd')) {
          // signed
          if (flags & FLAGS_LONG_LONG) {
#if defined(PRINTF_SUPPORT_LONG_LONG)
            const long long value = va.next<long long>(cpu, mem);
            idx = _ntoa_long_long(out, buffer, idx, maxlen, value < 0 ? 0ULL - (unsigned long long)value : (unsigned long long)value, value < 0, base, precision, width, flags);
#endif
          }
          else {
            const int value = (flags & FLAGS_CHAR) ? (char)va.next<int>(cpu, mem) : (flags & FLAGS_SHORT) ? (short int)va.next<int>(cpu, mem): va.next<int>(cpu, mem);
            idx = _ntoa_long(out, buffer, idx, maxlen, value < 0 ? 0U - (unsigned int)value : (unsigned int)value, value < 0, base, precision, width, flags);
          }
        }
        else {
          // unsigned
          if (flags & FLAGS_LONG_LONG) {
#if defined(PRINTF_SUPPORT_LONG_LONG)
            idx = _ntoa_long_long(out, buffer, idx, maxlen, va.next<unsigned long long>(cpu, mem), false, base, precision, width, flags);
#endif
          }
          else {
            const unsigned int value = (flags & FLAGS_CHAR) ? (unsigned char)va.next<unsigned int>(cpu, mem) : (flags & FLAGS_SHORT) ?
                (unsigned short int)va.next<unsigned int>(cpu, mem) : va.next<unsigned int>(cpu, mem);
            idx = _ntoa_long(out, buffer, idx, maxlen, value, false, base, precision, width, flags);
          }
        }
        format++;
        break;
      }
#if defined(PRINTF_SUPPORT_FLOAT)
      case 'a' :
      case 'A' :
        if (style == FormatStyle::clib) {
          idx = _clib_atoa(out, buffer, idx, maxlen, va.next<double>(cpu, mem), precision, width, flags, *format == 'A');
        }
        else {
          idx = _ftoa(out, buffer, idx, maxlen, va.next<double>(cpu, mem), precision, width, flags, *format);
        }
        format++;
        break;
      case 'f' :
      case 'F' :
      case 'e' :
      case 'E' :
      case 'g' :
      case 'G' :
        // sceClib has no %G, which prints its letter
        if (style == FormatStyle::clib && *format == 'G') {
          out(*format, buffer, idx++, maxlen);
        }
        else if (style == FormatStyle::clib) {
          idx = _clib_ftoa(out, buffer, idx, maxlen, va.next<double>(cpu, mem), precision, width, flags, *format == 'F' ? 'f' : *format);
        }
        else {
          idx = _ftoa(out, buffer, idx, maxlen, va.next<double>(cpu, mem), precision, width, flags, *format);
        }
        format++;
        break;
#endif  // PRINTF_SUPPORT_FLOAT
      case 'c' : {
        unsigned int l = 1U;
        // pre padding, which sceClib makes zeros with the 0 flag
        const char pad = (style == FormatStyle::clib && (flags & FLAGS_ZEROPAD)) ? '0' : ' ';
        if (!(flags & FLAGS_LEFT)) {
          while (l++ < width) {
            out(pad, buffer, idx++, maxlen);
          }
        }
        // char output
        out((char)va.next<int>(cpu, mem), buffer, idx++, maxlen);
        // post padding
        if (flags & FLAGS_LEFT) {
          while (l++ < width) {
            out(' ', buffer, idx++, maxlen);
          }
        }
        format++;
        break;
      }

      case 's' : {
        const char *p = va.next<Ptr<char>>(cpu, mem).get(mem);
        if (p == nullptr && style == FormatStyle::clib) {
          // sceClib writes (null) whole for a NULL string, whatever the precision, and leaves it
          // out of the count it returns
          for (const char *c = "(null)"; *c; c++) {
            out(*c, buffer, idx++, maxlen);
            uncounted++;
          }
          format++;
          break;
        }
        p = p != nullptr ? p : "(null)";
        unsigned int l = _strlen(p);
        // pre padding, which sceClib makes zeros with the 0 flag
        if (flags & FLAGS_PRECISION) {
          l = (l < precision ? l : precision);
        }
        const char pad = (style == FormatStyle::clib && (flags & FLAGS_ZEROPAD)) ? '0' : ' ';
        if (!(flags & FLAGS_LEFT)) {
          while (l++ < width) {
            out(pad, buffer, idx++, maxlen);
          }
        }
        // string output
        while ((*p != 0) && (!(flags & FLAGS_PRECISION) || precision--)) {
          out(*(p++), buffer, idx++, maxlen);
        }
        // post padding
        if (flags & FLAGS_LEFT) {
          while (l++ < width) {
            out(' ', buffer, idx++, maxlen);
          }
        }
        format++;
        break;
      }

      case 'p' : {
        if (style == FormatStyle::clib) {
          idx = _clib_ptoa(out, buffer, idx, maxlen, va.next<Ptr<void>>(cpu, mem).address(), precision, width, flags);
          format++;
          break;
        }
        width = sizeof(void*) * 2U;
        flags |= FLAGS_ZEROPAD | FLAGS_UPPERCASE;
#if defined(PRINTF_SUPPORT_LONG_LONG)
        const bool is_ll = sizeof(uintptr_t) == sizeof(long long);
        if (is_ll) {
          idx = _ntoa_long_long(out, buffer, idx, maxlen, (uintptr_t)va.next<Ptr<void>>(cpu, mem).address(), false, 16U, precision, width, flags);
        }
        else {
#endif
          idx = _ntoa_long(out, buffer, idx, maxlen, (unsigned long)((uintptr_t)va.next<Ptr<void>>(cpu, mem).address()), false, 16U, precision, width, flags);
#if defined(PRINTF_SUPPORT_LONG_LONG)
        }
#endif
        format++;
        break;
      }

      case '%' :
        // sceClib pads a %% to its width, with zeros with the 0 flag
        if (style == FormatStyle::clib) {
          idx = _out_padded(out, buffer, idx, maxlen, "", "%", width, flags, true);
        }
        else {
          out('%', buffer, idx++, maxlen);
        }
        format++;
        break;

      default :
        out(*format, buffer, idx++, maxlen);
        format++;
        break;
    }
  }

  // termination
  out((char)0, buffer, idx < maxlen ? idx : maxlen - 1U, maxlen);

  if (written) {
    *written = idx;
  }
  // return written chars without terminating \0
  return (int)(idx - uncounted);
}

///////////////////////////////////////////////////////

/**
 * Tiny sprintf implementation
 * Due to security reasons (buffer overflow) YOU SHOULD CONSIDER USING (V)SNPRINTF INSTEAD!
 * \param buffer A pointer to the buffer where to store the formatted string. MUST be big enough to store the output!
 * \param format A string that specifies the format of the output
 * \return The number of characters that are WRITTEN into the buffer, not counting the terminating null character
 */
inline int sprintf(char* buffer, const char* format, CPUState &cpu, MemState &mem, module::vargs &args)
{
  const int ret = _vsnprintf(_out_buffer, buffer, (size_t)-1, format, cpu, mem, args);
  return ret;
}

/**
 * Tiny snprintf/vsnprintf implementation
 * \param buffer A pointer to the buffer where to store the formatted string
 * \param count The maximum number of characters to store in the buffer, including a terminating null character
 * \param format A string that specifies the format of the output
 * \param style Whose formatting to follow, FormatStyle::clib for the Vita's sceClib functions
 * \param written If not null, gets the number of characters formatted, which can be more than the
 *        count returned in the sceClib style
 * \return The number of characters that are WRITTEN into the buffer, not counting the terminating null character
 *         If the formatted string is truncated the buffer size (count) is returned
 */
inline int snprintf(char* buffer, size_t count, const char* format, CPUState &cpu, MemState &mem, module::vargs &args, FormatStyle style = FormatStyle::standard, size_t* written = nullptr)
{
  const int ret = _vsnprintf(_out_buffer, buffer, count, format, cpu, mem, args, style, written);
  return ret;
}
}
