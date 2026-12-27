/**
 * @file AstNode.cc
 * @brief Implementations of the AST node methods, including value evaluation,
 * SQL generation and AST printing.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 */
#include "AstNode.h"
#include "Parser.h"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <cstdint>

using namespace ::std;
using namespace ::tl::sql;

bool tl::sql::toBool(const ParamItem &value)
{
    if (!value || value->isNull())
    {
        return false;
    }
    const auto &json = *value;
    if (json.isBool())
    {
        return json.asBool();
    }
    if (json.isNumeric())
    {
        return json != 0;
    }
    // string / array / object: empty means false. Note that Json::Value's
    // empty() always returns false for strings, so asString() is used.
    if (json.isString())
    {
        return !json.asString().empty();
    }
    return !json.empty();
}

string ASTNode::generateSql(const ParamList &params, RenderContext &ctx) const
{
    auto value = getValue(params, ctx);
    string result;
    if (value)
    {
        const auto &json = *value;
        if (json.isString())
        {
            result = json.asString();
        }
        else if (json.isBool())
        {
            result = json.asBool() ? "true" : "false";
        }
        else if (json.isNull())
        {
            result = "NULL";
        }
        else if (json.isNumeric())
        {
            result = json.asString();
        }
        else  // object or array
        {
            throw runtime_error(
                "Cannot interpolate a JSON " +
                string(json.isArray() ? "array" : "object") +
                " into SQL text. Pass a scalar value, or iterate it with "
                "@for.");
        }
    }
    if (nextSibling_)
    {
        result += nextSibling_->generateSql(params, ctx);
    }
    return result;
}

ParamItem VariableNode::getValue(const ParamList &params,
                                 RenderContext &) const
{
    if (params.count(name_) == 0)
    {
        return nullopt;
    }
    return params.at(name_);
}

ParamItem MemberNode::getValue(const ParamList &params,
                               RenderContext &ctx) const
{
    auto value = left_->getValue(params, ctx);
    if (value && value->isObject())
    {
        auto memberName = right_->getValue(params, ctx)->asString();
        if (value->isMember(memberName))
        {
            return (*value)[memberName];
        }
    }
    return nullopt;
}

ParamItem ArrayNode::getValue(const ParamList &params, RenderContext &ctx) const
{
    auto value = left_->getValue(params, ctx);
    if (!value || !(value->isArray() || value->isObject()))
    {
        return nullopt;
    }
    const auto &json = *value;
    auto rightValue = right_->getValue(params, ctx);
    if (json.isArray() && rightValue && rightValue->isIntegral())
    {
        auto index = rightValue->asInt64();
        if (index >= 0 && index < static_cast<Json::ArrayIndex>(json.size()))
        {
            return json[static_cast<Json::ArrayIndex>(index)];
        }
    }
    else if (json.isObject() && rightValue && rightValue->isString())
    {
        const auto &memberName = rightValue->asString();
        if (json.isMember(memberName))
        {
            return json[memberName];
        }
    }
    // An unresolved index behaves like a missing member: no value, rendered
    // as empty text (not the literal "NULL").
    return nullopt;
}

ParamItem BindExprNode::getValue(const ParamList &params,
                                 RenderContext &ctx) const
{
    auto value = expr_->getValue(params, ctx);
    // A missing operand binds an explicit NULL, like MyBatis.
    const ParamValue &bound = value ? *value : ParamValue();
    if (bound.isObject() || bound.isArray())
    {
        throw runtime_error("Cannot bind a JSON " +
                            string(bound.isArray() ? "array" : "object") +
                            " with #{...}. Pass a scalar value.");
    }
    SqlValue sqlValue;
    if (bound.isNull())
    {
        sqlValue = nullptr;
    }
    else
    {
        switch (type_)
        {
            case BindType::Auto:
                if (bound.isBool())
                {
                    sqlValue = bound.asBool();
                }
                else if (bound.isIntegral())
                {
                    // Default to int (int32), the common column width;
                    // fall back to int64 only when the value doesn't fit.
                    auto wide = bound.asInt64();
                    if (wide >= std::numeric_limits<int32_t>::min() &&
                        wide <= std::numeric_limits<int32_t>::max())
                    {
                        sqlValue = static_cast<int32_t>(wide);
                    }
                    else
                    {
                        sqlValue = wide;
                    }
                }
                else if (bound.isNumeric())
                {
                    sqlValue = bound.asDouble();
                }
                else
                {
                    sqlValue = bound.asString();
                }
                break;
            case BindType::Int16:
            {
                auto wide = bound.asInt64();
                if (wide < std::numeric_limits<int16_t>::min() ||
                    wide > std::numeric_limits<int16_t>::max())
                {
                    throw runtime_error("Value " + std::to_string(wide) +
                                        " out of range for #{...:int16}.");
                }
                sqlValue = static_cast<int16_t>(wide);
                break;
            }
            case BindType::Int32:
                sqlValue = bound.asInt();
                break;
            case BindType::Int64:
                sqlValue = bound.asInt64();
                break;
            case BindType::Double:
                sqlValue = bound.asDouble();
                break;
            case BindType::Bool:
                sqlValue = bound.asBool();
                break;
            case BindType::String:
                sqlValue = bound.asString();
                break;
        }
    }
    ctx.values.push_back(std::move(sqlValue));
    return ParamValue(ctx.dialect == Dialect::Pgsql
                          ? "$" + std::to_string(ctx.values.size())
                          : std::string("?"));
}

ParamItem SubSqlNode::getValue(const ParamList &params,
                               RenderContext &ctx) const
{
    if (!linked_)
    {
        throw logic_error("Sub-SQL '" + name_ +
                          "' was not linked before rendering.");
    }
    ParamList subParams;
    for (const auto &param : params_)
    {
        auto paramValue = param.second->getValue(params, ctx);
        if (paramValue)
        {
            subParams.emplace(param.first, *paramValue);
        }
    }
    return ParamValue(linked_->render(subParams, ctx));
}

void ASTNode::linkSubSql(const SubSqlResolver &resolve)
{
    if (nextSibling_)
    {
        nextSibling_->linkSubSql(resolve);
    }
}

void SubSqlNode::linkSubSql(const SubSqlResolver &resolve)
{
    linked_ = resolve(name_);
    for (const auto &param : params_)
    {
        param.second->linkSubSql(resolve);
    }
    ASTNode::linkSubSql(resolve);
}

void IfStmtNode::linkSubSql(const SubSqlResolver &resolve)
{
    ifStmt_->linkSubSql(resolve);
    for (const auto &elif : elIfStmts_)
    {
        elif.second->linkSubSql(resolve);
    }
    if (elseStmt_)
    {
        elseStmt_->linkSubSql(resolve);
    }
    ASTNode::linkSubSql(resolve);
}

void ForLoopNode::linkSubSql(const SubSqlResolver &resolve)
{
    loopBody_->linkSubSql(resolve);
    ASTNode::linkSubSql(resolve);
}

ParamItem AndNode::getValue(const ParamList &params, RenderContext &ctx) const
{
    if (!toBool(left_->getValue(params, ctx)))
    {
        return ParamValue(false);
    }
    return ParamValue(toBool(right_->getValue(params, ctx)));
}

ParamItem OrNode::getValue(const ParamList &params, RenderContext &ctx) const
{
    if (toBool(left_->getValue(params, ctx)))
    {
        return ParamValue(true);
    }
    return ParamValue(toBool(right_->getValue(params, ctx)));
}

inline bool isNullSemantic(const ParamItem &opt)
{
    return !opt || opt->isNull();
}

ParamItem EQNode::getValue(const ParamList &params, RenderContext &ctx) const
{
    auto leftValue = left_->getValue(params, ctx);
    auto rightValue = right_->getValue(params, ctx);

    bool leftNull = isNullSemantic(leftValue);
    bool rightNull = isNullSemantic(rightValue);

    if (leftNull || rightNull)
    {
        return ParamValue(leftNull && rightNull);
    }

    return ParamValue(*leftValue == *rightValue);
}

ParamItem NEQNode::getValue(const ParamList &params, RenderContext &ctx) const
{
    auto leftValue = left_->getValue(params, ctx);
    auto rightValue = right_->getValue(params, ctx);

    bool leftNull = isNullSemantic(leftValue);
    bool rightNull = isNullSemantic(rightValue);

    if (leftNull || rightNull)
    {
        return ParamValue(!(leftNull && rightNull));
    }

    return ParamValue(*leftValue != *rightValue);
}

ParamItem IfStmtNode::getValue(const ParamList &params,
                               RenderContext &ctx) const
{
    auto condition = condition_->getValue(params, ctx);
    if (toBool(condition))
    {
        return ifStmt_->generateSql(params, ctx);
    }
    for (const auto &elseIfStmt : elIfStmts_)
    {
        auto elseIfCondition = elseIfStmt.first->getValue(params, ctx);
        if (toBool(elseIfCondition))
        {
            return elseIfStmt.second->generateSql(params, ctx);
        }
    }
    if (elseStmt_)
    {
        return elseStmt_->generateSql(params, ctx);
    }
    return nullopt;
}

ParamItem ForLoopNode::getValue(const ParamList &params,
                                RenderContext &ctx) const
{
    auto newParams = params;
    auto collection = collection_->getValue(params, ctx);
    Json::Value collectionJson;
    if (collection)
    {
        if (!collection->isNull() && !collection->isArray() &&
            !collection->isObject())
        {
            throw runtime_error(
                "For-loop collection must be a JSON array or object.");
        }
        collectionJson = *collection;
    }
    auto separator = separator_ ? separator_->getValue(params, ctx) : nullopt;
    auto separatorStr = separator ? separator->asString() : "";

    auto setParamAndIndex = [this](ParamList &newParams,
                                   const Json::Value &collectionJson,
                                   const auto &index) {
        newParams[valueName_] = collectionJson[index];
        if (!indexName_.empty())
        {
            newParams[indexName_] = index;
        }
    };
    std::string result;
    auto appendResult =
        [this, &result, &separatorStr, &ctx](const ParamList &params,
                                             const Json::Value &collectionJson,
                                             const int i) {
            result += loopBody_->generateSql(params, ctx);
            if (static_cast<size_t>(i) + 1 != collectionJson.size())
            {
                result += separatorStr;
            }
        };
    if (collectionJson.isArray())
    {
        for (int i = 0; static_cast<size_t>(i) < collectionJson.size(); ++i)
        {
            setParamAndIndex(newParams, collectionJson, i);
            appendResult(newParams, collectionJson, i);
        }
    }
    else if (collectionJson.isObject())
    {
        auto memberNames = collectionJson.getMemberNames();
        for (int i = 0; static_cast<size_t>(i) < memberNames.size(); ++i)
        {
            setParamAndIndex(newParams, collectionJson, memberNames[i]);
            appendResult(newParams, collectionJson, i);
        }
    }
    return result;
}

void ASTNode::print(vector<int> &indentFlags, bool isFirstLevel) const
{
    if (isFirstLevel)
    {
        indentFlags.back() = !!nextSibling_;
    }
    printIndent(indentFlags);
    printInner(indentFlags);
    if (nextSibling_)
    {
        nextSibling_->print(indentFlags, true);
    }
}

void ASTNode::printIndent(vector<int> &indentFlags) const
{
    for (int i = 0; i < indentFlags.size(); ++i)
    {
        const auto &flag = indentFlags[i];
        if (flag == 0)
        {
            if (i + 1 == indentFlags.size())
            {
                cout << "└── ";
            }
            else
            {
                cout << "    ";
            }
        }
        else if (flag == 1)
        {
            if (i + 1 == indentFlags.size())
            {
                cout << "├── ";
            }
            else
            {
                cout << "│   ";
            }
        }
    }
}

void NormalTextNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;46m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
            "(value: "
            "\033[38;5;46m"
            "\""
         << text_
         << "\""
            "\033[0m"
            ")"
         << endl;
}

void NumberNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;202m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
            "(value: "
            "\033[38;5;202m"
         << value_
         << "\033[0m"
            ")"
         << endl;
}

void StringNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;46m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
            "(value: "
            "\033[38;5;46m"
            "\""
         << value_
         << "\""
            "\033[0m"
            ")"
         << endl;
}

void NullNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;196m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
         << endl;
}

void VariableNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;105m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
            "(name: "
            "\033[38;5;105m"
         << name_
         << "\033[0m"
            ")"
         << endl;
}

void BinaryOpNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;202m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
         << endl;

    indentFlags.emplace_back(1);
    left_->print(indentFlags);

    indentFlags.back() = 0;
    right_->print(indentFlags);
}

void SubSqlNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;226m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
            "(name: "
            "\033[38;5;226m"
         << name_
         << "\033[0m"
            ")"
         << endl;

    if (params_.size() > 0)
    {
        indentFlags.emplace_back(0);
        printIndent(indentFlags);
        cout << "\033[38;5;208m"
                "[Parameters]"
                "\033[0m"
             << endl;

        indentFlags.emplace_back(
            1);  // This value will be overwitten, set at will.
        size_t i = 0;
        for (const auto &pair : params_)
        {
            indentFlags.back() = i + 1 < params_.size();
            printIndent(indentFlags);
            cout << "\033[38;5;201m"
                    "["
                 << pair.first
                 << "]"
                    "\033[0m"
                 << endl;

            indentFlags.emplace_back(0);
            pair.second->print(indentFlags);

            ++i;
            indentFlags.resize(indentFlags.size() - 1);
        }
    }
}

void NotNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;202m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
         << endl;
    indentFlags.emplace_back(1);
    left_->print(indentFlags);
}

void BindExprNode::printInner(vector<int> indentFlags) const
{
    cout << "\033[38;5;208m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
         << endl;
    indentFlags.emplace_back(1);
    expr_->print(indentFlags);
}

void IfStmtNode::printInner(vector<int> indentFlags) const
{
    // [IfStatementNode]
    cout << "\033[38;5;224m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
         << endl;

    // [if_condition]
    indentFlags.emplace_back(1);
    printIndent(indentFlags);
    cout << "\033[38;5;121m"
            "[if_condition]"
            "\033[0m"
         << endl;
    indentFlags.emplace_back(0);
    condition_->print(indentFlags);

    // [if_statement]
    indentFlags.resize(indentFlags.size() - 1);
    printIndent(indentFlags);
    cout << "\033[38;5;203m"
            "[if_statement]"
            "\033[0m"
         << endl;
    indentFlags.emplace_back(0);
    ifStmt_->print(indentFlags, true);

    indentFlags.resize(indentFlags.size() - 1);
    size_t i = 0;
    for (const auto &pair : elIfStmts_)
    {
        // [else_if_condition]
        printIndent(indentFlags);
        cout << "\033[38;5;121m"
                "[else_if_condition]"
                "\033[0m"
             << endl;
        indentFlags.emplace_back(elseStmt_ && i + 1 < elIfStmts_.size());
        pair.first->print(indentFlags);

        // [else_if_statement]
        indentFlags.resize(indentFlags.size() - 1);
        printIndent(indentFlags);
        cout << "\033[38;5;203m"
                "[else_if_statement]"
                "\033[0m"
             << endl;
        indentFlags.emplace_back(elseStmt_ && i + 1 < elIfStmts_.size());
        pair.second->print(indentFlags, true);

        ++i;
        indentFlags.resize(indentFlags.size() - 1);
    }
    // [else_statement]
    if (elseStmt_)
    {
        indentFlags.resize(indentFlags.size() - 1);
        indentFlags.emplace_back(0);
        printIndent(indentFlags);
        cout << "\033[38;5;203m"
                "[else_statement]"
                "\033[0m"
             << endl;
        indentFlags.emplace_back(0);
        elseStmt_->print(indentFlags, true);
    }
}

void ForLoopNode::printInner(vector<int> indentFlags) const
{
    // [ForLoopNode]
    cout << "\033[38;5;218m"
            "["
         << nodeName()
         << "]"
            "\033[0m"
         << endl;

    // [parameters]
    indentFlags.emplace_back(1);
    printIndent(indentFlags);
    cout << "\033[38;5;123m"
            "[parameters]"
            "\033[0m"
         << endl;

    // [variable_declaration]
    indentFlags.emplace_back(1);
    printIndent(indentFlags);
    cout << "\033[38;5;34m"
            "[variable_declaration]"
            "\033[0m"
         << endl;

    // [item]
    indentFlags.emplace_back(indexName_.empty() ? 0 : 1);
    printIndent(indentFlags);
    cout << "\033[38;5;155m"
            "[item]"
            "\033[0m"
            "(name: "
            "\033[38;5;155m"
         << valueName_
         << "\033[0m"
            ")"
         << endl;

    // [index]
    if (!indexName_.empty())
    {
        indentFlags.back() = 0;
        printIndent(indentFlags);
        cout << "\033[38;5;155m"
                "[index]"
                "\033[0m"
                "(name: "
                "\033[38;5;155m"
             << indexName_
             << "\033[0m"
                ")"
             << endl;
    }

    // [collection]
    indentFlags.resize(indentFlags.size() - 1);
    indentFlags.back() = separator_ ? 1 : 0;
    printIndent(indentFlags);
    cout << "\033[38;5;34m"
            "[collection]"
            "\033[0m"
         << endl;
    indentFlags.emplace_back(0);
    collection_->print(indentFlags);

    // [separator]
    if (separator_)
    {
        indentFlags.resize(indentFlags.size() - 1);
        indentFlags.back() = 0;
        printIndent(indentFlags);
        cout << "\033[38;5;34m"
                "[separator]"
                "\033[0m"
             << endl;

        indentFlags.emplace_back(0);
        separator_->print(indentFlags);
    }

    // [loop_body]
    indentFlags.resize(indentFlags.size() - 2);
    indentFlags.back() = 0;
    printIndent(indentFlags);
    cout << "\033[38;5;123m"
            "[loop_body]"
            "\033[0m"
         << endl;

    indentFlags.emplace_back(0);
    loopBody_->print(indentFlags, true);
}
