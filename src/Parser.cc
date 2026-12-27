/**
 * @file Parser.cc
 * @brief Implementation of the Parser class.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 */
#include "Parser.h"

#include <drogon/utils/Utilities.h>
#include <array>
#include <iostream>
#include <stdexcept>

using namespace ::std;
using namespace ::tl::sql;
using namespace ::drogon::utils;

void Parser::printTokens()
{
    reset();
    size_t parenDepth = 0;
    auto printToken = [&parenDepth](const Token &token) {
        std::array<string, 33> colors{
            "\033[38;5;46m",   // NormalText
            "\033[38;5;208m",  // At
            "\033[38;5;105m",  // Identifier
            "\033[38;5;105m",  // LParen
            "\033[38;5;226m",  // Assign
            "\033[38;5;46m",   // String
            "\033[38;5;202m",  // Integer
            "\033[38;5;105m",  // Comma
            "\033[38;5;105m",  // RParen
            "\033[38;5;208m",  // Dollar
            "\033[38;5;208m",  // Hash
            "\033[38;5;105m",  // LBrace
            "\033[38;5;105m",  // RBrace
            "\033[38;5;105m",  // Dot
            "\033[38;5;105m",  // LBracket
            "\033[38;5;105m",  // RBracket
            "\033[38;5;105m",  // Colon
            "\033[38;5;201m",  // If
            "\033[38;5;208m",  // And
            "\033[38;5;196m",  // Or
            "\033[38;5;196m",  // Not
            "\033[38;5;226m",  // EQ
            "\033[38;5;226m",  // NEQ
            "\033[38;5;244m",  // Null
            "\033[38;5;201m",  // Else
            "\033[38;5;201m",  // ElIf
            "\033[38;5;201m",  // EndIf
            "\033[38;5;201m",  // For
            "\033[38;5;201m",  // Separator
            "\033[38;5;201m",  // In
            "\033[38;5;201m",  // EndFor
            "\033[38;5;255m",  // Done
            "\033[38;5;196m",  // Unknown
        };
        std::array<string, 3> parenColors{
            "\033[38;5;105m",
            "\033[38;5;214m",
            "\033[38;5;76m",
        };
        if (token.type() != Done)
        {
            parenDepth += (token.type() == LParen || token.type() == LBrace ||
                           token.type() == LBracket);
            auto color = colors[token.type()];
            if (token.type() == LParen || token.type() == RParen ||
                token.type() == LBrace || token.type() == RBrace ||
                token.type() == LBracket || token.type() == RBracket ||
                token.type() == Dot || token.type() == Comma)
            {
                color = parenColors[parenDepth % parenColors.size()];
            }
            cout << color << "[" << token.type() << "]"
                 << "\033[0m";
            if (token.value() != "")
            {
                cout << "<" << color << token.value()
                     << "\033[0m"
                        ">";
            }
            cout << endl;
            parenDepth -= (token.type() == RParen || token.type() == RBrace ||
                           token.type() == RBracket);
        }
    };
    for (; !lexer_.done(); nextToken())
    {
        printToken(ahead_.front());
    }
    printToken(ahead_.front());
    printToken(ahead_.back());
}

void Parser::printAST()
{
    build();
    cout << "\033[37m"
         << "[root]"
         << "\033[0m" << endl;
    vector<int> indentFlags{1};
    root_->print(indentFlags, true);
}

// Describes a token for error messages: its value when it has one, else its
// type name.
static string describeToken(const Token &token)
{
    return token.value().empty()
               ? to_string(token.type())
               : "'" + token.value() + "' (" + to_string(token.type()) + ")";
}

void Parser::build()
{
    if (root_)
    {
        return;
    }
    reset();
    root_ = sql();
    if (!lexer_.done())
    {
        throw runtime_error("Invalid expression. Unexpected trailing token " +
                            describeToken(ahead_[0]) + " near position " +
                            std::to_string(lexer_.position()) + ".");
    }
}

string Parser::render(const ParamList &params, RenderContext &ctx) const
{
    if (defaults_.empty())
    {
        return root_->generateSql(params, ctx);
    }
    ParamList merged = params;
    for (const auto &def : defaults_)
    {
        merged.emplace(def.first, def.second);
    }
    return root_->generateSql(merged, ctx);
}

// sql ::= [NormalText]
//         {(sub_sql|print_expr|bind_expr|if_stmt|for_loop) [NormalText]}
// An empty statement block yields an empty text node instead of nullptr, so
// that it renders to an empty string without null checks at every consumer.
ASTNodePtr Parser::sql()
{
    ASTNodePtr head;
    ASTNodePtr tail;
    auto addNode = [&](const ASTNodePtr &node) {
        if (head)
        {
            tail->setNextSibling(node);
            tail = node;
        }
        else
        {
            head = tail = node;
        }
    };
    if (ahead_[0].type() == NormalText)
    {
        auto normalText = match(NormalText);
        auto normalTextNode = make_shared<NormalTextNode>(normalText);
        addNode(normalTextNode);
    }
    while (true)
    {
        if (ahead_[0].type() == At)
        {
            if (ahead_[1].type() == Identifier)
            {
                addNode(subSql());
            }
            else if (ahead_[1].type() == If)
            {
                addNode(ifStmt());
            }
            else if (ahead_[1].type() == For)
            {
                addNode(forLoop());
            }
            else
            {
                return head ? head : make_shared<NormalTextNode>("");
            }
        }
        else if (ahead_[0].type() == Dollar)
        {
            addNode(printExpr());
        }
        else if (ahead_[0].type() == Hash)
        {
            addNode(bindExpr());
        }
        else
        {
            return head ? head : make_shared<NormalTextNode>("");
        }
        if (ahead_[0].type() == NormalText)
        {
            auto normalText = match(NormalText);
            auto normalTextNode = make_shared<NormalTextNode>(normalText);
            addNode(normalTextNode);
        }
    }
}

// print_expr ::= "$" "{" expr "}"
ASTNodePtr Parser::printExpr()
{
    match(Dollar);
    match(LBrace);
    auto result = expr();
    match(RBrace);
    return result;
}

// bind_expr ::= "#" "{" expr [":" bind_type] "}"
ASTNodePtr Parser::bindExpr()
{
    match(Hash);
    match(LBrace);
    auto result = expr();
    auto type = BindType::Auto;
    if (ahead_[0].type() == Colon)
    {
        match(Colon);
        auto typeName = match(Identifier);
        if (typeName == "int16")
        {
            type = BindType::Int16;
        }
        else if (typeName == "int")
        {
            type = BindType::Int32;
        }
        else if (typeName == "int64")
        {
            type = BindType::Int64;
        }
        else if (typeName == "double")
        {
            type = BindType::Double;
        }
        else if (typeName == "bool")
        {
            type = BindType::Bool;
        }
        else if (typeName == "string")
        {
            type = BindType::String;
        }
        else
        {
            throw runtime_error("Unknown bind type '" + typeName +
                                "' in #{} near position " +
                                std::to_string(lexer_.position()) + ".");
        }
    }
    match(RBrace);
    return make_shared<BindExprNode>(result, type);
}

// expr ::= 'null' | Integer | String | Identifier {param_suffix}
ASTNodePtr Parser::expr()
{
    if (ahead_[0].type() == Null)
    {
        match(Null);
        return make_shared<NullNode>();
    }
    else if (ahead_[0].type() == Integer)
    {
        auto integer = fromString<int32_t>(match(Integer));
        return make_shared<NumberNode>(integer);
    }
    else if (ahead_[0].type() == String)
    {
        return make_shared<StringNode>(match(String));
    }
    else if (ahead_[0].type() == Identifier)
    {
        auto paramName = match(Identifier);
        ASTNodePtr variableNode = make_shared<VariableNode>(paramName);
        while (ahead_[0].type() == Dot || ahead_[0].type() == LBracket)
        {
            paramSuffix(variableNode);
        }
        return variableNode;
    }
    throw runtime_error(
        "Invalid expression. Unexpected token: " + describeToken(ahead_[0]) +
        " near position " + std::to_string(lexer_.position()) + ".");
}

// param_suffix ::= "[" expr "]" | "." Identifier
void Parser::paramSuffix(ASTNodePtr &param)
{
    if (ahead_[0].type() == LBracket)
    {
        match(LBracket);
        auto indexNode = expr();
        match(RBracket);
        param = make_shared<ArrayNode>(param, indexNode);
    }
    else if (ahead_[0].type() == Dot)
    {
        match(Dot);
        auto memberName = match(Identifier);
        param =
            make_shared<MemberNode>(param, make_shared<StringNode>(memberName));
    }
}

// sub_sql ::= "@" Identifier "(" [param_list] ")"
ASTNodePtr Parser::subSql()
{
    match(At);
    auto subSqlName = match(Identifier);
    match(LParen);
    unordered_map<string, ASTNodePtr> params = {};
    if (ahead_[0].type() == Identifier)
    {
        params = paramList();
    }
    match(RParen);
    subSqlRefs_.insert(subSqlName);
    return make_shared<SubSqlNode>(subSqlName, params);
}

// param_list ::= param_item { "," param_item }
unordered_map<string, ASTNodePtr> Parser::paramList()
{
    unordered_map<string, ASTNodePtr> result;
    result.emplace(paramItem());
    while (true)
    {
        if (ahead_[0].type() == Comma)
        {
            match(Comma);
            result.emplace(paramItem());
        }
        else
        {
            return result;
        }
    }
}

// param_item ::= Identifier ["=" param_value]
pair<string, ASTNodePtr> Parser::paramItem()
{
    auto paramName = match(Identifier);
    ASTNodePtr param;
    if (ahead_[0].type() == Assign)
    {
        match(Assign);
        param = paramValue();
    }
    else
    {
        param = make_shared<VariableNode>(paramName);
    }
    return {paramName, param};
}

// param_value ::= expr | sub_sql
ASTNodePtr Parser::paramValue()
{
    if (ahead_[0].type() == At)
    {
        return subSql();
    }
    else
    {
        return expr();
    }
}

// if_stmt ::= "@" "if" "(" bool_expr ")" sql
//            {"@" "elif" "(" bool_expr ")" sql}
//            ["@" "else" sql]
//             "@" "endif"
ASTNodePtr Parser::ifStmt()
{
    match(At);
    match(If);
    match(LParen);
    auto condition = boolExpr();
    match(RParen);
    auto ifStmt = sql();
    vector<pair<ASTNodePtr, ASTNodePtr>> elIfStmts;
    while (ahead_[0].type() == At && ahead_[1].type() == ElIf)
    {
        match(At);
        match(ElIf);
        match(LParen);
        auto elIfCondition = boolExpr();
        match(RParen);
        auto elIfStmt = sql();
        elIfStmts.emplace_back(elIfCondition, elIfStmt);
    }
    ASTNodePtr elseStmt;
    if (ahead_[0].type() == At && ahead_[1].type() == Else)
    {
        match(At);
        match(Else);
        elseStmt = sql();
    }
    match(At);
    match(EndIf);
    auto ifNode = make_shared<IfStmtNode>(condition, ifStmt, elseStmt);
    for (const auto &elIfStmt : elIfStmts)
    {
        ifNode->addElIfStmt(elIfStmt.first, elIfStmt.second);
    }
    return ifNode;
}

// bool_expr ::= term {("or"|"||") term}
ASTNodePtr Parser::boolExpr()
{
    auto root = term();
    while (true)
    {
        if (ahead_[0].type() == Or)
        {
            match(Or);
            root = make_shared<OrNode>(root, term());
        }
        else
        {
            return root;
        }
    }
}

// term ::= factor {("and"|"&&") factor}
ASTNodePtr Parser::term()
{
    auto root = factor();
    while (true)
    {
        if (ahead_[0].type() == And)
        {
            match(And);
            root = make_shared<AndNode>(root, factor());
        }
        else
        {
            return root;
        }
    }
}

// factor ::= ["!"|"not"] ("(" bool_expr ")" | comp_expr)
ASTNodePtr Parser::factor()
{
    auto isNegated = false;
    if (ahead_[0].type() == Not)
    {
        match(Not);
        isNegated = true;
    }
    if (ahead_[0].type() == LParen)
    {
        match(LParen);
        auto boolNode = boolExpr();
        match(RParen);
        if (isNegated)
        {
            return make_shared<NotNode>(boolNode);
        }
        return boolNode;
    }
    auto compNode = compExpr();
    if (isNegated)
    {
        return make_shared<NotNode>(compNode);
    }
    return compNode;
}

// comp_expr ::= expr [("=="|"!=") expr]
ASTNodePtr Parser::compExpr()
{
    auto result1 = expr();
    ASTNodePtr result2;
    if (ahead_[0].type() == EQ)
    {
        match(EQ);
        result2 = expr();
        return make_shared<EQNode>(result1, result2);
    }
    else if (ahead_[0].type() == NEQ)
    {
        match(NEQ);
        result2 = expr();
        return make_shared<NEQNode>(result1, result2);
    }
    // `param` means `param != null`
    return result1;
}

// for_loop ::= "@" "for" "("
//              (Identifier|"(" Identifier "," Identifier ")") "in" expr
//              ["," "separator" "=" String]
//              ")" sql "@" "endfor"
ASTNodePtr Parser::forLoop()
{
    match(At);
    match(For);
    match(LParen);
    string varName;
    string indexName;
    if (ahead_[0].type() == LParen)
    {
        match(LParen);
        varName = match(Identifier);
        match(Comma);
        indexName = match(Identifier);
        match(RParen);
    }
    else if (ahead_[0].type() == Identifier)
    {
        varName = match(Identifier);
    }
    match(In);
    auto collection = this->expr();
    ASTNodePtr separator{nullptr};
    if (ahead_[0].type() == Comma)
    {
        match(Comma);
        match(Separator);
        match(Assign);
        separator = make_shared<StringNode>(match(String));
    }
    match(RParen);
    auto loopBody = sql();
    match(At);
    match(EndFor);
    return make_shared<ForLoopNode>(
        varName, indexName, collection, separator, loopBody);
}

string Parser::match(TokenType type)
{
    if (ahead_[0].type() != type)
    {
        throw runtime_error("Syntax error near position " +
                            std::to_string(lexer_.position()) + ": expected " +
                            to_string(type) + ", got " +
                            to_string(ahead_[0].type()) + ".");
    }
    auto value = ahead_[0].value();
    nextToken();
    return value;
}

void Parser::nextToken()
{
    ahead_.pop_front();
    ahead_.emplace_back(lexer_.next());
}
