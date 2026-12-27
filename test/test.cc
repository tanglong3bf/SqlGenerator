/**
 * @file test.cc
 * @brief Assertion-based regression suite for the SqlGenerator plugin.
 *
 * Positive cases run against ./config.json; error cases use inline configs so
 * that every startup-validation path gets its own SqlGenerator instance.
 * Exits non-zero when any check fails.
 */
#include <json/json.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <variant>

#include "../src/SqlGenerator.h"

using namespace ::std;
using namespace ::tl::sql;

static int passed = 0;
static int failed = 0;

static void report(bool ok, const string &label, const string &detail = "")
{
    cout << (ok ? "  PASS  " : "  FAIL  ") << label;
    if (!ok && !detail.empty())
    {
        cout << "\n        got: " << detail;
    }
    cout << "\n";
    ++(ok ? passed : failed);
}

static Json::Value parseJson(const string &text)
{
    Json::CharReaderBuilder builder;
    Json::Value value;
    string errs;
    istringstream iss(text);
    if (!Json::parseFromStream(builder, iss, &value, &errs))
    {
        throw runtime_error("bad inline test config: " + errs);
    }
    return value;
}

static void expectSql(const SqlGenerator &gen,
                      const string &label,
                      const string &name,
                      const ParamList &params,
                      const string &expected)
{
    try
    {
        const auto prepared = gen.getSql(name, params);
        report(prepared.sql == expected && prepared.values.empty(),
               label,
               prepared.sql == expected ? "unexpected bound values"
                                        : prepared.sql);
    }
    catch (const exception &e)
    {
        report(false, label, string("threw: ") + e.what());
    }
}

// Expects getSql to produce the given placeholder SQL and values.
static void expectPrepared(const SqlGenerator &gen,
                           const string &label,
                           const string &name,
                           const ParamList &params,
                           const string &expectedSql,
                           const vector<SqlValue> &expectedValues)
{
    try
    {
        const auto prepared = gen.getSql(name, params);
        const bool ok = prepared.sql == expectedSql &&
                        prepared.values == expectedValues;
        string detail;
        if (!ok)
        {
            Json::Value got;
            got["sql"] = prepared.sql;
            for (const auto &v : prepared.values)
            {
                std::visit(
                    [&got](const auto &scalar)
                    {
                        using T = std::decay_t<decltype(scalar)>;
                        if constexpr (std::is_same_v<T, std::nullptr_t>)
                        {
                            got["values"].append(Json::nullValue);
                        }
                        else
                        {
                            got["values"].append(Json::Value(scalar));
                        }
                    },
                    v);
            }
            detail = Json::writeString(Json::StreamWriterBuilder(), got);
        }
        report(ok, label, detail);
    }
    catch (const exception &e)
    {
        report(false, label, string("threw: ") + e.what());
    }
}

// Expects getSql to throw, with a message containing whatSubstring.
static void expectPreparedThrows(const SqlGenerator &gen,
                                 const string &label,
                                 const string &name,
                                 const ParamList &params,
                                 const string &whatSubstring)
{
    try
    {
        gen.getSql(name, params);
        report(false, label, "no throw");
    }
    catch (const exception &e)
    {
        const bool ok = string(e.what()).find(whatSubstring) != string::npos;
        report(ok, label, ok ? "" : string("message: ") + e.what());
    }
}

// Expects getSql to throw, with a message containing whatSubstring.
static void expectSqlThrows(const SqlGenerator &gen,
                            const string &label,
                            const string &name,
                            const ParamList &params,
                            const string &whatSubstring)
{
    try
    {
        gen.getSql(name, params);
        report(false, label, "no throw");
    }
    catch (const exception &e)
    {
        const bool ok = string(e.what()).find(whatSubstring) != string::npos;
        report(ok, label, ok ? "" : string("message: ") + e.what());
    }
}

// Expects initAndStart of a fresh plugin (inline config) to throw, with a
// message containing whatSubstring.
static void expectInitThrows(const string &label,
                             const string &configJson,
                             const string &whatSubstring)
{
    try
    {
        SqlGenerator gen;
        gen.initAndStart(parseJson(configJson));
        report(false, label, "no throw");
    }
    catch (const exception &e)
    {
        const bool ok = string(e.what()).find(whatSubstring) != string::npos;
        report(ok, label, ok ? "" : string("message: ") + e.what());
    }
}

int main()
{
    Json::Value config;
    {
        ifstream ifs("./config.json");
        if (!ifs.is_open())
        {
            cerr << "Failed to open config.json\n";
            return 1;
        }
        Json::CharReaderBuilder builder;
        string errs;
        if (!Json::parseFromStream(builder, ifs, &config, &errs))
        {
            cerr << "Failed to parse config.json: " << errs << "\n";
            return 1;
        }
    }
    SqlGenerator gen;
    try
    {
        gen.initAndStart(config);
    }
    catch (const exception &e)
    {
        cerr << "initAndStart failed: " << e.what() << "\n";
        return 1;
    }

    cout << "== basics ==\n";
    expectSql(gen,
              "plain text passthrough",
              "plain",
              {},
              "SELECT COUNT(*) FROM users");
    expectSql(gen,
              "int and string substitution",
              "substitute",
              {{"user_id", Json::Value(7)}, {"name", Json::Value("bob")}},
              "SELECT * FROM users WHERE id = 7 AND name = 'bob'");
    expectSql(gen,
              "missing param renders empty",
              "substitute",
              {{"user_id", Json::Value(7)}},
              "SELECT * FROM users WHERE id = 7 AND name = ''");
    expectSql(gen,
              "explicit null renders NULL",
              "substitute",
              {{"user_id", Json::Value(7)}, {"name", Json::nullValue}},
              "SELECT * FROM users WHERE id = 7 AND name = 'NULL'");
    expectSql(gen,
              "bool and null rendering",
              "bool_render",
              {{"b1", Json::Value(true)},
               {"b2", Json::Value(false)},
               {"n", Json::nullValue}},
              "true-false-NULL");
    expectSql(gen,
              "default params used",
              "defaults",
              {},
              "SELECT * FROM users LIMIT 10 OFFSET 0");
    expectSql(gen,
              "caller overrides default",
              "defaults",
              {{"limit", Json::Value(5)}},
              "SELECT * FROM users LIMIT 5 OFFSET 0");

    cout << "== sub-SQL ==\n";
    expectSql(gen,
              "sub-SQL with shorthand param",
              "sub_sql",
              {{"raw_name", Json::Value("ali")}},
              "SELECT * FROM users WHERE name LIKE '%ali%'");
    expectSql(gen,
              "chained sub-SQL param pass-through",
              "sub_sql_chain",
              {{"user_id", Json::Value(3)}},
              "mid[<3>]");
    expectSql(gen,
              "sub-SQL own defaults",
              "sub_sql_defaults",
              {},
              "SELECT LIMIT 20 OFFSET 40");

    cout << "== member access ==\n";
    Json::Value user;
    user["profile"]["city"] = "sh";
    user["profile"]["zip"] = "200000";
    user["tags"] = Json::Value(Json::arrayValue);
    user["tags"][0] = "a";
    user["tags"][1] = "b";
    expectSql(gen,
              "dot / index / quoted-key / missing access",
              "members",
              {{"u", user}},
              "city=sh tag=b zip=200000 miss= idx=");

    cout << "== conditionals ==\n";
    expectSql(gen,
              "if truthy int",
              "if_branches",
              {{"flag", Json::Value(1)}},
              "X[on] Y");
    expectSql(gen,
              "if falsy int",
              "if_branches",
              {{"flag", Json::Value(0)}},
              "X[off] Y");
    expectSql(gen,
              "if truthy string",
              "if_branches",
              {{"flag", Json::Value("ok")}},
              "X[on] Y");
    expectSql(gen,
              "if empty string",
              "if_branches",
              {{"flag", Json::Value("")}},
              "X[off] Y");
    expectSql(gen,
              "if bool true",
              "if_branches",
              {{"flag", Json::Value(true)}},
              "X[on] Y");
    expectSql(gen,
              "if explicit null",
              "if_branches",
              {{"flag", Json::nullValue}},
              "X[off] Y");
    expectSql(gen, "if missing param", "if_branches", {}, "X[off] Y");
    expectSql(gen, "elif first", "if_elif", {{"a", Json::Value(1)}}, "A");
    expectSql(gen,
              "elif second",
              "if_elif",
              {{"a", Json::Value(0)}, {"b", Json::Value(1)}},
              "B");
    expectSql(gen,
              "elif third",
              "if_elif",
              {{"a", Json::Value(0)},
               {"b", Json::Value(0)},
               {"c", Json::Value("x")}},
              "C");
    expectSql(gen, "elif falls to else", "if_elif", {}, " D");
    expectSql(gen, "if without else renders nothing", "if_no_else", {}, "Y Z");
    expectSql(gen,
              "if without else taken",
              "if_no_else",
              {{"a", Json::Value(1)}},
              "YA Z");
    expectSql(
        gen, "not / and / or", "logic_ops", {{"b", Json::Value(1)}}, "13");
    expectSql(gen,
              "eq / neq / null / cross-type",
              "compare_ops",
              {{"x", Json::Value(5)},
               {"y", Json::Value(7)},
               {"s", Json::Value("5")}},
              "ABC");

    cout << "== loops ==\n";
    Json::Value xs = Json::Value(Json::arrayValue);
    xs.append("a");
    xs.append("b");
    xs.append("c");
    expectSql(gen,
              "array with index and separator",
              "for_array",
              {{"xs", xs}},
              "0:a,1:b,2:c");
    Json::Value m;
    m["b"] = 2;
    m["a"] = 1;
    expectSql(
        gen, "object with key as index", "for_object", {{"m", m}}, "a=1; b=2");
    Json::Value nums = Json::Value(Json::arrayValue);
    nums.append(1);
    nums.append(2);
    expectSql(gen, "loop without index", "for_no_index", {{"xs", nums}}, "1,2");
    expectSql(gen,
              "loop without separator",
              "for_no_separator",
              {{"xs", nums}},
              "12");
    expectSql(gen,
              "empty array loop",
              "for_empty",
              {{"xs", Json::Value(Json::arrayValue)}},
              "A B");
    expectSql(gen, "missing collection loop", "for_empty", {}, "A B");
    Json::Value rows = Json::Value(Json::arrayValue);
    Json::Value row0 = Json::Value(Json::arrayValue);
    row0.append(1);
    row0.append(2);
    Json::Value row1 = Json::Value(Json::arrayValue);
    row1.append(3);
    rows.append(row0);
    rows.append(row1);
    expectSql(
        gen, "nested loops", "for_nested", {{"rows", rows}}, "00:1,01:2|10:3");

    cout << "== integration ==\n";
    expectSql(gen,
              "recursive menu with sub-SQL defaults",
              "menu",
              {{"menu_id", Json::Value(2)}},
              "WITH RECURSIVE menu_tree AS (SELECT  id ,  parent_id  FROM "
              "menu WHERE id=2 UNION ALL SELECT  m.id ,  m.parent_id  FROM "
              "menu m INNER JOIN menu_tree mt ON m.parent_id = mt.id) "
              "SELECT * FROM menu_tree");

    cout << "== #{} binding ==\n";
    // gen has no 'dialect' in its config, so it defaults to pgsql.
    Json::Value mysqlConfig = config;
    mysqlConfig["dialect"] = "mysql";
    SqlGenerator mysqlGen;
    mysqlGen.initAndStart(mysqlConfig);
    expectPrepared(mysqlGen, "mysql placeholders", "bind",
                   {{"id", Json::Value(7)}, {"name", Json::Value("bob")}},
                   "SELECT * FROM users WHERE id = ? AND name = ?",
                   {int64_t{7}, std::string("bob")});
    expectPrepared(gen, "pgsql numbered placeholders", "bind",
                   {{"id", Json::Value(7)}, {"name", Json::Value("bob")}},
                   "SELECT * FROM users WHERE id = $1 AND name = $2",
                   {int64_t{7}, std::string("bob")});
    expectPrepared(mysqlGen, "dollar interpolation stays inline", "bind_mix",
                   {{"n", Json::Value(10)}, {"o", Json::Value(20)}},
                   "LIMIT 10 OFFSET ?", {int64_t{20}});
    expectPrepared(mysqlGen, "binding inside loop", "bind_for", {{"xs", nums}},
                   "?,?", {int64_t{1}, int64_t{2}});
    expectPrepared(gen, "binding inside loop (pgsql)", "bind_for",
                   {{"xs", nums}}, "$1,$2", {int64_t{1}, int64_t{2}});
    expectPrepared(mysqlGen, "binding in if branch", "bind_if",
                   {{"f", Json::Value(1)}, {"a", Json::Value("x")}},
                   "?", {std::string("x")});
    expectPrepared(mysqlGen, "binding in else branch", "bind_if",
                   {{"f", Json::Value(0)}, {"b", Json::Value("y")}},
                   " ?", {std::string("y")});
    expectPrepared(mysqlGen, "missing param binds null", "bind_null", {},
                   "[?]", {nullptr});
    expectPrepared(mysqlGen, "binding inside sub-SQL", "bind_sub",
                   {{"v", Json::Value(9)}}, "SELECT a=?", {int64_t{9}});
    expectPrepared(gen, "annotated bind types", "bind_typed",
                   {{"h", Json::Value(3)},
                    {"i", Json::Value(7)},
                    {"b", Json::Value(Json::Int64(5000000000LL))},
                    {"d", Json::Value(1)},
                    {"f", Json::Value(true)},
                    {"s", Json::Value("x")}},
                   "$1|$2|$3|$4|$5|$6",
                   {int16_t{3},
                    int32_t{7},
                    int64_t{5000000000LL},
                    double{1.0},
                    true,
                    std::string("x")});
    expectPrepared(gen, "annotated null stays null", "bind_typed",
                   {{"h", Json::Value(3)},
                    {"i", Json::Value()},
                    {"b", Json::Value(Json::Int64(5000000000LL))},
                    {"d", Json::Value(1)},
                    {"f", Json::Value(true)},
                    {"s", Json::Value("x")}},
                   "$1|$2|$3|$4|$5|$6",
                   {int16_t{3},
                    nullptr,
                    int64_t{5000000000LL},
                    double{1.0},
                    true,
                    std::string("x")});
    expectPreparedThrows(gen, "int annotation rejects non-numeric",
                         "bind_typed",
                         {{"h", Json::Value(3)},
                          {"i", Json::Value("abc")},
                          {"b", Json::Value(1)},
                          {"d", Json::Value(1)},
                          {"f", Json::Value(true)},
                          {"s", Json::Value("x")}},
                         "not convertible");
    expectPreparedThrows(gen, "int16 range enforced", "bind_typed",
                         {{"h", Json::Value(40000)},
                          {"i", Json::Value(1)},
                          {"b", Json::Value(1)},
                          {"d", Json::Value(1)},
                          {"f", Json::Value(true)},
                          {"s", Json::Value("x")}},
                         "out of range for #{...:int16}");
    expectInitThrows("unknown bind type rejected at startup",
                     R"({"sqls":{"x":"#{a:foo}"}})",
                     "Unknown bind type 'foo'");
    expectPreparedThrows(gen, "object binding rejected", "bind",
                         {{"id", user["profile"]},
                          {"name", Json::Value("bob")}},
                         "Cannot bind a JSON object");
    expectPreparedThrows(gen, "array binding rejected", "bind",
                         {{"id", Json::Value(1)}, {"name", user["tags"]}},
                         "Cannot bind a JSON array");

    cout << "== runtime errors ==\n";
    expectSqlThrows(gen,
                    "unknown SQL name",
                    "no_such_sql",
                    {},
                    "not found in SqlGenerator config");
    expectSqlThrows(gen,
                    "object interpolation rejected",
                    "render_error",
                    {{"o", user["profile"]}},
                    "Cannot interpolate a JSON object");
    expectSqlThrows(gen,
                    "array interpolation rejected",
                    "render_error",
                    {{"a", user["tags"]}},
                    "Cannot interpolate a JSON array");
    expectSqlThrows(gen,
                    "loop over int rejected",
                    "for_error",
                    {{"n", Json::Value(5)}},
                    "For-loop collection must be a JSON array or object");
    expectSqlThrows(gen,
                    "loop over string rejected",
                    "for_error",
                    {{"n", Json::Value("x")}},
                    "For-loop collection must be a JSON array or object");

    cout << "== startup errors ==\n";
    expectInitThrows("sqls must be an object",
                     R"json({"sqls": 5})json",
                     "'sqls' must be an object");
    expectInitThrows("dialect must be a string",
                     R"json({"dialect": 5, "sqls": {}})json",
                     "'dialect' must be a string");
    expectInitThrows("unknown dialect rejected",
                     R"json({"dialect": "oracle", "sqls": {}})json",
                     "unknown dialect 'oracle'");
    expectInitThrows("SQL item must be string or object",
                     R"json({"sqls": {"a": 5}})json",
                     "SQL 'a' must be a string or an object");
    expectInitThrows("sub-SQL must have a string sql member",
                     R"json({"sqls": {"a": {"main": 5}}})json",
                     "SQL 'a.main' must be a string or an object with a "
                     "string 'sql' member");
    expectInitThrows("unclosed expression at end",
                     R"json({"sqls": {"a": "SELECT ${"}})json",
                     "SQL 'a.main': Unexpected end of template");
    expectInitThrows("unclosed string literal",
                     R"json({"sqls": {"a": "@if(x == 'y) z@endif"}})json",
                     "SQL 'a.main': Invalid expression. Unclosed string.");
    expectInitThrows("trailing unparsed token",
                     R"json({"sqls": {"a": "SELECT @and(x) y"}})json",
                     "SQL 'a.main': Invalid expression. Unexpected trailing "
                     "token");
    expectInitThrows("undefined sub-SQL reference",
                     R"json({"sqls": {"a": "SELECT @nope()"}})json",
                     "references undefined sub-SQL 'nope'");
    expectInitThrows(
        "circular sub-SQL reference",
        R"json({"sqls": {"a": {"main": "@b()", "b": "@main()"}}})json",
        "Circular sub-SQL reference");
    expectInitThrows("self reference",
                     R"json({"sqls": {"a": {"main": "@main()"}}})json",
                     "Circular sub-SQL reference");
    expectInitThrows("negative integer literal unsupported",
                     R"json({"sqls": {"a": "${x == -1}"}})json",
                     "SQL 'a.main': Invalid expression");
    expectInitThrows("integer overflow rejected",
                     R"json({"sqls": {"a": "${9999999999}"}})json",
                     "SQL 'a.main'");

    cout << "== debug interfaces (smoke, no assertions) ==\n";
    gen.printTokens("substitute");
    gen.printAST("substitute");
    report(true, "printTokens / printAST did not crash");

    cout << "\n" << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
