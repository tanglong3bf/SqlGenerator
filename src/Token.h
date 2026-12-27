/**
 * @file Token.h
 * @brief Definitions of the TokenType enumeration and the Token class used by
 * the SQL generator lexer and parser.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 */
#pragma once

#include <ostream>
#include <string>

/**
 * @namespace tl::sql
 * @brief Namespace containing all classes and functions related to the SQL
 * Generator.
 */
namespace tl::sql
{

/**
 * @enum TokenType
 * @brief Enumeration defining the types of tokens used in SQL generation.
 * @date 2025-02-05
 * @since 0.0.1
 */
enum TokenType
{
    NormalText,  ///< Regular text in the SQL statement.
    At,          ///< '@'
    Identifier,  ///< An identifier, such as a sub sql name or param name.
    LParen,      ///< '('
    Assign,      ///< '='
    String,      ///< A string parameter value.
    Integer,     ///< An integer parameter value.
    Comma,       ///< ','
    RParen,      ///< ')'
    Dollar,      ///< '$'
    Hash,        ///< '#'
    LBrace,      ///< '{'
    RBrace,      ///< '}'
    Dot,         ///< '.'
    LBracket,    ///< '['
    RBracket,    ///< ']'
    Colon,       ///< ':' (bind type annotation, e.g. #{id:int})
    If,          ///< 'if'
    And,         ///< 'and', '&&'
    Or,          ///< 'or', '||'
    Not,         ///< 'not', '!'
    EQ,          ///< '=='
    NEQ,         ///< '!='
    Null,        ///< 'null'
    Else,        ///< 'else'
    ElIf,        ///< 'elif'
    EndIf,       ///< 'endif'
    For,         ///< 'for'
    Separator,   ///< 'separator'
    In,          ///< 'in'
    EndFor,      ///< 'endfor'
    Done,        ///< All tokens are processed.
    Unknown      ///< An unknown token type.
};

#define TOKEN_TYPE_CASE(type) \
    case type:                \
        return #type

/**
 * @brief Translates a TokenType to a string.
 * @param type The TokenType to be translated.
 * @return A string representation of the TokenType.
 * @date 2025-02-11
 * @since 0.5.1
 */
inline std::string to_string(TokenType type)
{
    switch (type)
    {
        TOKEN_TYPE_CASE(NormalText);
        TOKEN_TYPE_CASE(At);
        TOKEN_TYPE_CASE(Identifier);
        TOKEN_TYPE_CASE(LParen);
        TOKEN_TYPE_CASE(Assign);
        TOKEN_TYPE_CASE(String);
        TOKEN_TYPE_CASE(Integer);
        TOKEN_TYPE_CASE(Comma);
        TOKEN_TYPE_CASE(RParen);
        TOKEN_TYPE_CASE(Dollar);
        TOKEN_TYPE_CASE(Hash);
        TOKEN_TYPE_CASE(LBrace);
        TOKEN_TYPE_CASE(RBrace);
        TOKEN_TYPE_CASE(Dot);
        TOKEN_TYPE_CASE(LBracket);
        TOKEN_TYPE_CASE(RBracket);
        TOKEN_TYPE_CASE(Colon);
        TOKEN_TYPE_CASE(If);
        TOKEN_TYPE_CASE(And);
        TOKEN_TYPE_CASE(Or);
        TOKEN_TYPE_CASE(Not);
        TOKEN_TYPE_CASE(EQ);
        TOKEN_TYPE_CASE(NEQ);
        TOKEN_TYPE_CASE(Else);
        TOKEN_TYPE_CASE(ElIf);
        TOKEN_TYPE_CASE(EndIf);
        TOKEN_TYPE_CASE(For);
        TOKEN_TYPE_CASE(Separator);
        TOKEN_TYPE_CASE(In);
        TOKEN_TYPE_CASE(Null);
        TOKEN_TYPE_CASE(EndFor);
        TOKEN_TYPE_CASE(Done);
        default:
            return "Unknown";
    }
}

#undef TOKEN_TYPE_CASE

/**
 * @brief Outputs the name of a TokenType to an output stream.
 * @date 2025-02-05
 * @since 0.5.0
 */
inline std::ostream &operator<<(std::ostream &os, const TokenType &type)
{
    os << to_string(type);
    return os;
}

/**
 * @class Token
 * @brief Represents a single token in the SQL statement.
 *
 * @author tanglong3bf
 * @date 2025-01-17
 * @since 0.0.1
 */
class Token
{
  public:
    /**
     * @brief Default constructor for Token.
     * Initializes a Token with type Unknown and an empty value.
     */
    Token() : type_(Unknown), value_("")
    {
    }

    /**
     * @brief Constructor for Token.
     * Initializes a Token with the given type and value.
     * @param type The type of the token.
     * @param value The value of the token (default is an empty string).
     */
    Token(TokenType type, const std::string &value = "")
        : type_(type), value_(value)
    {
    }

  public:
    /**
     * @brief Returns the type of the token.
     * @return The type of the token.
     */
    TokenType type() const
    {
        return type_;
    }

    /**
     * @brief Returns the value of the token.
     * @return The value of the token.
     */
    std::string value() const
    {
        return value_;
    }

  private:
    TokenType type_;     ///< The type of the token.
    std::string value_;  ///< The value of the token.
};

}  // namespace tl::sql
