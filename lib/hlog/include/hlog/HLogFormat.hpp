#pragma once

#include <cstdint>

namespace hlog {

enum ParamType : int8_t {
  // Indicates that there is a problem with the parameter
  INVALID = -6,

  // Indicates a dynamic width (i.e. the '*' in  %*.d)
  DYNAMIC_WIDTH = -5,

  // Indicates dynamic precision (i.e. the '*' in %.*d)
  DYNAMIC_PRECISION = -4,

  // Indicates that the parameter is not a string type (i.e. %d, %lf)
  NON_STRING = -3,

  // Indicates the parameter is a string and has a dynamic precision
  // (i.e. '%.*s' )
  STRING_WITH_DYNAMIC_PRECISION = -2,

  // Indicates a string with no precision specified (i.e. '%s' )
  STRING_WITH_NO_PRECISION = -1,

  // All non-negative values indicate a string with a precision equal to its
  // enum value casted as an int32_t
  STRING = 0,

  BUFFER = 1
};

enum ArgumentByteSize : uint8_t { BYTE_SIZE_1 = 1, BYTE_SIZE_2 = 2, BYTE_SIZE_4 = 4, BYTE_SIZE_8 = 8 };

enum ArgumentType : uint8_t {
  ARGUMENT_TYPE_UNSIGN_INT = 0,
  ARGUMENT_TYPE_SIGN_INT = 1,
  ARGUMENT_TYPE_FLOAT = 2,
  ARGUMENT_TYPE_STRING = 3,
  ARGUMENT_TYPE_POINTER = 4,
};

#pragma pack(push, 1)
struct ArgumentInfo {
  uint8_t size : 4;
  uint8_t type : 4;

  constexpr ArgumentInfo() : size(0), type(0) {}
  constexpr ArgumentInfo(uint8_t s, uint8_t t) : size(s), type(t) {}
};
#pragma pack(pop)

}  // namespace hlog