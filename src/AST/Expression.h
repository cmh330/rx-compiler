#pragma once
#include "ASTNode.h"
#include "Type.h"
#include <string>
#include <vector>

class IntLiteral : public ASTNode {
public:
    const long long value;
    const std::string suffix;

    IntLiteral(int l, long long v, std::string s = "") : ASTNode(l), value(v), suffix(std::move(s)) {}
};


class BoolLiteral : public ASTNode {
public:
    const bool value;

    BoolLiteral(int l, bool v) : ASTNode(l), value(v) {}
};


class BinaryExpression : public ASTNode {
public:
    const std::string op;
    const ASTNodePtr left;
    const ASTNodePtr right;

    BinaryExpression(int line_, std::string op_, ASTNodePtr l, ASTNodePtr r) : 
    ASTNode(line_), op(std::move(op_)), left(std::move(l)), right(std::move(r)) {}
};


class Identifier : public ASTNode {
public:
    const std::vector<TypePathSegment> segments;
    const std::string name;
 
    Identifier(int l, std::vector<TypePathSegment> s) : ASTNode(l), segments(std::move(s)), name(joinNames(segments)) {}

    bool isSimple() const {
        return segments.size() == 1 && segments[0].genericArgs.empty(); 
    }

private:
    static std::string joinNames(const std::vector<TypePathSegment> &segs) {
        std::string joined;
        for (int i = 0; i < segs.size(); ++i) {
            if (i > 0) joined += "::";
            joined += segs[i].name;
        }
        return joined;
    }
};


class UnaryExpression : public ASTNode {
public:
    const std::string op;
    const ASTNodePtr operand;

    UnaryExpression(int l, std::string op_, ASTNodePtr p) : 
                    ASTNode(l), op(std::move(op_)), operand(std::move(p)) {}
};


class CastExpression : public ASTNode {
public:
    const ASTNodePtr operand;
    const ASTNodePtr type;

    CastExpression(int l, ASTNodePtr p, ASTNodePtr name) : 
                   ASTNode(l), operand(std::move(p)), type(std::move(name)) {}
};


// f (1, 2, ...)
class CallExpression : public ASTNode {
public:
    const ASTNodePtr function;
    const std::vector<ASTNodePtr> args;

    CallExpression(int l, ASTNodePtr p, std::vector<ASTNodePtr> args_) : 
                   ASTNode(l), function(std::move(p)), args(std::move(args_)) {}
};


// a[i]
class IndexExpression : public ASTNode {
public:
    const ASTNodePtr array;
    const ASTNodePtr index;

    IndexExpression(int l, ASTNodePtr a, ASTNodePtr i) : 
                    ASTNode(l), array(std::move(a)), index(std::move(i)) {}
};


// a.field
class FieldAccessExpression : public ASTNode {
public:
    const ASTNodePtr object;
    const std::string field;

    FieldAccessExpression(int l, ASTNodePtr obj, std::string field_) : 
                          ASTNode(l), object(std::move(obj)), field(std::move(field_)) {}
};


// a.method(1, 2, ...)
class MethodCallExpression : public ASTNode {
public:
    const ASTNodePtr object;
    const std::string method;
    const std::vector<ASTNodePtr> args;

    MethodCallExpression(int l, ASTNodePtr obj, std::string m, std::vector<ASTNodePtr> args_) :
                         ASTNode(l), object(std::move(obj)), method(std::move(m)), args(std::move(args_)) {}
};


class AssignmentExpression : public ASTNode {
public:
    const std::string op;
    const ASTNodePtr target;
    const ASTNodePtr value;

    AssignmentExpression(int l, std::string op_, ASTNodePtr t, ASTNodePtr v) :
                         ASTNode(l), op(std::move(op_)), target(std::move(t)), value(std::move(v)) {}
};


class UnitLiteral : public ASTNode {
public:
    UnitLiteral(int l) : ASTNode(l) {}
};


class BreakExpression : public ASTNode {
public:
    const ASTNodePtr value; // nullptr表示没有

    BreakExpression(int l, ASTNodePtr v) : ASTNode(l), value(std::move(v)) {}
};


class ReturnExpression : public ASTNode {
public:
    const ASTNodePtr value; // nullptr表示没有

    ReturnExpression(int l, ASTNodePtr v) : ASTNode(l), value(std::move(v)) {}
};


class ContinueExpression : public ASTNode {
public:
    ContinueExpression(int l) : ASTNode(l) {}
};


class Array : public ASTNode {
public:
    const std::vector<ASTNodePtr> elements;

    Array(int l, std::vector<ASTNodePtr> e) : ASTNode(l), elements(std::move(e)) {}
};


class ArrayRepeat : public ASTNode {
public:
    const ASTNodePtr value;
    const ASTNodePtr count;

    ArrayRepeat(int l, ASTNodePtr v, ASTNodePtr c) : ASTNode(l), value(std::move(v)), count(std::move(c)) {}
};


class BlockExpression : public ASTNode {
public:
    const std::vector<ASTNodePtr> statements;
    const ASTNodePtr tail; // 可能为nullptr

    BlockExpression(int l, std::vector<ASTNodePtr> s, ASTNodePtr t) : 
                    ASTNode(l), statements(std::move(s)), tail(std::move(t)) {}
};


class LoopExpression : public ASTNode {
public:
    const ASTNodePtr body;

    LoopExpression(int l, ASTNodePtr b) : ASTNode(l), body(std::move(b)) {}
};


class IfExpression : public ASTNode {
public:
    const ASTNodePtr condition;
    const ASTNodePtr thenBranch;
    const ASTNodePtr elseBranch; // 可能为nullptr，else if， else

    IfExpression(int l, ASTNodePtr c, ASTNodePtr tb, ASTNodePtr eb) : 
                 ASTNode(l), condition(std::move(c)), thenBranch(std::move(tb)), elseBranch(std::move(eb)) {}
};


class WhileExpression : public ASTNode {
public:
    const ASTNodePtr condition;
    const ASTNodePtr body;

    WhileExpression(int l, ASTNodePtr c, ASTNodePtr b) : ASTNode(l), condition(std::move(c)), body(std::move(b)) {}
};



// 用来初始化struct
struct StructExpressionField {
    std::string name;
    ASTNodePtr value;
};


class StructExpression : public ASTNode {
public:
    const std::string name;
    const std::vector<StructExpressionField> fields;
 
    StructExpression(int l, std::string n, std::vector<StructExpressionField> f) : 
                     ASTNode(l), name(std::move(n)), fields(std::move(f)) {}
};