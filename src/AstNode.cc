/**
 * @file AstNode.cc
 * @brief Implementations of the AST node methods, including value evaluation,
 * SQL generation and AST printing.
 *
 * @author tanglong3bf
 * @date 2026-12-25
 * @version 0.6.6
 */
#include "AstNode.h"
#include <trantor/utils/Logger.h>
#include <iostream>

using namespace ::std;
using namespace ::tl::sql;

bool tl::sql::toBool(const ParamItem &value)
{
    if (!value)
    {
        return false;
    }
    if (holds_alternative<int32_t>(*value))
    {
        return get<int32_t>(*value) != 0;
    }
    else if (holds_alternative<string>(*value))
    {
        return get<string>(*value) != "";
    }
    else  // Json::Value
    {
        auto json = get<Json::Value>(*value);
        if (json.isNull() || json.isBool() && !json.asBool())
        {
            return false;
        }
    }
    return true;
}

string ASTNode::generateSql(const ParamList &params) const
{
    auto value = getValue(params);
    string result;
    if (value)
    {
        if (holds_alternative<string>(*value))
        {
            result = get<string>(*value);
        }
        else if (holds_alternative<int32_t>(*value))
        {
            result = std::to_string(get<int32_t>(*value));
        }
        else  // Json::Value
        {
            auto json = get<Json::Value>(*value);
            if (json.isBool())
            {
                result = json.asBool() ? "true" : "false";
            }
            else if (json.isNull())
            {
                result = "NULL";
            }
            else
            {
                LOG_WARN << "Json::Value(type: " << json.type()
                         << ") is not supported to be converted to string";
            }
        }
    }
    if (nextSibling_)
    {
        result += nextSibling_->generateSql(params);
    }
    return result;
}

ParamItem VariableNode::getValue(const ParamList &params) const
{
    if (params.count(name_) == 0)
    {
        return nullopt;
    }
    auto value = params.at(name_);
    if (holds_alternative<int32_t>(value))
    {
        return get<int32_t>(value);
    }
    else if (holds_alternative<string>(value))
    {
        return get<string>(value);
    }
    else  // Json::Value
    {
        return get<Json::Value>(value);
    }
}

ParamItem MemberNode::getValue(const ParamList &params) const
{
    auto value = left_->getValue(params);
    if (value && holds_alternative<Json::Value>(*value))
    {
        auto json = get<Json::Value>(*value);
        auto memberName = get<string>(*right_->getValue());
        if (json.isObject() && json.isMember(memberName))
        {
            auto result = json[memberName];
            if (result.isInt())
            {
                return result.asInt();
            }
            else if (result.isString())
            {
                return result.asString();
            }
            else  // object or array
            {
                return result;
            }
        }
    }
    return nullopt;
}

ParamItem ArrayNode::getValue(const ParamList &params) const
{
    auto value = left_->getValue(params);
    if (value && holds_alternative<Json::Value>(*value))
    {
        auto json = get<Json::Value>(*value);
        Json::Value result;
        auto rightValue = right_->getValue(params);
        if (rightValue && holds_alternative<int32_t>(*rightValue))
        {
            auto index = get<int32_t>(*rightValue);
            if (json.isArray() && index >= 0 &&
                index < static_cast<int>(json.size()))
            {
                result = json[index];
            }
        }
        else if (rightValue && holds_alternative<string>(*rightValue))
        {
            auto memberName = get<string>(*rightValue);
            if (json.isObject() && json.isMember(memberName))
            {
                result = json[memberName];
            }
        }
        if (result.isInt())
        {
            return result.asInt();
        }
        else if (result.isString())
        {
            return result.asString();
        }
        else  // object or array
        {
            return result;
        }
    }
    return nullopt;
}

ParamItem SubSqlNode::getValue(const ParamList &params) const
{
    ParamList subParams;
    for (const auto &param : params_)
    {
        auto paramValue = param.second->getValue(params);
        if (paramValue)
        {
            subParams.emplace(param.first, *paramValue);
        }
    }
    return subSqlGetter_(name_, subParams);
}

ParamItem AndNode::getValue(const ParamList &params) const
{
    auto leftValue = left_->getValue(params);
    auto rightValue = right_->getValue(params);
    if (!toBool(leftValue))
    {
        return 0;  // false
    }
    return toBool(rightValue);
}

ParamItem OrNode::getValue(const ParamList &params) const
{
    auto leftValue = left_->getValue(params);
    auto rightValue = right_->getValue(params);
    if (toBool(leftValue))
    {
        return 1;  // true
    }
    return toBool(rightValue);
}

inline bool isNullSemantic(const ParamItem &opt)
{
    if (!opt)
    {
        return true;
    }
    if (std::holds_alternative<Json::Value>(*opt))
    {
        const auto &jv = std::get<Json::Value>(*opt);
        return jv.isNull();
    }
    return false;
}

inline bool variantEqual(const ParamItem::value_type &a,
                         const ParamItem::value_type &b)
{
    if (std::holds_alternative<Json::Value>(a) &&
        std::holds_alternative<Json::Value>(b))
    {
        const auto &ja = std::get<Json::Value>(a);
        const auto &jb = std::get<Json::Value>(b);
        if (ja.isNull() && jb.isNull())
        {
            return true;
        }
        return ja == jb;
    }
    else if ((std::holds_alternative<Json::Value>(a) &&
              std::get<Json::Value>(a).isNull()) ||
             (std::holds_alternative<Json::Value>(b) &&
              std::get<Json::Value>(b).isNull()))
    {
        return false;
    }
    else if (std::holds_alternative<int32_t>(a) &&
             std::holds_alternative<int32_t>(b))
    {
        return std::get<int32_t>(a) == std::get<int32_t>(b);
    }
    else if (std::holds_alternative<std::string>(a) &&
             std::holds_alternative<std::string>(b))
    {
        return std::get<std::string>(a) == std::get<std::string>(b);
    }
    else if (std::holds_alternative<Json::Value>(a) &&
             std::holds_alternative<Json::Value>(b))
    {
        return std::get<Json::Value>(a) == std::get<Json::Value>(b);
    }

    return false;
}

ParamItem EQNode::getValue(const ParamList &params) const
{
    auto leftValue = left_->getValue(params);
    auto rightValue = right_->getValue(params);

    bool leftNull = isNullSemantic(leftValue);
    bool rightNull = isNullSemantic(rightValue);

    if (leftNull && rightNull)
    {
        return 1;  // true
    }
    if (leftNull || rightNull)
    {
        return 0;  // false
    }

    return variantEqual(*leftValue, *rightValue) ? 1 : 0;
}

ParamItem NEQNode::getValue(const ParamList &params) const
{
    auto leftValue = left_->getValue(params);
    auto rightValue = right_->getValue(params);

    bool leftNull = isNullSemantic(leftValue);
    bool rightNull = isNullSemantic(rightValue);

    if (leftNull && rightNull)
    {
        return 0;  // false
    }

    if (leftNull || rightNull)
    {
        return 1;  // true
    }

    return variantEqual(*leftValue, *rightValue) ? 0 : 1;
}

ParamItem IfStmtNode::getValue(const ParamList &params) const
{
    auto condition = condition_->getValue(params);
    if (toBool(condition))
    {
        return ifStmt_->generateSql(params);
    }
    for (const auto &elseIfStmt : elIfStmts_)
    {
        auto elseIfCondition = elseIfStmt.first->getValue(params);
        if (toBool(elseIfCondition))
        {
            return elseIfStmt.second->generateSql(params);
        }
    }
    if (elseStmt_)
    {
        return elseStmt_->generateSql(params);
    }
    return nullopt;
}

ParamItem ForLoopNode::getValue(const ParamList &params) const
{
    auto newParams = params;
    auto collection = collection_->getValue(params);
    Json::Value collectionJson;
    if (collection)
    {
        if (!holds_alternative<Json::Value>(*collection))
        {
            throw runtime_error(
                "For-loop collection must be a JSON array or object.");
        }
        collectionJson = get<Json::Value>(*collection);
    }
    auto separator = separator_ ? separator_->getValue(params) : nullopt;
    auto separatorStr = separator ? std::get<std::string>(*separator) : "";

    auto setParamAndIndex = [this](ParamList &newParams,
                                   const Json::Value &collectionJson,
                                   const auto &index) {
        const auto &valueJson = collectionJson[index];
        if (valueJson.isInt())
        {
            newParams.erase(valueName_);
            newParams.emplace(valueName_, valueJson.asInt());
        }
        else if (valueJson.isString())
        {
            newParams.erase(valueName_);
            newParams.emplace(valueName_, valueJson.asString());
        }
        else
        {
            newParams.erase(valueName_);
            newParams.emplace(valueName_, valueJson);
        }
        if (!indexName_.empty())
        {
            newParams.erase(indexName_);
            newParams.emplace(indexName_, index);
        }
    };
    std::string result;
    auto appendResult =
        [this, &result, &separatorStr](const ParamList &params,
                                       const Json::Value &collectionJson,
                                       const int i) {
            result += loopBody_->generateSql(params);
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

        indentFlags.emplace_back(1);  // 此值会被覆盖，随意设置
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
