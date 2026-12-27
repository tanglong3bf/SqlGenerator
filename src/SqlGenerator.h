/**
 * @file SqlGenerator.h
 * @brief Header file for the SqlGenerator class, which provides a framework
 * for generating SQL statements dynamically.
 *
 * This header is the umbrella header of the library. It includes all module
 * headers (Token, Lexer, Param, AstNode, Parser, PreparedExec) and declares
 * the plugin class. Users only need to include this single file.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 * @version 0.8.1
 *
 * This header file contains the declarations for the SqlGenerator library,
 * including the Token, Lexer, Parser, and SqlGenerator classes. The
 * SqlGenerator class allows for flexible and modular SQL statement generation
 * by supporting parameter substitution and sub-SQL inclusion.
 */
#pragma once

#include "AstNode.h"
#include "Lexer.h"
#include "Param.h"
#include "Parser.h"
#include "PreparedExec.h"
#include "Token.h"
#include <drogon/plugins/Plugin.h>

namespace tl::sql
{

/**
 * @class SqlGenerator
 * @brief The main class for generating SQL statements.
 * Inherits from `drogon::Plugin<SqlGenerator>`.
 *
 * @author tanglong3bf
 * @date 2026-12-26
 * @since 0.0.1
 */
class SqlGenerator : public drogon::Plugin<SqlGenerator>
{
  public:
    /**
     * @brief Initializes the plugin: validates the config, builds every
     * template AST and links all sub-SQL references.
     *
     * This method must be called by drogon to initialize and start the plugin.
     *
     * @param config The plugin configuration; must contain an object 'sqls'.
     * @throws std::runtime_error on invalid config, template syntax errors,
     * undefined or circular sub-SQL references.
     *
     * @date 2026-12-26
     * @since 0.0.1
     */
    void initAndStart(const Json::Value &config);

    /// This method must be called by drogon to shutdown the plugin..
    /// It must be implemented by the user..
    ///
    /// @date 2025-02-11
    /// @since 0.0.1
    void shutdown()
    {
    }

    /**
     * @brief Only print the tokens of a SQL statement.
     *
     * @date 2026-12-25
     * @since 0.5.0
     */
    void printTokens(const std::string &name,
                     const std::string &subSqlName = "main");

    /**
     * @brief Print the Abstract Syntax Tree (AST) of a SQL statement.
     *
     * @date 2026-12-25
     * @since 0.5.2
     */
    void printAST(const std::string &name,
                  const std::string &subSqlName = "main");

    /**
     * @brief Retrieves a SQL statement by name, with optional parameters.
     * @param name The name of the SQL statement to retrieve.
     * @param params A map of parameter names and their values (default is an
     * empty map).
     * @return A PreparedSql: the statement with ${} substituted, the #{}
     * expressions replaced by placeholders ('?' or '$n' per the 'dialect'
     * config member, default pgsql), and the bound values in output order.
     * For templates without #{}, values is empty.
     *
     * @note All parsers are built in initAndStart. This method only reads the
     * cached ASTs and never modifies shared state, so it is thread-safe.
     *
     * @date 2026-12-26
     * @since 0.0.1
     */
    PreparedSql getSql(const std::string &name,
                       const ParamList &params = {}) const;

  private:
    /**
     * @brief Retrieves the main SQL statement by name.
     * @param name The name of the main SQL statement.
     * @param params A map of parameter names and their values.
     * @param ctx The render context that collects values bound by #{}
     * expressions.
     * @return The main SQL statement with parameters substituted.
     */
    std::string getMainSql(const std::string &name,
                           const ParamList &params,
                           RenderContext &ctx) const;

    /**
     * @brief Retrieves a sub-SQL statement by name.
     * @param name The name of the SQL statement containing the sub-SQL
     * statement.
     * @param subSqlName The name of the sub-SQL statement.
     * @param params A map of parameter names and their values.
     * @param ctx The render context that collects values bound by #{}
     * expressions.
     * @return The sub-SQL statement with parameters substituted.
     *
     * @note Default parameters of the sub-SQL are merged by the Parser itself.
     */
    std::string getSubSql(const std::string &name,
                          const std::string &subSqlName,
                          const ParamList &params,
                          RenderContext &ctx) const;

    /**
     * @brief Retrieves a simple SQL statement by name.
     * @param name The name of the simple SQL statement.
     * @param params A map of parameter names and their values.
     * @param ctx The render context that collects values bound by #{}
     * expressions.
     * @return The simple SQL statement with parameters substituted.
     */
    std::string getSimpleSql(const std::string &name,
                             const ParamList &params,
                             RenderContext &ctx) const;

    /**
     * @brief Builds the parser of every SQL statement and sub-SQL statement
     * defined in the configuration, once during initialization, then links
     * their sub-SQL references.
     *
     * @date 2026-12-26
     * @since 0.6.6
     */
    void buildParsers();

    /**
     * @brief Links every sub-SQL reference to its target Parser.
     *
     * Reports undefined references and circular references as startup errors.
     * Must run after all parsers are built.
     *
     * @date 2026-12-26
     * @since 0.7.1
     */
    void linkParsers();

    /**
     * @brief Checks that a parser exists for the given SQL statement and
     * sub-SQL statement, throwing a descriptive error otherwise.
     * @param name The name of the SQL statement.
     * @param subSqlName The name of the sub-SQL statement.
     *
     * @date 2026-12-25
     * @since 0.6.6
     */
    void requireParser(const std::string &name,
                       const std::string &subSqlName) const;

  private:
    Json::Value sqls_;  ///< The JSON object containing SQL statements.
    Dialect dialect_{
        Dialect::Pgsql};  ///< Placeholder style of #{} expressions, from the
                          ///< 'dialect' config member.
    std::unordered_map<std::string, std::unordered_map<std::string, Parser>>
        parsers_;  ///< Map of parsers for each SQL statement and sub-SQL
                   ///< statement. Built in initAndStart and read-only
                   ///< afterwards.
};

}  // namespace tl::sql

/**
 * @mainpage SqlGenerator Documentation
 *
 * @brief A SQL statement generator with support for parameter substitution
 * and sub-SQL inclusion.
 *
 * The SqlGenerator class provides a framework for generating SQL statements
 * dynamically. It supports the use of parameters and the inclusion of sub-SQL
 * statements, which can be defined in a JSON configuration file. This allows
 * for more flexible and modular SQL statement generation.
 *
 * The code is structured around four main classes: `Token`, `Lexer`, `Parser`,
 * and `ASTNode`.
 * - `Token` represents a single token in the SQL statement.
 * - `Lexer` is responsible for breaking down the SQL statement into tokens.
 * - `Parser` processes the tokens to generate the final SQL statement,
 * substituting parameters and including sub-SQL statements as necessary.
 *
 * @note This document provides detailed descriptions of each class and method
 * in the SqlGenerator library.
 */
