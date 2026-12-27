/**
 * @file Parser.h
 * @brief Declaration of the Parser class, which processes tokens and builds
 * the AST for SQL statement generation.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 */
#pragma once

#include "AstNode.h"
#include "Lexer.h"
#include "Param.h"
#include <deque>
#include <set>
#include <string>
#include <unordered_map>

namespace tl::sql
{

/**
 * @class Parser
 * @brief Processes tokens to generate the final SQL statement.
 *
 * @author tanglong3bf
 * @date 2026-12-26
 * @since 0.0.1
 */
class Parser
{
  public:
    /**
     * @brief Constructor for Parser.
     * Initializes the Parser with the given SQL statement.
     * @param sql The SQL statement to be parsed.
     * @param defaults Default parameter values applied at render time when the
     * caller does not provide them (added in 0.7.1).
     *
     * @date 2026-12-26
     * @since 0.0.1
     */
    Parser(const std::string &sql, const ParamList &defaults = {})
        : lexer_(sql), defaults_(defaults)
    {
        reset();
    }

    /**
     * @brief This function is used to print the tokens of the SQL statement.
     *
     * @date 2025-02-13
     * @since 0.5.0
     */
    void printTokens();

    /**
     * @brief Prints the Abstract Syntax Tree (AST) to the standard output.
     * @date 2025-02-15
     * @since 0.5.2
     */
    void printAST();

    /**
     * @brief Resets the Parser to the beginning of the SQL statement.
     * @date 2025-02-05
     * @since 0.0.1
     */
    void reset()
    {
        lexer_.reset();
        ahead_.clear();
        ahead_.emplace_back(lexer_.next());
        ahead_.emplace_back(lexer_.next());
    }

    /**
     * @brief Links every sub-SQL reference in the built AST to its Parser.
     *
     * Must be called after build() and after the whole template table exists,
     * so that forward references resolve too.
     *
     * @param resolve Maps a sub-SQL name to the target Parser.
     *
     * @date 2026-12-26
     * @since 0.7.1
     */
    void linkSubSql(const SubSqlResolver &resolve)
    {
        if (root_)
        {
            root_->linkSubSql(resolve);
        }
    }

    /**
     * @brief Returns the set of sub-SQL names referenced by this template.
     *
     * @date 2026-12-26
     * @since 0.7.1
     */
    const std::set<std::string> &subSqlRefs() const
    {
        return subSqlRefs_;
    }

    // clang-format off
    /**
     * @brief Parses the SQL statement.
     * This function parses the input SQL statement according to the given SQL
     * syntax rules, replaces the parameters, and processes nested sub SQL
     * statements.
     *
     * The rules are as follows:
     * @code{.ebnf}
     * sql ::= [NormalText]
     *         {(sub_sql|print_expr|bind_expr|if_stmt|for_loop) [NormalText]}
     * print_expr ::= "$" "{" expr "}"
     * bind_expr ::= "#" "{" expr [":" bind_type] "}"
     * bind_type ::= "int16" | "int" | "int64" | "double" | "bool" | "string"
     * expr ::= 'null' | Integer | String | Identifier {param_suffix}
     * param_suffix ::= "[" expr "]" | "." Identifier
     * sub_sql ::= "@" Identifier "(" [param_list] ")"
     * param_list ::= param_item { "," param_item }
     * param_item ::= Identifier ["=" param_value]
     * param_value ::= expr | sub_sql
     * if_stmt ::= "@" "if" "(" bool_expr ")" sql
     *            {"@" "elif" "(" bool_expr ")" sql}
     *            ["@" "else" sql]
     *             "@" "endif"
     * bool_expr ::= term {("or"|"||") term}
     * term ::= factor {("and"|"&&") factor}
     * factor ::= ["!"|"not"] ("(" bool_expr ")" | comp_expr)
     * comp_expr ::= expr [("=="|"!=") expr]
     * for_loop ::= "@" "for" "("
     *              (Identifier|"(" Identifier "," Identifier ")") "in" expr
     *              ["," "separator" "=" String]
     *              ")" sql "@" "endfor"
     *
     * // Regular expressions to express basic tokens.
     * NormalText ::= [^@$#]*
     * Identifier ::= [a-zA-Z0x80-0xff_][a-zA-Z0-90x80-0xff_]*
     * Integer ::= [1-9]\d*|0     // remove prefix '0'
     * String ::= "[^"]*"|'[^']*'
     * @endcode
     *
     * @date 2026-12-27
     * @since 0.0.1
     */
    // clang-format on
    void build();

    /**
     * @brief Generates the final SQL statement from the built AST.
     *
     * This method does not modify the Parser, so one Parser can be rendered
     * with different parameters concurrently. Parameters missing from the
     * argument are filled from the defaults given at construction.
     *
     * @param params A map of parameter names and their values.
     * @param ctx The render context that collects values bound by #{}
     * expressions in output order.
     * @return The final SQL statement with parameters substituted and sub-SQL
     * statements included.
     * @date 2026-12-27
     * @since 0.6.6
     */
    std::string render(const ParamList &params, RenderContext &ctx) const;

  private:
    ASTNodePtr sql();

    ASTNodePtr printExpr();

    ASTNodePtr bindExpr();

    ASTNodePtr expr();

    void paramSuffix(ASTNodePtr &param);

    ASTNodePtr subSql();

    std::unordered_map<std::string, ASTNodePtr> paramList();

    std::pair<std::string, ASTNodePtr> paramItem();

    ASTNodePtr paramValue();

    ASTNodePtr ifStmt();

    ASTNodePtr boolExpr();

    ASTNodePtr term();

    ASTNodePtr factor();

    ASTNodePtr compExpr();

    ASTNodePtr forLoop();

    std::string match(TokenType);

    /**
     * @date 2025-02-05
     * @since 0.5.1
     */
    void nextToken();

  private:
    Lexer lexer_;              ///< Lexer used to tokenize the SQL statement.
    std::deque<Token> ahead_;  ///< The next token to be processed.
    ASTNodePtr root_;     ///< The root node of the AST, built once by build().
    ParamList defaults_;  ///< Default parameter values merged in render().
    std::set<std::string>
        subSqlRefs_;  ///< Sub-SQL names referenced by the template, collected
                      ///< during build() for the linking pass.
};

}  // namespace tl::sql
