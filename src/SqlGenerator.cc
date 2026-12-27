/**
 * @file SqlGenerator.cc
 * @brief Implementation file for the SqlGenerator plugin class.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 * @version 0.8.1
 *
 * This implementation file contains the definitions of the SqlGenerator plugin
 * class. The SqlGenerator class allows for flexible and modular SQL statement
 * generation by supporting parameter substitution and sub-SQL inclusion.
 */
#include "SqlGenerator.h"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <vector>

using namespace ::std;
using namespace ::tl::sql;

void SqlGenerator::initAndStart(const Json::Value &config)
{
    if (!config.isObject() || !config.isMember("sqls"))
    {
        throw runtime_error(
            "SqlGenerator: config must be an object with a 'sqls' member.");
    }
    sqls_ = config["sqls"];
    if (!sqls_.isObject())
    {
        throw runtime_error("SqlGenerator: 'sqls' must be an object.");
    }
    dialect_ = Dialect::Pgsql;
    if (config.isMember("dialect"))
    {
        const auto &dialectJson = config["dialect"];
        if (!dialectJson.isString())
        {
            throw runtime_error("SqlGenerator: 'dialect' must be a string.");
        }
        const string dialectName = dialectJson.asString();
        if (dialectName == "pgsql")
        {
            dialect_ = Dialect::Pgsql;
        }
        else if (dialectName == "mysql")
        {
            dialect_ = Dialect::Mysql;
        }
        else
        {
            throw runtime_error("SqlGenerator: unknown dialect '" +
                                dialectName + "'. Use 'mysql' or 'pgsql'.");
        }
    }
    buildParsers();
}

void SqlGenerator::requireParser(const string &name,
                                 const string &subSqlName) const
{
    auto it = parsers_.find(name);
    if (it == parsers_.end())
    {
        throw runtime_error("SQL '" + name +
                            "' not found in SqlGenerator config.");
    }
    if (it->second.find(subSqlName) == it->second.end())
    {
        throw runtime_error("SQL '" + name + "' has no sub-SQL '" + subSqlName +
                            "'.");
    }
}

void SqlGenerator::printTokens(const string &name, const string &subSqlName)
{
    cout << "Tokens for " << name << "." << subSqlName << ":\n";
    requireParser(name, subSqlName);
    parsers_.at(name).at(subSqlName).printTokens();
}

void SqlGenerator::printAST(const string &name, const string &subSqlName)
{
    cout << "AST for " << name << "." << subSqlName << ":\n";
    requireParser(name, subSqlName);
    parsers_.at(name).at(subSqlName).printAST();
}

PreparedSql SqlGenerator::getSql(const string &name,
                                 const ParamList &params) const
{
    RenderContext ctx;
    ctx.dialect = dialect_;
    PreparedSql prepared;
    prepared.sql = getMainSql(name, params, ctx);
    prepared.values = std::move(ctx).values;
    return prepared;
}

string SqlGenerator::getMainSql(const string &name,
                                const ParamList &params,
                                RenderContext &ctx) const
{
    if (sqls_[name].isString())
    {
        return getSimpleSql(name, params, ctx);
    }
    return getSubSql(name, "main", params, ctx);
}

string SqlGenerator::getSubSql(const string &name,
                               const string &subSqlName,
                               const ParamList &params,
                               RenderContext &ctx) const
{
    requireParser(name, subSqlName);
    return parsers_.at(name).at(subSqlName).render(params, ctx);
}

string SqlGenerator::getSimpleSql(const string &name,
                                  const ParamList &params,
                                  RenderContext &ctx) const
{
    requireParser(name, "main");
    return parsers_.at(name).at("main").render(params, ctx);
}

void SqlGenerator::buildParsers()
{
    for (const auto &name : sqls_.getMemberNames())
    {
        const auto &item = sqls_[name];
        auto &nameParsers = parsers_[name];
        if (item.isString())
        {
            try
            {
                nameParsers.emplace("main", Parser(item.asString()));
            }
            catch (const exception &e)
            {
                throw runtime_error("SQL '" + name + ".main': " + e.what());
            }
        }
        else if (item.isObject())
        {
            for (const auto &subSqlName : item.getMemberNames())
            {
                string sql;
                ParamList defaults;
                const auto &subSqlJson = item[subSqlName];
                if (subSqlJson.isString())
                {
                    sql = subSqlJson.asString();
                }
                else if (subSqlJson.isObject() && subSqlJson.isMember("sql") &&
                         subSqlJson["sql"].isString())
                {
                    sql = subSqlJson["sql"].asString();
                    if (subSqlJson.isMember("params") &&
                        subSqlJson["params"].isObject())
                    {
                        auto &paramsJson = subSqlJson["params"];
                        for (const auto &paramName :
                             paramsJson.getMemberNames())
                        {
                            defaults.emplace(paramName, paramsJson[paramName]);
                        }
                    }
                }
                else
                {
                    throw runtime_error(
                        "SQL '" + name + "." + subSqlName +
                        "' must be a string or an object with a string "
                        "'sql' member.");
                }
                try
                {
                    nameParsers.emplace(subSqlName, Parser(sql, defaults));
                }
                catch (const exception &e)
                {
                    throw runtime_error("SQL '" + name + "." + subSqlName +
                                        "': " + e.what());
                }
            }
        }
        else
        {
            throw runtime_error("SQL '" + name +
                                "' must be a string or an object of sub-SQL "
                                "statements.");
        }
        for (auto &pair : nameParsers)
        {
            try
            {
                pair.second.build();
            }
            catch (const exception &e)
            {
                throw runtime_error("SQL '" + name + "." + pair.first +
                                    "': " + e.what());
            }
        }
    }
    linkParsers();
}

void SqlGenerator::linkParsers()
{
    for (auto &entry : parsers_)
    {
        const auto &name = entry.first;
        auto &nameParsers = entry.second;
        for (const auto &sub : nameParsers)
        {
            for (const auto &ref : sub.second.subSqlRefs())
            {
                if (nameParsers.find(ref) == nameParsers.end())
                {
                    throw runtime_error("SQL '" + name + "." + sub.first +
                                        "' references undefined sub-SQL '" +
                                        ref + "'.");
                }
            }
        }
        // Depth-first search over the reference graph (0: unvisited,
        // 1: on the current path, 2: finished) to reject circular references
        // that would otherwise recurse infinitely at render time.
        unordered_map<string, int> state;
        vector<string> path;
        function<void(const string &)> detectCycle = [&](const string &sub) {
            state[sub] = 1;
            path.push_back(sub);
            for (const auto &ref : nameParsers.at(sub).subSqlRefs())
            {
                if (state[ref] == 1)
                {
                    string cycle;
                    for (auto it = find(path.begin(), path.end(), ref);
                         it != path.end();
                         ++it)
                    {
                        cycle += (cycle.empty() ? "" : " -> ") + *it;
                    }
                    throw runtime_error("Circular sub-SQL reference in '" +
                                        name + "." + sub + "': " + cycle +
                                        " -> " + ref + ".");
                }
                if (state[ref] == 0)
                {
                    detectCycle(ref);
                }
            }
            path.pop_back();
            state[sub] = 2;
        };
        for (const auto &sub : nameParsers)
        {
            if (state[sub.first] == 0)
            {
                detectCycle(sub.first);
            }
        }
        for (auto &sub : nameParsers)
        {
            sub.second.linkSubSql(
                [&nameParsers](const string &ref) -> const Parser * {
                    return &nameParsers.at(ref);
                });
        }
    }
}
