#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstring>    // for strlen
#include <cwchar>     // for wcslen
#include <stdexcept>  // for std::invalid_argument
#include <type_traits>
#include <utility>
#include <vector>

#include "HLogFormat.hpp"

namespace hlog {

constexpr inline bool isTerminal(char c) {
  return c == 'd' || c == 'i' || c == 'u' || c == 'o' || c == 'x' || c == 'X' || c == 'f' || c == 'F' || c == 'e' ||
         c == 'E' || c == 'g' || c == 'G' || c == 'a' || c == 'A' || c == 'c' || c == 'p' || c == '%' || c == 's' ||
         c == 'n';
}

constexpr inline bool isFlag(char c) { return c == '-' || c == '+' || c == ' ' || c == '#' || c == '0'; }

constexpr inline bool isLength(char c) { return c == 'h' || c == 'l' || c == 'j' || c == 'z' || c == 't' || c == 'L'; }

constexpr inline bool isDigit(char c) { return (c >= '0' && c <= '9'); }

template <int N>
constexpr inline ParamType getParamInfo(const char (&fmt)[N], int paramNum = 0) {
  int pos = 0;
  while (pos < N - 1) {
    // The code below searches for something that looks like a printf
    // specifier (i.e. something that follows the format of
    // %<flags><width>.<precision><length><terminal>). We only care
    // about precision and type, so everything else is ignored.
    if (fmt[pos] != '%') {
      ++pos;
      continue;
    } else {
      // Note: gcc++ 5,6,7,8 seems to hang whenever one uses the construct
      // "if (...) {... continue; }" without an else in constexpr
      // functions. Hence, we have the code here wrapped in an else {...}
      // I reported this bug to the developers here
      // https://gcc.gnu.org/bugzilla/show_bug.cgi?id=86767
      ++pos;

      // Two %'s in a row => Comment
      if (fmt[pos] == '%') {
        ++pos;
        continue;
      } else {
        // Consume flags
        while (hlog::isFlag(fmt[pos])) ++pos;

        // Consume width
        if (fmt[pos] == '*') {
          if (paramNum == 0) return ParamType::DYNAMIC_WIDTH;

          --paramNum;
          ++pos;
        } else {
          while (hlog::isDigit(fmt[pos])) ++pos;
        }

        // Consume precision
        bool hasDynamicPrecision = false;
        int precision = -1;
        if (fmt[pos] == '.') {
          ++pos;  // consume '.'

          if (fmt[pos] == '*') {
            if (paramNum == 0) return ParamType::DYNAMIC_PRECISION;

            hasDynamicPrecision = true;
            --paramNum;
            ++pos;
          } else {
            precision = 0;
            while (hlog::isDigit(fmt[pos])) {
              precision = 10 * precision + (fmt[pos] - '0');
              ++pos;
            }
          }
        }

        // consume length
        while (isLength(fmt[pos])) ++pos;

        // Consume terminal
        if (!hlog::isTerminal(fmt[pos])) {
          throw std::invalid_argument("Unrecognized format specifier after %");
        }

        // Fail on %n specifiers (i.e. store position to address) since
        // we cannot know the position without formatting.
        if (fmt[pos] == 'n') {
          throw std::invalid_argument("%n specifiers are not support in NanoLog!");
        }

        if (paramNum != 0) {
          --paramNum;
          ++pos;
          continue;
        } else {
          if (fmt[pos] != 's') return ParamType::NON_STRING;

          if (hasDynamicPrecision) return ParamType::STRING_WITH_DYNAMIC_PRECISION;

          if (precision == -1)
            return ParamType::STRING_WITH_NO_PRECISION;
          else
            return ParamType(precision);
        }
      }
    }
  }

  return ParamType::INVALID;
}

template <int N, std::size_t... Indices>
constexpr std::array<ParamType, sizeof...(Indices)> analyzeFormatStringHelper(const char (&fmt)[N],
                                                                              std::index_sequence<Indices...>) {
  return {{getParamInfo(fmt, Indices)...}};
}

template <int NParams, size_t N>
constexpr std::array<ParamType, NParams> analyzeFormatString(const char (&fmt)[N]) {
  return analyzeFormatStringHelper(fmt, std::make_index_sequence<NParams>{});
}

template <int N>
constexpr inline int countFmtParams(const char (&fmt)[N]) {
  int count = 0;
  while (getParamInfo(fmt, count) != ParamType::INVALID) ++count;
  return count;
}

template <size_t N>
constexpr int getNumExtraParamSlotsNeeded(const char (&fmt)[N]) {
  int numNibbles = 0;
  for (int i = 0; i < countFmtParams(fmt); ++i) {
    ParamType t = getParamInfo(fmt, i);
    if (t == NON_STRING || t == DYNAMIC_PRECISION || t == DYNAMIC_WIDTH) ++numNibbles;
  }

  return numNibbles;
}

/**
 * Special templated function that takes in an argument T and attempts to
 * convert it to a uint64_t. If the type T is incompatible, than a value
 * of 0 is returned.
 *
 * This function is primarily to hack around
 *
 * \tparam T
 *      Type of the input parameter (automatically deduced)
 *
 * \param t
 *      Parameter to try to convert to a uint64_t
 *
 * \return
 *      t as a uint64_t if it's convertible, otherwise a 0.
 */
template <typename T>
inline typename std::enable_if<std::is_convertible<T, uint64_t>::value && !std::is_floating_point<T>::value,
                               uint64_t>::type
as_uint64_t(T t) {
  return t;
}

template <typename T>
inline typename std::enable_if<!std::is_convertible<T, uint64_t>::value || std::is_floating_point<T>::value,
                               uint64_t>::type
as_uint64_t(T t) {
  return 0;
}

/**
 * For a single non-string, non-void pointer argument, return the number
 * of bytes needed to represent the full-width type without compression.
 *
 * \tparam T
 *      Actual type of the argument (automatically deduced)
 *
 * \param fmtType
 *      Type of the argument according to the original printf-like format
 *      string (needed to disambiguate 'const char*' types from being
 *      '%p' or '%s' and for precision info)
 * \param[in/out] previousPrecision
 *      Store the last 'precision' format specifier type encountered
 *      (as dictated by the fmtType)
 * \param stringSize
 *      Byte length of the current argument, if it is a string, else, undefined
 * \param arg
 *      Argument to compute the size for
 *
 * \return
 *      Size of the full-width argument without compression
 */
template <typename T>
inline typename std::enable_if<!std::is_same<T, const wchar_t*>::value && !std::is_same<T, const char*>::value &&
                                   !std::is_same<T, wchar_t*>::value && !std::is_same<T, char*>::value &&
                                   !std::is_same<T, const void*>::value && !std::is_same<T, void*>::value,
                               size_t>::type
getArgSize(const ParamType fmtType, uint64_t& previousPrecision, size_t& stringSize, T arg) {
  if (fmtType == ParamType::DYNAMIC_PRECISION) previousPrecision = as_uint64_t(arg);

  return sizeof(T);
}

/**
 * "void *" specialization for getArgSize. (See documentation above).
 */
inline size_t getArgSize(const ParamType, uint64_t& previousPrecision, size_t& stringSize, const void*) {
  return sizeof(void*);
}

/**
 * String specialization for getArgSize. Returns the number of bytes needed
 * to represent a string (with consideration for any 'precision' specifiers
 * in the original format string and) without a NULL terminator and with a
 * uint32_t length.
 *
 * \param fmtType
 *      Type of the argument according to the original printf-like format
 *      string (needed to disambiguate 'const char*' types from being
 *      '%p' or '%s' and for precision info)
 * \param previousPrecision
 *      Store the last 'precision' format specifier type encountered
 *      (as dictated by the fmtType)
 * \param stringBytes
 *      Byte length of the current argument, if it is a string, else, undefined
 * \param str
 *      String to compute the length for
 * \return
 *      Length of the string str with a uint32_t length and no NULL terminator
 */
inline size_t getArgSize(const ParamType fmtType, uint64_t& previousPrecision, size_t& stringBytes, const char* str) {
  if (fmtType <= ParamType::NON_STRING) return sizeof(void*);

  stringBytes = strlen(str);
  uint32_t fmtLength = static_cast<uint32_t>(fmtType);

  // Strings with static length specifiers (ex %.10s), have non-negative
  // ParamTypes equal to the static length. Thus, we use that value to
  // truncate the string as necessary.
  if (fmtType >= ParamType::STRING && stringBytes > fmtLength) stringBytes = fmtLength;

  // If the string had a dynamic precision specified (i.e. %.*s), use
  // the previous parameter as the precision and truncate as necessary.
  else if (fmtType == ParamType::STRING_WITH_DYNAMIC_PRECISION && stringBytes > previousPrecision)
    stringBytes = previousPrecision;

  return stringBytes + sizeof(uint32_t);
}

/**
 * Wide-character string specialization of the above.
 */
inline size_t getArgSize(const ParamType fmtType, uint64_t& previousPrecision, size_t& stringBytes,
                         const wchar_t* wstr) {
  if (fmtType <= ParamType::NON_STRING) return sizeof(void*);

  stringBytes = wcslen(wstr);
  uint32_t fmtLength = static_cast<uint32_t>(fmtType);

  // Strings with static length specifiers (ex %.10s), have non-negative
  // ParamTypes equal to the static length. Thus, we use that value to
  // truncate the string as necessary.
  if (fmtType >= ParamType::STRING && stringBytes > fmtLength) stringBytes = fmtLength;

  // If the string had a dynamic precision specified (i.e. %.*s), use
  // the previous parameter as the precision and truncate as necessary.
  else if (fmtType == ParamType::STRING_WITH_DYNAMIC_PRECISION && stringBytes > previousPrecision)
    stringBytes = previousPrecision;

  stringBytes *= sizeof(wchar_t);
  return stringBytes + sizeof(uint32_t);
}

/**
 * Given a variable number of printf arguments and type information deduced
 * from the original format string, compute the amount of space needed to
 * store all the arguments without compression.
 *
 * For the most part, all non-string arguments will be calculated as full
 * width and the all string arguments will have a 32-bit length descriptor
 * and no NULL terminator.
 *
 * \tparam argNum
 *      Internal counter for which n-th argument we're processing, aka
 *      the recursion depth.
 * \tparam N
 *      Length of argFmtTypes array (automatically deduced)
 * \tparam M
 *      Length of the stringSizes array (automatically deduced)
 * \tparam T1
 *      Type of the head of the arguments (automatically deduced)
 * \tparam Ts
 *      Types of the tail of the argument pack (automatically deduced)
 *
 * \param argFmtTypes
 *      Types of the arguments according to the original printf-like format
 *      string.
 * \param previousPrecision
 *      Internal parameter that stores the last dynamic 'precision' format
 *      argument encountered (as dictated by argFmtTypes).
 * \param[out] stringSizes
 *      Stores the lengths of string arguments without a NULL terminator
 *      and with a 32-bit length descriptor
 * \param head
 *      First of the argument pack
 * \param rest
 *      Rest of the argument pack
 * \return
 *      Total number of bytes needed to represent all arguments with no
 *      compression in the NanoLog system.
 */
template <int argNum = 0, unsigned long N, int M, typename T1, typename... Ts>
inline size_t getArgSizes(const std::array<ParamType, N>& argFmtTypes, uint64_t& previousPrecision,
                          size_t (&stringSizes)[M], T1 head, Ts... rest) {
  return getArgSize(argFmtTypes[argNum], previousPrecision, stringSizes[argNum], head) +
         getArgSizes<argNum + 1>(argFmtTypes, previousPrecision, stringSizes, rest...);
}

/**
 * Specialization for getArgSizes when there are no arguments, i.e. it is
 * the end of the recursion. (See above for documentation)
 */
template <int argNum = 0, unsigned long N, int M>
inline size_t getArgSizes(const std::array<ParamType, N>&, uint64_t&, size_t (&)[M]) {
  return 0;
}

}  // namespace hlog