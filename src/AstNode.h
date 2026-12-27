/**
 * @file AstNode.h
 * @brief Definitions of all node classes in the Abstract Syntax Tree (AST)
 * used by the SQL generator.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 */
#pragma once

#include "Param.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace tl::sql
{

class Parser;

/// Resolves a sub-SQL name to the linked Parser of the target template.
/// Throws std::runtime_error if the name cannot be resolved.
using SubSqlResolver = std::function<const Parser *(const std::string &)>;

/**
 * @class ASTNode
 *
 * @brief Base class for all nodes in the Abstract Syntax Tree (AST).
 *
 * ASTNode serves as an abstract base class for all node types in the AST.
 * It provides common functionality such as setting a next sibling node and
 * generating SQL. The class also defines an interface for getting the value of
 * the node and printing it.
 *
 * @date 2026-12-26
 * @since 0.5.2
 */
class ASTNode
{
  public:
    ASTNode() = default;

    virtual ~ASTNode() = default;

  public:
    /**
     * @brief Sets the next sibling node.
     *
     * This method allows setting the next sibling node in the AST, enabling
     * traversal of siblings.
     *
     * @param nextSibling A shared pointer to the next sibling ASTNode.
     *
     * @since 0.0.1
     */
    void setNextSibling(std::shared_ptr<ASTNode> nextSibling)
    {
        nextSibling_ = nextSibling;
    }

    /**
     * @brief Generates SQL based on the node and its parameters.
     *
     * This method generates an SQL string based on the node's type and the
     * provided parameters.
     *
     * @param params A list of parameters to be used in SQL generation.
     * @param ctx The render context that collects bound values in output
     * order.
     * @return std::string The generated SQL string.
     * @throws std::runtime_error if a JSON object or array is interpolated
     *         into the SQL text.
     *
     * @date 2026-12-27
     * @since 0.0.1
     */
    std::string generateSql(const ParamList &params, RenderContext &ctx) const;

    /**
     * @brief Gets the value of the node.
     *
     * This method returns the value of the node.
     *
     * @param params A list of parameters that may affect the node's value.
     * @param ctx The render context that collects bound values in output
     * order.
     * @return ParamItem The value of the node.
     *
     * @since 0.0.1
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const = 0;

    /**
     * @brief Links sub-SQL references in this node subtree to their Parsers.
     *
     * The default implementation only walks the sibling chain. Nodes that own
     * statement subtrees (if/for/sub-SQL parameters) override this to recurse
     * into them. Must be called once after the whole template table exists.
     *
     * @param resolve Maps a sub-SQL name to the target Parser.
     *
     * @date 2026-12-26
     * @since 0.7.1
     */
    virtual void linkSubSql(const SubSqlResolver &resolve);

    /**
     * @brief Print the current node and its sibling nodes
     *
     * @param indentFlags
     * Indentation flags indicating whether there is a next sibling node at each
     * level. 0 indicates no next sibling node at the specified level, 1
     * indicates there is. These flags are passed to printIndent.
     * @param isFirstLevel Whether the node is at the first level
     * @date 2025-02-15
     * @since 0.6.4
     */
    void print(std::vector<int> &indentFlags, bool isFirstLevel = false) const;

    /**
     * @brief Print the information of the current node
     *
     * @date 2025-02-15
     * @since 0.6.4
     */
    virtual void printInner(std::vector<int> indentFlags) const = 0;

    /**
     * @brief
     * Print indentation based on whether there is a next sibling node and
     * whether it is the last level
     *
     * @date 2025-02-15
     * @since 0.6.4
     */
    void printIndent(std::vector<int> &indentFlags) const;

    /**
     * @brief Return the name of the current node
     *
     * @date 2025-02-15
     * @since 0.6.4
     */
    virtual std::string nodeName() const = 0;

  protected:
    std::shared_ptr<ASTNode>
        nextSibling_;  ///< Pointer to the next sibling node in the AST.
};

using ASTNodePtr = std::shared_ptr<ASTNode>;

/**
 * @class NormalTextNode
 *
 * @brief Represents a normal text node in the AST.
 *
 * NormalTextNode is a concrete class representing a node that contains plain
 * text. It overrides the getValue method to return the text as a ParamItem.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class NormalTextNode : public ASTNode
{
  public:
    NormalTextNode(const std::string &text) : ASTNode(), text_(text)
    {
    }

    virtual ~NormalTextNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * @return ParamItem The text content of the node.
     */
    virtual ParamItem getValue(const ParamList &, RenderContext &) const override
    {
        return ParamValue(text_);
    }

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "NormalTextNode";
    }

  private:
    std::string text_;  ///< The text content of the node.
};

/**
 * @class NumberNode
 *
 * @brief Represents a number node in the AST.
 *
 * NumberNode is a concrete class representing a node that contains an integer
 * value. It overrides the getValue method to return the number as a ParamItem.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class NumberNode : public ASTNode
{
  public:
    NumberNode(int32_t value) : ASTNode(), value_(value)
    {
    }

    virtual ~NumberNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * @return ParamItem The integer value of the node.
     */
    virtual ParamItem getValue(const ParamList &, RenderContext &) const override
    {
        return ParamValue(value_);
    }

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "NumberNode";
    }

  private:
    int32_t value_;  ///< The integer value of the node.
};

/**
 * @class StringNode
 *
 * @brief Represents a string node in the AST.
 *
 * StringNode is a concrete class representing a node that contains a string
 * value. It overrides the getValue method to return the string as a ParamItem.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class StringNode : public ASTNode
{
  public:
    StringNode(const std::string &value) : ASTNode(), value_(value)
    {
    }

    virtual ~StringNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * @return ParamItem The string value of the node.
     */
    virtual ParamItem getValue(const ParamList &, RenderContext &) const override
    {
        return ParamValue(value_);
    }

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "StringNode";
    }

  private:
    std::string value_;  ///< The string value of the node.
};

/**
 * @class NullNode
 *
 * @brief Represents a null node in the AST.
 *
 * NullNode is a concrete class representing a node that contains a null value.
 * It overrides the getValue method to return std::nullopt, indicating no value.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class NullNode : public ASTNode
{
  public:
    NullNode() : ASTNode()
    {
    }

    virtual ~NullNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * @return ParamItem std::nullopt, indicating no value.
     */
    virtual ParamItem getValue(const ParamList &, RenderContext &) const override
    {
        return std::nullopt;
    }

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "NullNode";
    }
};

/**
 * @enum BindType
 * @brief The value type an #{} annotation requests for binding, written as
 * #{expr:int16} / #{expr:int} / #{expr:int64} / #{expr:double} /
 * #{expr:bool} / #{expr:string}. BindType::Auto (no annotation) derives the
 * type from the JSON value, binding integers as int32 unless the value
 * exceeds its range. The annotation exists because PostgreSQL binary
 * binding needs the value width to match the column type, which only the
 * template author knows.
 *
 * @date 2026-12-27
 * @since 0.8.0
 */
enum class BindType
{
    Auto,   ///< Derive from the JSON value type (integers: int32 default).
    Int16,  ///< Bind as smallint (matches PostgreSQL int2).
    Int32,  ///< Bind as int (matches PostgreSQL int4).
    Int64,  ///< Bind as bigint (matches PostgreSQL int8).
    Double, ///< Bind as double precision.
    Bool,   ///< Bind as boolean.
    String  ///< Bind as text.
};

/**
 * @class BindExprNode
 *
 * @brief Represents a #{} bind expression node in the AST.
 *
 * It evaluates its operand and appends the value to the render context
 * instead of interpolating it, returning the placeholder text that takes the
 * value's place in the statement.
 *
 * @date 2026-12-27
 * @since 0.8.0
 */
class BindExprNode : public ASTNode
{
  public:
    BindExprNode(const ASTNodePtr &expr, BindType type = BindType::Auto)
        : expr_(expr), type_(type)
    {
    }

    virtual ~BindExprNode() = default;

  public:
    /**
     * @brief Binds the operand's value and returns the placeholder text.
     *
     * @param params A list of parameters used to resolve the operand.
     * @param ctx The render context that collects bound values in output
     * order.
     * @return ParamItem "?" for Dialect::Mysql, "$n" for Dialect::Pgsql.
     * @throws std::runtime_error when the operand evaluates to a JSON object
     *         or array, or cannot convert to the annotated bind type.
     */
    virtual ParamItem getValue(const ParamList &params,
                               RenderContext &ctx) const override;

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "BindExprNode";
    }

  private:
    ASTNodePtr expr_;  ///< The expression whose value is bound.
    BindType type_;    ///< Requested bind type (Auto = from JSON type).
};

/**
 * @class VariableNode
 *
 * @brief Represents a variable node in the AST.
 *
 * VariableNode is a concrete class representing a node that contains a variable
 * name. It overrides the getValue method to retrieve the variable's value from
 * the provided parameter list.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class VariableNode : public ASTNode
{
  public:
    VariableNode(const std::string &name) : ASTNode(), name_(name)
    {
    }

    virtual ~VariableNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method retrieves the value of the variable from the provided
     * parameter list. If the variable is not found, it returns std::nullopt.
     *
     * @param params A list of parameters containing variable names and their
     * values.
     * @param ctx The render context of the current rendering.
     * @return ParamItem The value of the variable, or std::nullopt if not
     * found.
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "VariableNode";
    }

  private:
    std::string name_;  ///< The name of the variable.
};

/**
 * @class BinaryOpNode
 *
 * @brief Represents a binary operation node in the AST.
 *
 * BinaryOpNode is an abstract class representing a node that contains two
 * operands. It provides common functionality for binary operations, but the
 * specific operation is determined by derived classes.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class BinaryOpNode : public ASTNode
{
  public:
    BinaryOpNode(const ASTNodePtr &left, const ASTNodePtr &right)
        : ASTNode(), left_(left), right_(right)
    {
    }

    virtual ~BinaryOpNode() = default;

    virtual void printInner(std::vector<int> indentFlags) const override;

  protected:
    ASTNodePtr left_;   ///< The left operand node.
    ASTNodePtr right_;  ///< The right operand node.
};

/**
 * @class LogicalOpCode
 *
 * @brief Represents a logical operation node in the AST.
 *
 * LogicalOpCode is an abstract class representing a node that contains a
 * logical operation. It inherits from BinaryOpNode and provides common
 * functionality for logical operations.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class LogicalOpCode : public BinaryOpNode
{
  public:
    LogicalOpCode(const ASTNodePtr &left, const ASTNodePtr &right)
        : BinaryOpNode(left, right)
    {
    }

    virtual ~LogicalOpCode() = default;
};

/**
 * @class MemberNode
 *
 * @brief Represents a member access node in the AST.
 *
 * MemberNode is a concrete class representing a node that accesses a member of
 * an object. It overrides the getValue method to retrieve the member's value.
 *
 * @date 2025-02-11
 * @since 0.5.2
 */
class MemberNode : public BinaryOpNode
{
  public:
    MemberNode(const ASTNodePtr &object, const ASTNodePtr &member)
        : BinaryOpNode(object, member)
    {
    }

    virtual ~MemberNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method retrieves the value of the member from the object.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the object or member).
     * @param ctx The render context of the current rendering.
     * @return ParamItem The value of the member.
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual std::string nodeName() const override
    {
        return "MemberNode";
    }
};

/**
 * @class ArrayNode
 *
 * @brief Represents an array access node in the AST.
 *
 * ArrayNode is a concrete class representing a node that accesses an element of
 * an array. It overrides the getValue method to retrieve the element's value.
 * An unresolved index yields a JSON null instead of an error since 0.7.0.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
class ArrayNode : public BinaryOpNode
{
  public:
    ArrayNode(const ASTNodePtr &array, const ASTNodePtr &index)
        : BinaryOpNode(array, index)
    {
    }

    virtual ~ArrayNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method retrieves the value of the element at the specified index in
     * the array.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the array or index).
     * @param ctx The render context of the current rendering.
     * @return ParamItem The value of the array element.
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual std::string nodeName() const override
    {
        return "ArrayNode";
    }
};

/**
 * @class SubSqlNode
 *
 * @brief Represents a sub-SQL node in the AST.
 *
 * SubSqlNode is a concrete class representing a node that contains a sub-SQL
 * query. The target template is resolved by name only once, during the
 * linkSubSql pass of SqlGenerator::buildParsers, and rendered directly through
 * the linked Parser afterwards.
 *
 * @date 2026-12-26
 * @since 0.5.2
 */
class SubSqlNode : public ASTNode
{
  public:
    SubSqlNode(const std::string &name,
               const std::unordered_map<std::string, ASTNodePtr> &params = {})
        : ASTNode(), name_(name), params_(params)
    {
    }

    virtual ~SubSqlNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method renders the linked sub-SQL template with the evaluated
     * parameters.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the sub-SQL query).
     * @param ctx The render context that also collects values bound by the
     * sub-SQL body.
     * @return ParamItem The sub-SQL query as a string.
     * @throws std::logic_error if the node was not linked before rendering.
     *
     * @date 2026-12-26
     * @since 0.5.2
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    /**
     * @brief Binds this node (and nested sub-SQL parameters) to target
     * Parsers.
     *
     * @date 2026-12-26
     * @since 0.7.1
     */
    virtual void linkSubSql(const SubSqlResolver &resolve) override;

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "SubSqlNode";
    }

  private:
    std::string name_;  ///< The name of the sub-SQL query.
    const Parser
        *linked_{nullptr};  ///< The linked Parser of the target template, set
                            ///< once by linkSubSql; nullptr until then.
    std::unordered_map<std::string, ASTNodePtr>
        params_;  ///< Map of parameter names and their corresponding ASTNodePtr
                  ///< values.
};

/**
 * @brief Represents a NOT logical operation node in the AST.
 *
 * NotNode is a concrete class representing a node that performs a NOT operation
 * on a single operand. It overrides the getValue method to return the boolean
 * negation of the operand's value.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
class NotNode : public LogicalOpCode
{
  public:
    NotNode(const ASTNodePtr &node) : LogicalOpCode(node, nullptr)
    {
    }

    virtual ~NotNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method returns the boolean negation of the operand's value.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the operand).
     * @param ctx The render context of the current rendering.
     * @return ParamItem a JSON bool: true if the operand's value is false,
     * false otherwise (an int 1/0 before 0.7.0).
     *
     * @see toBool
     */
    virtual ParamItem getValue(const ParamList &params,
                               RenderContext &ctx) const override
    {
        return ParamValue(!toBool(left_->getValue(params, ctx)));
    }

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "NotNode";
    }
};

/**
 * @brief Represents an AND logical operation node in the AST.
 *
 * AndNode is a concrete class representing a node that performs an AND
 * operation on two operands. It overrides the getValue method to return the
 * logical AND of the operands' values. Evaluation is short-circuited.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
class AndNode : public LogicalOpCode
{
  public:
    AndNode(const ASTNodePtr &left, const ASTNodePtr &right)
        : LogicalOpCode(left, right)
    {
    }

    virtual ~AndNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method returns the logical AND of the operands' values, using
     * toBool for truthiness. The right operand is not evaluated when the
     * left one is already false.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the operands).
     * @param ctx The render context of the current rendering.
     * @return ParamItem a JSON bool: true if both operands' values are true,
     * false otherwise (an int 1/0 before 0.7.0).
     *
     * @see toBool
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual std::string nodeName() const override
    {
        return "AndNode";
    }
};

/**
 * @brief Represents an OR logical operation node in the AST.
 *
 * OrNode is a concrete class representing a node that performs an OR operation
 * on two operands. It overrides the getValue method to return the logical OR of
 * the operands' values. Evaluation is short-circuited.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
class OrNode : public LogicalOpCode
{
  public:
    OrNode(const ASTNodePtr &left, const ASTNodePtr &right)
        : LogicalOpCode(left, right)
    {
    }

    virtual ~OrNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method returns the logical OR of the operands' values, using
     * toBool for truthiness. The right operand is not evaluated when the
     * left one is already true.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the operands).
     * @param ctx The render context of the current rendering.
     * @return ParamItem a JSON bool: true if at least one operand's value is
     * true, false otherwise (an int 1/0 before 0.7.0).
     *
     * @see toBool
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual std::string nodeName() const override
    {
        return "OrNode";
    }
};

/**
 * @brief Represents an equality comparison node in the AST.
 *
 * EQNode is a concrete class representing a node that performs an equality
 * comparison between two operands. It overrides the getValue method to return
 * the result of the comparison.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
class EQNode : public BinaryOpNode
{
  public:
    EQNode(const ASTNodePtr &left, const ASTNodePtr &right)
        : BinaryOpNode(left, right)
    {
    }

    virtual ~EQNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method returns the result of the equality comparison between the
     * operands' values.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the operands).
     * @param ctx The render context of the current rendering.
     * @return ParamItem a JSON bool: true if the operands are equal, false
     * otherwise (an int 1/0 before 0.7.0). Numeric values compare equal across
     * int/double representations.
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual std::string nodeName() const override
    {
        return "EQNode";
    }
};

/**
 * @brief Represents a not-equality comparison node in the AST.
 *
 * NEQNode is a concrete class representing a node that performs a not-equality
 * comparison between two operands. It overrides the getValue method to return
 * the result of the comparison.
 *
 * @date 2026-12-25
 * @since 0.5.2
 */
class NEQNode : public BinaryOpNode
{
  public:
    NEQNode(const ASTNodePtr &left, const ASTNodePtr &right)
        : BinaryOpNode(left, right)
    {
    }

    virtual ~NEQNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method returns the result of the not-equality comparison between the
     * operands' values.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the operands).
     * @param ctx The render context of the current rendering.
     * @return ParamItem a JSON bool: true if the operands are not equal, false
     * otherwise (an int 1/0 before 0.7.0). Numeric values compare equal across
     * int/double representations.
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual std::string nodeName() const override
    {
        return "NEQNode";
    }
};

/**
 * @brief Represents an if-statement node in the AST.
 *
 * IfStmtNode is a concrete class representing a node that contains an
 * if-statement. It overrides the getValue method to return the value of the
 * if-statement based on the condition.
 *
 * @date 2026-12-26
 * @since 0.5.2
 */
class IfStmtNode : public ASTNode
{
  public:
    IfStmtNode(const ASTNodePtr &condition,
               const ASTNodePtr &ifStmt,
               const ASTNodePtr &elseStmt = nullptr)
        : ASTNode(), condition_(condition), ifStmt_(ifStmt), elseStmt_(elseStmt)
    {
    }

    virtual ~IfStmtNode() = default;

  public:
    /**
     * @brief Gets the value of the node.
     *
     * This method returns the value of the if-statement based on the condition.
     * If the condition is true, it returns the value of the if-statement.
     * If the condition is false and an else-statement is provided, it returns
     * the value of the else-statement. Otherwise, it returns std::nullopt.
     *
     * @param params A list of parameters (used to resolve variable values in
     * the condition, if-statement, or else-statement).
     * @param ctx The render context that also collects values bound inside
     * the chosen branch.
     * @return ParamItem The value of the if-statement or else-statement based
     * on the condition.
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual void linkSubSql(const SubSqlResolver &resolve) override;

    virtual void printInner(std::vector<int> indentFlags) const override;

    /**
     * @brief Adds an else-if statement to the node.
     *
     * This method allows adding an else-if statement to the if-statement node.
     * The else-if statement consists of a boolean expression and the
     * corresponding if-statement.
     *
     * @param boolExpr A shared pointer to the boolean expression node.
     * @param ifStmt A shared pointer to the if-statement node.
     */
    void addElIfStmt(const ASTNodePtr &boolExpr, const ASTNodePtr &ifStmt)
    {
        elIfStmts_.emplace_back(boolExpr, ifStmt);
    }

    virtual std::string nodeName() const override
    {
        return "IfStatementNode";
    }

  private:
    ASTNodePtr condition_;  ///< The condition node of the if-statement.
    ASTNodePtr ifStmt_;     ///< The if-statement node.
    std::vector<std::pair<ASTNodePtr, ASTNodePtr>>
        elIfStmts_;  ///< Vector of else-if statements, each consisting of a
                     ///< boolean expression and an if-statement.
    ASTNodePtr elseStmt_;  ///< The else-statement node (optional).
};

/**
 * @class ForLoopNode
 * @brief Represents a for loop node in the abstract syntax tree (AST) of an SQL
 * statement.
 *
 * This class is a specific type of AST node that handles the for loop construct
 * within SQL statements.
 * It iterates over a collection of values, optionally using an index, and
 * applies a loop body for each iteration.
 * The class supports collections represented as JSON arrays or objects.
 *
 * @date 2026-12-26
 * @since 0.6.0
 */
class ForLoopNode : public ASTNode
{
  public:
    ForLoopNode(const std::string &valueName,
                const std::string &indexName,
                const ASTNodePtr &collection,
                const ASTNodePtr &separator,
                const ASTNodePtr &block)
        : ASTNode(),
          valueName_(valueName),
          indexName_(indexName),
          collection_(collection),
          separator_(separator),
          loopBody_(block)
    {
    }

    virtual ~ForLoopNode() = default;

  public:
    /**
     * @brief Retrieves the value represented by this for loop node.
     *
     * This method evaluates the for loop by iterating over the collection,
     * optionally using an index, and generating SQL for each iteration. The
     * generated SQL is concatenated with the separator string.
     *
     * @param params A list of parameters to be used in evaluating the loop.
     * @param ctx The render context that also collects values bound in each
     * iteration.
     * @return A ParamItem containing the generated SQL string for the loop.
     */
    virtual ParamItem getValue(const ParamList &params, RenderContext &ctx) const override;

    virtual void linkSubSql(const SubSqlResolver &resolve) override;

    virtual void printInner(std::vector<int> indentFlags) const override;

    virtual std::string nodeName() const override
    {
        return "ForLoopNode";
    }

  private:
    std::string valueName_;  ///< The name of the value variable in the loop.
    std::string indexName_;  ///< The name of the index or key variable in the
                             ///< loop.
    ASTNodePtr collection_;  ///< The collection to iterate over.
    ASTNodePtr separator_;   ///< The separator to use between generated SQL
                             ///< statements.
    ASTNodePtr loopBody_;    ///< The block of SQL statements to execute in each
                             ///< iteration.;
};

}  // namespace tl::sql
