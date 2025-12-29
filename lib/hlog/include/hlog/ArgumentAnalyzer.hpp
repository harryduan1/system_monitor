#pragma once

#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

#include "HLogFormat.hpp"

namespace hlog {

namespace detail {

// 将 sizeof 结果转换为 ArgumentByteSize
constexpr ArgumentByteSize sizeToByteSize(size_t size) {
  if (size == 1) return BYTE_SIZE_1;
  if (size == 2) return BYTE_SIZE_2;
  if (size == 4) return BYTE_SIZE_4;
  if (size == 8) return BYTE_SIZE_8;
  // 对于其他大小，返回最接近的
  return size <= 1 ? BYTE_SIZE_1 : (size <= 2 ? BYTE_SIZE_2 : (size <= 4 ? BYTE_SIZE_4 : BYTE_SIZE_8));
}

// 判断是否为字符串类型
template <typename T>
struct is_string_type : std::false_type {};

template <>
struct is_string_type<const char*> : std::true_type {};

template <>
struct is_string_type<char*> : std::true_type {};

template <>
struct is_string_type<const wchar_t*> : std::true_type {};

template <>
struct is_string_type<wchar_t*> : std::true_type {};

// 判断是否为指针类型（非字符串）
template <typename T>
struct is_pointer_type {
  static constexpr bool value = std::is_pointer_v<T> && !is_string_type<T>::value;
};

// 分析单个参数的类型和大小（基于类型，不需要实际参数值）
template <typename T>
constexpr ArgumentInfo analyzeSingleArgType() {
  using DecayedType = std::decay_t<T>;
  ArgumentInfo info;
  info.size = sizeToByteSize(sizeof(DecayedType));

  // 判断类型
  if constexpr (is_string_type<DecayedType>::value) {
    info.type = ARGUMENT_TYPE_STRING;
    // 对于字符串，实际大小需要运行时计算，这里返回指针大小
    info.size = sizeToByteSize(sizeof(const char*));
  } else if constexpr (is_pointer_type<DecayedType>::value) {
    info.type = ARGUMENT_TYPE_POINTER;
  } else if constexpr (std::is_same_v<DecayedType, std::nullptr_t>) {
    info.type = ARGUMENT_TYPE_POINTER;
  } else if constexpr (std::is_same_v<DecayedType, bool>) {
    info.type = ARGUMENT_TYPE_SIGN_INT;
  } else if constexpr (std::is_floating_point_v<DecayedType>) {
    info.type = ARGUMENT_TYPE_FLOAT;
  } else if constexpr (std::is_integral_v<DecayedType>) {
    if constexpr (std::is_unsigned_v<DecayedType>) {
      info.type = ARGUMENT_TYPE_UNSIGN_INT;
    } else {
      info.type = ARGUMENT_TYPE_SIGN_INT;
    }
  } else {
    // 默认当作指针处理
    info.type = ARGUMENT_TYPE_POINTER;
  }

  return info;
}

// 分析单个参数的类型和大小（接受参数值，用于运行时）
template <typename T>
constexpr ArgumentInfo analyzeSingleArg(T&& arg) {
  return analyzeSingleArgType<T>();
}

// 使用辅助结构来展开参数包
template <typename... Args>
struct ArgInfoCollector {
  static constexpr std::array<ArgumentInfo, sizeof...(Args)> collect(Args&&... args) {
    return {analyzeSingleArgType<Args>()...};
  }
};

}  // namespace detail

/**
 * @brief 分析 printf 风格函数的参数（除格式字符串外），返回每个参数的类型和大小
 *
 * @tparam Args 参数类型包
 * @param args 可变参数
 * @return std::array<ParamInfo, sizeof...(Args)> 包含每个参数信息的数组
 *
 * @example
 *   int x = 42;
 *   double y = 3.14;
 *   const char* str = "hello";
 *   auto infos = analyzeLogArgs(x, y, str);
 *   // infos[0]: {BYTE_SIZE_4, ARGUMENT_TYPE_SIGN_INT}
 *   // infos[1]: {BYTE_SIZE_8, ARGUMENT_TYPE_FLOAT}
 *   // infos[2]: {BYTE_SIZE_8, ARGUMENT_TYPE_STRING}
 */
template <typename... Args>
constexpr std::array<ArgumentInfo, sizeof...(Args)> analyzeLogArgs(Args&&... args) {
  return detail::ArgInfoCollector<Args...>::collect(std::forward<Args>(args)...);
}

/**
 * @brief 分析 printf 风格函数的参数（除格式字符串外），返回每个参数的类型和大小（vector 版本）
 *
 * @tparam Args 参数类型包
 * @param args 可变参数
 * @return std::vector<ParamInfo> 包含每个参数信息的向量
 *
 * @note 这个版本在运行时计算，适用于需要动态大小的场景
 */
template <typename... Args>
std::vector<ArgumentInfo> analyzeLogArgsVector(Args&&... args) {
  std::vector<ArgumentInfo> result;
  result.reserve(sizeof...(Args));

  // 使用折叠表达式收集参数信息
  (result.push_back(detail::analyzeSingleArg(std::forward<Args>(args))), ...);

  return result;
}

}  // namespace hlog