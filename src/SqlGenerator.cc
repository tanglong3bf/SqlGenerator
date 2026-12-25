/**
 * @file SqlGenerator.cc
 * @brief Implementation file for the SqlGenerator plugin class.
 *
 * @author tanglong3bf
 * @date 2026-12-25
 * @version 0.6.6
 *
 * This implementation file contains the definitions of the SqlGenerator plugin
 * class. The SqlGenerator class allows for flexible and modular SQL statement
 * generation by supporting parameter substitution and sub-SQL inclusion.
 */
#include "SqlGenerator.h"
#include <cassert>

using namespace ::std;
using namespace ::tl::sql;

void SqlGenerator::initAndStart(const Json::Value &config)
{
    assert(config.isObject());
    assert(config.isMember("sqls"));
    sqls_ = config["sqls"];
    buildParsers();
}

void SqlGenerator::printTokens(const string &name, const string &subSqlName)
{
    cout << "Tokens for " << name << "." << subSqlName << ":\n";
    parsers_.at(name).at(subSqlName).printTokens();
}

void SqlGenerator::printAST(const string &name, const string &subSqlName)
{
    cout << "AST for " << name << "." << subSqlName << ":\n";
    parsers_.at(name).at(subSqlName).printAST();
}

string SqlGenerator::getSql(const string &name, const ParamList &params) const
{
    assert(sqls_.isMember(name));
    const auto &item = sqls_[name];
    assert(item.isString() ||
           (item.isMember("main") &&
            (item["main"].isString() || item["main"].isObject())));
    return getMainSql(name, params);
}

string SqlGenerator::getMainSql(const string &name, const ParamList &params) const
{
    if (sqls_[name].isString())
    {
        return getSimpleSql(name, params);
    }
    return getSubSql(name, "main", params);
}

string SqlGenerator::getSubSql(const string &name,
                               const string &subSqlName,
                               ParamList params) const
{
    const auto &item = sqls_[name];
    if (item.isObject() && item.isMember(subSqlName))
    {
        const auto &subSqlJson = item[subSqlName];
        if (subSqlJson.isObject() && subSqlJson.isMember("params") &&
            subSqlJson["params"].isObject())
        {
            const auto &paramsJson = subSqlJson["params"];
            for (const auto &paramName : paramsJson.getMemberNames())
            {
                if (params.find(paramName) == params.end())
                {
                    const auto &defaultValue = paramsJson[paramName];
                    switch (defaultValue.type())
                    {
                        case Json::stringValue:
                            params.emplace(paramName, defaultValue.asString());
                            break;
                        case Json::intValue:
                            params.emplace(paramName, defaultValue.asInt());
                            break;
                        default:
                            params.emplace(paramName, defaultValue);
                            break;
                    }
                }
            }
        }
    }

    return parsers_.at(name).at(subSqlName).render(params);
}

string SqlGenerator::getSimpleSql(const string &name,
                                  const ParamList &params) const
{
    return parsers_.at(name).at("main").render(params);
}

void SqlGenerator::buildParsers()
{
    for (const auto &name : sqls_.getMemberNames())
    {
        const auto &item = sqls_[name];
        auto &nameParsers = parsers_[name];
        if (item.isString())
        {
            nameParsers.emplace("main", Parser(item.asString()));
            nameParsers.at("main").setSubSqlGetter(
                [name](const string &subSqlName,
                       const ParamList &) -> string {
                    throw runtime_error("SQL '" + name +
                                        "' is a plain string template and "
                                        "has no sub-SQL '" +
                                        subSqlName + "'.");
                });
        }
        else if (item.isObject())
        {
            for (const auto &subSqlName : item.getMemberNames())
            {
                string sql;
                const auto &subSqlJson = item[subSqlName];
                if (subSqlJson.isString())
                {
                    sql = subSqlJson.asString();
                }
                else if (subSqlJson.isObject() && subSqlJson.isMember("sql") &&
                         subSqlJson["sql"].isString())
                {
                    sql = subSqlJson["sql"].asString();
                }
                nameParsers.emplace(subSqlName, Parser(sql));
                nameParsers.at(subSqlName).setSubSqlGetter(
                    [this, name](const string &subSqlName,
                                 const ParamList &params) {
                        return getSubSql(name, subSqlName, params);
                    });
            }
        }
        // The sub-SQL getter must be set before building, because SubSqlNode
        // captures it while parsing.
        for (auto &pair : nameParsers)
        {
            pair.second.build();
        }
    }
}
