/**
 * @file Param.h
 * @brief Definitions of the parameter value types used in SQL generation and
 * the boolean conversion helper.
 *
 * @author tanglong3bf
 * @date 2026-12-24
 * @version 0.6.6
 */
#pragma once

#include <cstdint>
#include <json/value.h>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>

namespace tl::sql
{

using ParamList =
    std::unordered_map<std::string,
                       std::variant<int32_t, std::string, Json::Value>>;
using ParamItem =
    std::optional<std::variant<int32_t, std::string, Json::Value>>;

/**
 * @brief Converts a ParamItem to a boolean value.
 *
 * This function takes a ParamItem and converts it to a boolean value.
 * An empty value, 0, or an empty string are considered false.
 * All other cases are considered true.
 *
 * @param value The ParamItem to be converted.
 * @return bool The converted boolean value.
 *
 * @date 2026-08-08
 * @since 0.5.2
 */
bool toBool(const ParamItem &value);

}  // namespace tl::sql
