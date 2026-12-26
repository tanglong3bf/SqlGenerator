/**
 * @file Param.h
 * @brief Definitions of the parameter value types used in SQL generation and
 * the boolean conversion helper.
 *
 * @author tanglong3bf
 * @date 2026-12-26
 * @version 0.7.1
 */
#pragma once

#include <cstdint>
#include <json/value.h>
#include <optional>
#include <string>
#include <unordered_map>

namespace tl::sql
{

/**
 * @brief The single value type of the template engine. Json::Value covers
 * null, boolean, integer, double, string, array and object, so every value
 * has exactly one representation.
 *
 * @date 2026-12-25
 * @since 0.7.0
 */
using ParamValue = Json::Value;

/**
 * @brief Parameters of a SQL statement, keyed by name.
 *
 * The value type is ParamValue since 0.7.0 (a variant before).
 *
 * @date 2026-12-25
 * @since 0.0.1
 */
using ParamList = std::unordered_map<std::string, ParamValue>;

/**
 * @brief The result of evaluating an expression.
 *
 * Three-state semantics: std::nullopt means the value (or the parameter it
 * reads) is missing; a JSON null inside means an explicit NULL was given;
 * otherwise it is the value itself.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
using ParamItem = std::optional<ParamValue>;

/**
 * @brief Converts a ParamItem to a boolean value.
 *
 * A value is false when it is missing (std::nullopt), JSON null, boolean
 * false, numeric zero, or an empty string/array/object. All other values are
 * true. The rules are identical regardless of the JSON type of the value.
 *
 * @param value The ParamItem to be converted.
 * @return bool The converted boolean value.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
bool toBool(const ParamItem &value);

}  // namespace tl::sql
