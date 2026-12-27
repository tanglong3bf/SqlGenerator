/**
 * @file Lexer.cc
 * @brief Implementation of the Lexer class.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 */
#include "Lexer.h"

#include <stdexcept>
#include <unordered_map>

using namespace ::std;
using namespace ::tl::sql;

Token Lexer::next()
{
    if (done())
    {
        if (parenDepth_ > 0)
        {
            throw runtime_error(
                "Unexpected end of template: unclosed expression at position " +
                std::to_string(pos_));
        }
        return {Done};
    }
    static const unordered_map<char, TokenType> tokenMap = {
        {'(', LParen},
        {')', RParen},
        {',', Comma},
        {'@', At},
        {'$', Dollar},
        {'#', Hash},
        {'{', LBrace},
        {'}', RBrace},
        {'[', LBracket},
        {']', RBracket},
        {'.', Dot},
        {':', Colon},
    };
    static const unordered_map<string, TokenType> keywordMap = {
        {"and", And},
        {"or", Or},
        {"not", Not},
        {"if", If},
        {"else", Else},
        {"elif", ElIf},
        {"endif", EndIf},
        {"for", For},
        {"separator", Separator},
        {"in", In},
        {"null", Null},
        {"endfor", EndFor},
    };
    auto c = sql_[pos_];
    // Non-special syntax characters
    if (parenDepth_ == 0)
    {
        if (c == '@')
        {
            cancelOnceLParen_ = true;
        }
        if (c == '@' || c == '$' || c == '#')
        {
            ++parenDepth_;
            ++pos_;
            return {tokenMap.at(c)};
        }
        string value;
        while (!done() && c != '@' && c != '$' && c != '#')
        {
            value += c;
            c = sql_[++pos_];
        }
        return {NormalText, value};
    }
    // Skip whitespace characters
    while (!done() && (c == ' ' || c == '\t' || c == '\r' || c == '\n'))
    {
        c = sql_[++pos_];
    }
    if (done())
    {
        throw runtime_error(
            "Unexpected end of template: unclosed expression at position " +
            std::to_string(pos_));
    }

    // Single character token
    switch (c)
    {
        case '@':
            cancelOnceLParen_ = true;
            [[fallthrough]];
        case '$':
        case '#':
            ++parenDepth_;
            goto label;
        case '(':
            if (!cancelOnceLParen_)
            {
                ++parenDepth_;
            }
            cancelOnceLParen_ = false;
            goto label;
        case ')':
        case '}':
            if (--parenDepth_ < 0)
            {
                throw runtime_error("Unmatched '" + string(1, c) +
                                    "' in expression at position " +
                                    std::to_string(pos_));
            }
            [[fallthrough]];
        case ',':
        case '{':
        case '.':
        case '[':
        case ']':
        case ':':
        label:
            return {tokenMap.at(sql_[pos_++])};
    }

    // ! or !=
    if (c == '!')
    {
        if (pos_ + 1 < sql_.size() && sql_[pos_ + 1] == '=')
        {
            pos_ += 2;
            return {NEQ};
        }
        else
        {
            ++pos_;
            return {Not};
        }
    }
    // = or ==
    else if (c == '=')
    {
        if (pos_ + 1 < sql_.size() && sql_[pos_ + 1] == '=')
        {
            pos_ += 2;
            return {EQ};
        }
        else
        {
            ++pos_;
            return {Assign};
        }
    }
    // &&
    else if (c == '&' && pos_ + 1 < sql_.size() && sql_[pos_ + 1] == '&')
    {
        pos_ += 2;
        return {And};
    }
    // ||
    else if (c == '|' && pos_ + 1 < sql_.size() && sql_[pos_ + 1] == '|')
    {
        pos_ += 2;
        return {Or};
    }
    // Parameter value, string format
    else if (c == '\'' || c == '"')
    {
        ++pos_;
        string str;
        while (!done() && sql_[pos_] != c)
        {
            str += sql_[pos_++];
        }
        if (done())
        {
            throw runtime_error("Invalid expression. Unclosed string.");
        }
        ++pos_;
        return {String, str};
    }
    // Sub-SQL name or parameter name or keyword
    else if (isalpha(static_cast<unsigned char>(c)) || c == '_' || c & 0x80)
    {
        string identifier;
        while (!done() && (isalnum(static_cast<unsigned char>(sql_[pos_])) ||
                           sql_[pos_] == '_' || sql_[pos_] & 0x80))
        {
            identifier += sql_[pos_++];
        }
        if (keywordMap.count(identifier))
        {
            if (identifier == "else" || identifier == "endif" ||
                identifier == "endfor")
            {
                if (--parenDepth_ < 0)
                {
                    throw runtime_error("Unmatched '@" + identifier +
                                        "' in expression at position " +
                                        std::to_string(pos_));
                }
            }
            return {keywordMap.at(identifier)};
        }
        return {Identifier, identifier};
    }
    // Parameter value, integer format
    else if (isdigit(static_cast<unsigned char>(c)))
    {
        string num;
        while (!done() && (isdigit(static_cast<unsigned char>(sql_[pos_]))))
        {
            num += sql_[pos_++];
        }
        if (num.size() > 1 && num[0] == '0')
        {
            size_t i = 1;
            for (; i < num.size() && num[i] == '0'; ++i)
                ;
            return {Integer, i == num.size() ? "0" : num.substr(i)};
        }
        return {Integer, num};
    }

    throw runtime_error("Invalid expression(" + std::to_string(pos_) +
                        "): " + sql_.substr(pos_));
}
