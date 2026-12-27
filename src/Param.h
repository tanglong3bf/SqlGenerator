/**
 * @file Param.h
 * @brief Definitions of the parameter value types used in SQL generation and
 * the boolean conversion helper.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 */
#pragma once

#include <json/value.h>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
#include <cstdint>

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
 * @enum Dialect
 * @brief SQL dialect that decides the placeholder style of #{} expressions.
 *
 * @date 2026-12-26
 * @since 0.8.0
 */
enum class Dialect
{
    Mysql,  ///< '?' positional placeholders
    Pgsql   ///< '$1', '$2', ... numbered placeholders
};

/**
 * @brief A value bindable to a #{} placeholder. Database drivers bind
 * scalars only, so the type is fixed at compile time; JSON objects and
 * arrays can never appear here. The int widths are kept apart because
 * PostgreSQL binary binding requires the value width to match the column
 * type; an #{} type annotation (e.g. #{id:int}) selects the width.
 *
 * @date 2026-12-27
 * @since 0.8.0
 */
using SqlValue = std::variant<std::nullptr_t,
                              bool,
                              int16_t,
                              int32_t,
                              int64_t,
                              double,
                              std::string>;

/**
 * @struct RenderContext
 * @brief Per-render state threaded through AST evaluation.
 *
 * It collects the values bound by #{} expressions in output order.
 *
 * @date 2026-12-27
 * @since 0.8.0
 */
struct RenderContext
{
    Dialect dialect = Dialect::Pgsql;  ///< Placeholder style.
    std::vector<SqlValue> values;      ///< Bound values, in output order.
};

/**
 * @struct PreparedSql
 * @brief A SQL statement and the values bound to its #{} placeholders.
 *
 * For templates without #{} expressions, values is empty and sql is the
 * final statement. Otherwise pass sql to the driver and bind each value in
 * values to its placeholder in order; the variant holds only driver-native
 * scalar types, so e.g. drogon needs std::get per value, or its streaming
 * SqlBinder with RawParameter to bind a runtime-sized values list.
 *
 * @date 2026-12-27
 * @since 0.8.0
 */
struct PreparedSql
{
    std::string sql;               ///< SQL text containing the placeholders.
    std::vector<SqlValue> values;  ///< Values bound to the placeholders.
};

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
