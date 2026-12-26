/**
 * @file Lexer.h
 * @brief Declaration of the Lexer class, which breaks down the SQL statement
 * template into tokens.
 *
 * @author tanglong3bf
 * @date 2026-12-26
 * @version 0.7.1
 */
#pragma once

#include "Token.h"
#include <cstddef>
#include <string>

namespace tl::sql
{

/**
 * @class Lexer
 * @brief Breaks down the SQL statement into tokens.
 *
 * @author tanglong3bf
 * @date 2026-12-25
 * @since 0.0.1
 */
class Lexer
{
  public:
    /**
     * @brief Constructor for Lexer.
     * Initializes the Lexer with the given SQL statement.
     * @param sql The SQL statement to be tokenized.
     *
     * @since 0.0.1
     */
    Lexer(const std::string &sql) : sql_(sql), pos_(0), parenDepth_(0)
    {
    }

    /**
     * @brief Resets the Lexer to the beginning of the SQL statement.
     * @date 2026-12-25
     * @since 0.0.1
     */
    void reset()
    {
        pos_ = 0;
        parenDepth_ = 0;
        cancelOnceLParen_ = false;
    }

    /**
     * @brief Returns the next token in the SQL statement.
     *
     * parenDepth_ represents the nesting depth of parentheses. If its value is
     * 0, it indicates that the parser is processing normal SQL text, and most
     * symbols are retained for the next token unless @ or $ is encountered.
     * The original logic incremented the parenthesis depth by one when @ or $
     * was encountered, and decremented it by one when ) or } was encountered,
     * which correctly parsed the sub-SQL name between @ and (.
     * However, with the increase in supported syntax, parentheses can also be
     * used to represent values and indices retrieved in for loops and nested
     * boolean expressions. Therefore, the logic has been modified.
     * When @ is encountered, the parenthesis depth is incremented by one, and
     * cancelOnceLParen_ is set to true.
     * When ( is encountered, if cancelOnceLParen_ is true, cancelOnceLParen_ is
     * set to false; otherwise, the parenthesis depth is incremented by one.
     * The handling of $ { } symbols remains the same as before.
     * Every decrement of the depth is guarded: a negative depth throws a
     * runtime_error with the position instead of corrupting the lexer state.
     * Reaching the end of the statement inside an expression (depth > 0) also
     * throws, since the expression can never be closed.
     *
     * @return The next token.
     * @date 2026-12-25
     * @since 0.0.1
     */
    Token next();

    /**
     * @brief Checks if the Lexer has reached the end of the SQL statement.
     * @return True if the end of the SQL statement has been reached, false
     * otherwise.
     * @date 2026-12-25
     * @since 0.0.1
     */
    bool done()
    {
        return pos_ >= sql_.size();
    }

    /**
     * @brief Returns the current scanning position in the SQL statement.
     * Due to the lookahead buffering of the parser, this may be past the
     * token of interest; it locates the error approximately.
     * @return The current position.
     * @date 2026-12-25
     * @since 0.6.6
     */
    size_t position() const
    {
        return pos_;
    }

  private:
    std::string sql_;  ///< The SQL statement being tokenized.
    size_t pos_{0};    ///< The current position in the SQL statement.
    ///< The current depth of nested parentheses. Kept signed and never
    ///< negative; see next().
    int parenDepth_{0};
    bool cancelOnceLParen_{false};  ///< Whether to cancel the next LParen.
};

}  // namespace tl::sql
