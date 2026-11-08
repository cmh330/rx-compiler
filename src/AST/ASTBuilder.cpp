#include "ASTBuilder.h"
#include <stdexcept>

std::any ASTBuilder::visitLiteralExpression(RxParser::LiteralExpressionContext *context) {
    if (context->INTEGER_LITERAL() != nullptr) {
        ASTNodePtr p = makeIntLiteral(static_cast<int>(context->getStart()->getLine()), context->INTEGER_LITERAL()->getText());
        return std::any(p);
    }

    if (context->TRUE() != nullptr) {
        ASTNodePtr p = std::make_shared<BoolLiteral>(static_cast<int>(context->getStart()->getLine()), true);
        return std::any(p);
    }

    if (context->FALSE() != nullptr) {
        ASTNodePtr p = std::make_shared<BoolLiteral>(static_cast<int>(context->getStart()->getLine()), false);
        return std::any(p);
    }
}


std::any ASTBuilder::visitAdditiveExpression(RxParser::AdditiveExpressionContext *context) {
    auto operands = context->multiplicativeExpression();
    auto operators = context->additiveOperator();

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 0; i < operators.size(); ++i) {
        std::string op = operators[i]->getText();
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i + 1]));
        p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, p, right);
    }
    return std::any(p);
}


std::any ASTBuilder::visitMultiplicativeExpression(RxParser::MultiplicativeExpressionContext *context) {
    auto operands = context->castExpression();
    auto operators = context->multiplicativeOperator();

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 0; i < operators.size(); ++i) {
        std::string op = operators[i]->getText();
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i + 1]));
        p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, p, right);
    }
    return std::any(p);
}


std::any ASTBuilder::visitNonBlockPrimary(RxParser::NonBlockPrimaryContext *context) {
    // literal expression
    if (context->literalExpression() != nullptr) {
        return visit(context->literalExpression());
    }
    // pathin expression
    if (context->pathInExpression() != nullptr) {
        if (context->LBRACE() != nullptr) {
            int line = static_cast<int>(context->getStart()->getLine());
            std::string structName = context->pathInExpression()->getText();

            std::vector<StructExpressionField> fields;
            if (context->structExprFields() != nullptr) {
                for (auto *field : context->structExprFields()->structExprField()) {
                    StructExpressionField f;
                    f.name = field->identifier()->getText();
                    f.value = std::any_cast<ASTNodePtr>(visit(field->expression()));
                    fields.push_back(std::move(f));
                }
            }

            ASTNodePtr p = std::make_shared<StructExpression>(line, structName, std::move(fields));
            return std::any(p);
        }
        
        ASTNodePtr p = std::make_shared<Identifier>(static_cast<int>(context->getStart()->getLine()), buildPath(context->pathInExpression()));
        return std::any(p);
    }
    // 括号
    if (context->LPAREN() != nullptr) {
        if (context->expression() == nullptr) {
            // 空括号
            ASTNodePtr p = std::make_shared<UnitLiteral>(static_cast<int>(context->getStart()->getLine()));
            return std::any(p);
        }
        return visit(context->expression());
    }
    // break
    if (context->BREAK() != nullptr) {
        ASTNodePtr value = nullptr;
        if (context->expression() != nullptr) {
            value = std::any_cast<ASTNodePtr>(visit(context->expression()));
        }
        ASTNodePtr p = std::make_shared<BreakExpression>(static_cast<int>(context->getStart()->getLine()), value);
        return std::any(p);
    }
    // return
    if (context->RETURN() != nullptr) {
        ASTNodePtr value = nullptr;
        if (context->expression() != nullptr) {
            value = std::any_cast<ASTNodePtr>(visit(context->expression()));
        }
        ASTNodePtr p = std::make_shared<ReturnExpression>(static_cast<int>(context->getStart()->getLine()), value);
        return std::any(p);
    }
    // continue
    if (context->CONTINUE() != nullptr) {
        ASTNodePtr p = std::make_shared<ContinueExpression>(static_cast<int>(context->getStart()->getLine()));
        return std::any(p);
    }
    // array
    if (context->arrayExpression() != nullptr) {
        return visit(context->arrayExpression());
    }
}


std::any ASTBuilder::visitLogicalAndExpression(RxParser::LogicalAndExpressionContext *context) {
    auto operands = context->comparisonExpression();
    auto operators = context->ANDAND();

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 0; i < operators.size(); ++i) {
        std::string op = operators[i]->getText();
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i + 1]));
        p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, p, right);
    }
    return std::any(p);
}

std::any ASTBuilder::visitLogicalOrExpression(RxParser::LogicalOrExpressionContext *context) {
    auto operands = context->logicalAndExpression();
    auto operators = context->OROR();

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 0; i < operators.size(); ++i) {
        std::string op = operators[i]->getText();
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i + 1]));
        p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, p, right);
    }
    return std::any(p);
}


std::any ASTBuilder::visitBitOrExpression(RxParser::BitOrExpressionContext *context) {
    auto operands = context->bitXorExpression();
    auto operators = context->PIPE();

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 0; i < operators.size(); ++i) {
        std::string op = operators[i]->getText();
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i + 1]));
        p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, p, right);
    }
    return std::any(p);
}


std::any ASTBuilder::visitBitXorExpression(RxParser::BitXorExpressionContext *context) {
    auto operands = context->bitAndExpression();
    auto operators = context->CARET();
    
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 0; i < operators.size(); ++i) {
        std::string op = operators[i]->getText();
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i + 1]));
        p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, p, right);
    }
    return std::any(p);
}


std::any ASTBuilder::visitBitAndExpression(RxParser::BitAndExpressionContext *context) {
    auto operands = context->shiftExpression();
    auto operators = context->AMP();
        
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 0; i < operators.size(); ++i) {
        std::string op = operators[i]->getText();
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i + 1]));
        p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, p, right);
    }
    return std::any(p);
}


std::any ASTBuilder::visitComparisonExpression(RxParser::ComparisonExpressionContext *context) {
    if (context->closedBitOrExpression() != nullptr) {
        ASTNodePtr left = std::any_cast<ASTNodePtr>(visit(context->closedBitOrExpression()));
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(context->bitOrExpression(0)));
        ASTNodePtr p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), "<", left, right);
        return std::any(p);
    }

    if (context->comparisonExceptLt() == nullptr) {
        // 没有比较运算符，只有一个运算数
        return visit(context->bitOrExpression(0));
    }

    // 有运算符
    std::string op = context->comparisonExceptLt()->getText();
    ASTNodePtr left = std::any_cast<ASTNodePtr>(visit(context->bitOrExpression(0)));
    ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(context->bitOrExpression(1)));
    ASTNodePtr p = std::make_shared<BinaryExpression>(static_cast<int>(context->getStart()->getLine()), op, left, right);
    return std::any(p);
}


std::any ASTBuilder::visitShiftExpression(RxParser::ShiftExpressionContext *context) {
    if (context->SHL().empty() && context->shiftRight().empty()) {
        // 没出现"<<"和">>"
        return visit(context->additiveExpression(0));
    }

    int line = static_cast<int>(context->getStart()->getLine());
    ASTNodePtr p = nullptr;
    std::string nextOp;

    for (auto *child : context->children) {
        if (auto *closedAdditive = dynamic_cast<RxParser::ClosedAdditiveExpressionContext*>(child)) {
            ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(closedAdditive));
            if (!p) {
                p = operand;
            } 
            else {
                p = std::make_shared<BinaryExpression>(line, nextOp, p, operand);
            }
        }

        else if (dynamic_cast<antlr4::tree::TerminalNode*>(child) && child->getText() == "<<") {
            nextOp = "<<";
        }

        else if (auto *additive = dynamic_cast<RxParser::AdditiveExpressionContext*>(child)) {
            ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(additive));
            if (!p) {
                p = operand;
            }
            else {
                p = std::make_shared<BinaryExpression>(line, nextOp, p, operand);
            }
        }

        else if (dynamic_cast<RxParser::ShiftRightContext*>(child) != nullptr) {
            nextOp = ">>";
        }
    }
    return std::any(p);
}


std::any ASTBuilder::visitClosedShiftExpression(RxParser::ClosedShiftExpressionContext *context) {
    if (context->SHL().empty() && context->shiftRight().empty()) {
        // 没出现"<<"和">>"
        return visit(context->closedAdditiveExpression(0));
    }

    int line = static_cast<int>(context->getStart()->getLine());
    ASTNodePtr p = nullptr;
    std::string nextOp;

    for (auto *child : context->children) {
        if (auto *closedAdditive = dynamic_cast<RxParser::ClosedAdditiveExpressionContext*>(child)) {
            ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(closedAdditive));
            if (!p) {
                p = operand;
            } 
            else {
                p = std::make_shared<BinaryExpression>(line, nextOp, p, operand);
            }
        }

        else if (dynamic_cast<antlr4::tree::TerminalNode*>(child) && child->getText() == "<<") {
            nextOp = "<<";
        }

        else if (auto *additive = dynamic_cast<RxParser::AdditiveExpressionContext*>(child)) {
            ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(additive));
            if (!p) {
                p = operand;
            }
            else {
                p = std::make_shared<BinaryExpression>(line, nextOp, p, operand);
            }
        }

        else if (dynamic_cast<RxParser::ShiftRightContext*>(child) != nullptr) {
            nextOp = ">>";
        }
    }
    return std::any(p);
}


std::any ASTBuilder::visitClosedBitOrExpression(RxParser::ClosedBitOrExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    auto operands = context->bitXorExpression();
    
    if (operands.empty()) {
        return visit(context->closedBitXorExpression());
    }

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 1; i < operands.size(); ++i) {
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i]));
        p = std::make_shared<BinaryExpression>(line, "|", p, right);
    }

    ASTNodePtr last = std::any_cast<ASTNodePtr>(visit(context->closedBitXorExpression()));
    p = std::make_shared<BinaryExpression>(line, "|", p, last);
    return std::any(p);
}


std::any ASTBuilder::visitClosedBitXorExpression(RxParser::ClosedBitXorExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    auto operands = context->bitAndExpression();

    if (operands.empty()) {
        return visit(context->closedBitAndExpression());
    }

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 1; i < operands.size(); ++i) {
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i]));
        p = std::make_shared<BinaryExpression>(line, "^", p, right);
    }

    ASTNodePtr last = std::any_cast<ASTNodePtr>(visit(context->closedBitAndExpression()));
    p = std::make_shared<BinaryExpression>(line, "^", p, last);
    return std::any(p);
}


std::any ASTBuilder::visitClosedBitAndExpression(RxParser::ClosedBitAndExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    auto operands = context->shiftExpression();

    if (operands.empty()) {
        return visit(context->closedShiftExpression());
    }

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 1; i < operands.size(); ++i) {
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i]));
        p = std::make_shared<BinaryExpression>(line, "&", p, right);
    }

    ASTNodePtr last = std::any_cast<ASTNodePtr>(visit(context->closedShiftExpression()));
    p = std::make_shared<BinaryExpression>(line, "&", p, last);
    return std::any(p);
}


std::any ASTBuilder::visitClosedAdditiveExpression(RxParser::ClosedAdditiveExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    auto operands = context->multiplicativeExpression();
    auto operators = context->additiveOperator();

    if (operands.empty()) {
        return visit(context->closedMultiplicativeExpression());
    }

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 1; i < operands.size(); ++i) {
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i]));
        p = std::make_shared<BinaryExpression>(line, operators[i - 1]->getText(), p, right);
    }

    ASTNodePtr last = std::any_cast<ASTNodePtr>(visit(context->closedMultiplicativeExpression()));
    p = std::make_shared<BinaryExpression>(line, operators.back()->getText(), p, last);
    return std::any(p);
}


std::any ASTBuilder::visitClosedMultiplicativeExpression(RxParser::ClosedMultiplicativeExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    auto operands = context->castExpression();
    auto operators = context->multiplicativeOperator();

    if (operands.empty()) {
        return visit(context->closedCastExpression());
    }

    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(operands[0]));

    for (int i = 1; i < operands.size(); ++i) {
        ASTNodePtr right = std::any_cast<ASTNodePtr>(visit(operands[i]));
        p = std::make_shared<BinaryExpression>(line, operators[i - 1]->getText(), p, right);
    }

    ASTNodePtr last = std::any_cast<ASTNodePtr>(visit(context->closedCastExpression()));
    p = std::make_shared<BinaryExpression>(line, operators.back()->getText(), p, last);
    return std::any(p);
}


std::any ASTBuilder::visitUnaryExpression(RxParser::UnaryExpressionContext *context) {
    if (context->unaryOperator() != nullptr) {
        // 有操作符
        std::string op = context->unaryOperator()->getText();
        ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(context->unaryExpression()));
        ASTNodePtr p = std::make_shared<UnaryExpression>(static_cast<int>(context->getStart()->getLine()), op, operand);
        return std::any(p);
    }
    return visit(context->postfixExpression());
}


std::any ASTBuilder::visitCastExpression(RxParser::CastExpressionContext *context) {
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->unaryExpression()));

    auto types = context->typeRef();
    for (int i = 0; i < types.size(); ++i) {
        ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(types[i]));
        p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), p, type);
    }

    return std::any(p);
}


std::any ASTBuilder::visitClosedCastExpression(RxParser::ClosedCastExpressionContext *context) {
    if (context->unaryExpression() != nullptr) {
        return visit(context->unaryExpression());
    }

    ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(context->castExpression()));
    ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(context->closedCastType()));
    ASTNodePtr p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), operand, type);
    return std::any(p);
}


std::vector<ASTNodePtr> ASTBuilder::collectArgs(RxParser::CallArgumentsContext *context) {
    std::vector<ASTNodePtr> args;
    for (auto *c : context->expression()) {
        args.push_back(std::any_cast<ASTNodePtr>(visit(c)));
    }
    return args;
}


std::any ASTBuilder::visitPostfixExpression(RxParser::PostfixExpressionContext *context) {
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->primaryExpression()));

    for (auto *suffixContext : context->postfixSuffix()) {
        int line = static_cast<int>(suffixContext->getStart()->getLine());

        if (suffixContext->callArguments() != nullptr) {
            // f(...)
            auto args = collectArgs(suffixContext->callArguments());
            p = std::make_shared<CallExpression>(line, p, std::move(args));
        }

        else if (suffixContext->LBRACKET() != nullptr) {
            // a[i]
            ASTNodePtr index = std::any_cast<ASTNodePtr>(visit(suffixContext->expression()));
            p = std::make_shared<IndexExpression>(line, p, index);
        }

        else if (suffixContext->dotSuffix() != nullptr) {
            // a.x or a.x(...)
            auto *dotContext = suffixContext->dotSuffix();
            if (dotContext->callArguments() != nullptr) {
                // a.x(...)
                std::string method = dotContext->pathExprSegment()->getText(); // TODO
                auto args = collectArgs(dotContext->callArguments());
                p = std::make_shared<MethodCallExpression>(line, p, method, std::move(args));
            }
            else {
                // a.x
                std::string field = dotContext->identifier()->getText();
                p = std::make_shared<FieldAccessExpression>(line, p, field);
            }
        }

        else {
            throw std::runtime_error("未知的后缀类型");
        }
    }
    return std::any(p);
}


std::any ASTBuilder::visitAssignmentExpression(RxParser::AssignmentExpressionContext *context) {
    if (context->assignmentOperator() == nullptr) {
        return visit(context->logicalOrExpression());
    }

    std::string op = context->assignmentOperator()->getText();
    ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->expression()));
    ASTNodePtr target = std::any_cast<ASTNodePtr>(visit(context->logicalOrExpression()));
    ASTNodePtr p = std::make_shared<AssignmentExpression>(static_cast<int>(context->getStart()->getLine()), op, target, value);
    return std::any(p);
}


std::any ASTBuilder::visitMagnitude(RxParser::MagnitudeContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    if (context->INTEGER_LITERAL() != nullptr) {
        ASTNodePtr p = makeIntLiteral(line, context->INTEGER_LITERAL()->getText());
        return std::any(p);
    }

    if (context->pathInExpression() != nullptr) {
        ASTNodePtr p = std::make_shared<Identifier>(line, buildPath(context->pathInExpression()));
        return std::any(p);
    }

    if (context->LPAREN() != nullptr) {
        return visit(context->magnitude());
    }
}


std::any ASTBuilder::visitConstValue(RxParser::ConstValueContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    if (context->INTEGER_LITERAL() != nullptr) {
        ASTNodePtr p = makeIntLiteral(line, context->INTEGER_LITERAL()->getText());
        return std::any(p);
    }

    if (context->TRUE() != nullptr) {
        ASTNodePtr p = std::make_shared<BoolLiteral>(line, true);
        return std::any(p);
    }

    if (context->FALSE() != nullptr) {
        ASTNodePtr p = std::make_shared<BoolLiteral>(line, false);
        return std::any(p);
    }

    if (context->pathInExpression() != nullptr) {
        ASTNodePtr p = std::make_shared<Identifier>(line, buildPath(context->pathInExpression()));
        return std::any(p);
    }

    if (context->MINUS() != nullptr) {
        ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->magnitude()));
        ASTNodePtr p = std::make_shared<UnaryExpression>(line, "-", value);
        return std::any(p);
    }

    if (context->LPAREN() != nullptr) {
        return visit(context->constValue());
    }
}


std::any ASTBuilder::visitArrayExpression(RxParser::ArrayExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    if (context->expression().empty()) {
        return std::any(ASTNodePtr(std::make_shared<Array>(line, std::vector<ASTNodePtr>{})));
    }

    if (context->SEMI() != nullptr) {
        // [a; count]
        ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->expression(0)));
        ASTNodePtr count = std::any_cast<ASTNodePtr>(visit(context->constValue()));
        ASTNodePtr p = std::make_shared<ArrayRepeat>(line, value, count);
        return std::any(p);
    }

    else {
        // [1, 2, 3, ...]
        std::vector<ASTNodePtr> elements;
        for (auto *expression : context->expression()) {
            elements.push_back(std::any_cast<ASTNodePtr>(visit(expression)));
        }
        ASTNodePtr p = std::make_shared<Array>(line, std::move(elements));
        return std::any(p);
    }
}



// type
std::any ASTBuilder::visitTypePath(RxParser::TypePathContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    std::vector<TypePathSegment> segments;

    for (auto *s : context->typePathSegment()) {
        TypePathSegment seg;
        seg.name = s->pathIdentSegment()->getText();

        if (s->genericArgs() != nullptr) {
            for (auto *arg : s->genericArgs()->genericArg()) {
                if (arg->typeRef() != nullptr) {
                    seg.genericArgs.push_back(std::any_cast<ASTNodePtr>(visit(arg->typeRef())));
                }
            }
        }

        segments.push_back(std::move(seg));
    }

    ASTNodePtr p = std::make_shared<TypePath>(line, std::move(segments));
    return std::any(p);
}


std::any ASTBuilder::visitReferenceType(RxParser::ReferenceTypeContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    bool isMut = (context->MUT() != nullptr);
    ASTNodePtr inner = std::any_cast<ASTNodePtr>(visit(context->typeRef()));

    if (context->ANDAND() != nullptr) {
        // &&a
        ASTNodePtr innerRef = std::make_shared<ReferenceType>(line, isMut, inner);
        ASTNodePtr outerRef = std::make_shared<ReferenceType>(line, false, innerRef);
        return std::any(outerRef);
    }
    else {
        // &a
        ASTNodePtr p = std::make_shared<ReferenceType>(line, isMut, inner);
        return std::any(p);
    }
}


std::any ASTBuilder::visitArrayType(RxParser::ArrayTypeContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    ASTNodePtr elementType = std::any_cast<ASTNodePtr>(visit(context->typeRef()));
    ASTNodePtr size = std::any_cast<ASTNodePtr>(visit(context->constValue()));
    ASTNodePtr p = std::make_shared<ArrayType>(line, elementType, size);
    return std::any(p);
}


std::any ASTBuilder::visitTypeRef(RxParser::TypeRefContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    if (context->LPAREN() != nullptr) {
        if (context->typeRef() != nullptr) {
            // (...)
            return visit(context->typeRef());
        }
        else{
            // ()
            ASTNodePtr p = std::make_shared<UnitType>(line);
            return std::any(p);
        }
    }

    if (context->typePath() != nullptr) {
        return visit(context->typePath());
    }

    if (context->referenceType() != nullptr) {
        return visit(context->referenceType());
    }

    if (context->arrayType() != nullptr) {
        return visit(context->arrayType());
    }
}


std::any ASTBuilder::visitClosedCastType(RxParser::ClosedCastTypeContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    if (context->LPAREN() != nullptr) {
        if (context->typeRef() != nullptr) {
            return visit(context->typeRef());
        }
        else{
            ASTNodePtr p = std::make_shared<UnitType>(line);
            return std::any(p);
        }
    }

    if (context->arrayType() != nullptr) {
        return visit(context->arrayType());
    }

    if (context->closedCastType() != nullptr) {
        bool isMut = (context->MUT() != nullptr);
        ASTNodePtr inner = std::any_cast<ASTNodePtr>(visit(context->closedCastType()));

        if (context->ANDAND() != nullptr) {
            ASTNodePtr innerRef = std::make_shared<ReferenceType>(line, isMut, inner);
            ASTNodePtr outerRef = std::make_shared<ReferenceType>(line, false, innerRef);
            return std::any(outerRef);
        }
        else {
            ASTNodePtr p = std::make_shared<ReferenceType>(line, isMut, inner);
            return std::any(p);
        }
    }

    if (context->genericArgs() != nullptr) {
        std::vector<TypePathSegment> segments;
        for (auto *s : context->typePathSegment()) {
            TypePathSegment seg;
            seg.name = s->pathIdentSegment()->getText();

            if (s->genericArgs() != nullptr) {
                for (auto *arg : s->genericArgs()->genericArg()) {
                    if (arg->typeRef() != nullptr) {
                        seg.genericArgs.push_back(std::any_cast<ASTNodePtr>(visit(arg->typeRef())));
                    }
                }
            }
            segments.push_back(std::move(seg));
        }

        TypePathSegment last;
        last.name = context->pathIdentSegment()->getText();
        for (auto *args : context->genericArgs()->genericArg()) {
            if (args->typeRef() != nullptr) {
                last.genericArgs.push_back(std::any_cast<ASTNodePtr>(visit(args->typeRef())));
            }
        }

        segments.push_back(last);
        ASTNodePtr p = std::make_shared<TypePath>(line, std::move(segments));
        return std::any(p);
    }
}


std::any ASTBuilder::visitLetStatement(RxParser::LetStatementContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    auto *bind = context->identifierBinding();
    bool isMut = (bind->MUT() != nullptr);
    std::string name = bind->identifier()->getText();

    ASTNodePtr type = nullptr;
    if (context->typeRef() != nullptr) {
        type = std::any_cast<ASTNodePtr>(visit(context->typeRef()));
    }

    ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->expression()));
    ASTNodePtr p = std::make_shared<LetStatement>(line, name, isMut, type, value);
    return std::any(p);
}


std::any ASTBuilder::visitStatement(RxParser::StatementContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    if (context->letStatement() != nullptr) {
        return visit(context->letStatement());
    }

    if (context->expressionWithBlock() != nullptr) {
        ASTNodePtr expression = std::any_cast<ASTNodePtr>(visit(context->expressionWithBlock()));
        bool hasSemi = (context->SEMI() != nullptr);
        ASTNodePtr p = std::make_shared<ExpressionStatement>(line, expression, hasSemi);
        return std::any(p);
    }

    if (context->statementExpression() != nullptr) {
        ASTNodePtr expression = std::any_cast<ASTNodePtr>(visit(context->statementExpression()));
        ASTNodePtr p = std::make_shared<ExpressionStatement>(line, expression, true);
        return std::any(p);
    }

    // 空
    ASTNodePtr p = std::make_shared<EmptyStatement>(line);
    return std::any(p);
}


std::any ASTBuilder::visitBlockExpression(RxParser::BlockExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    std::vector<ASTNodePtr> statements;
    for (auto *s : context->statement()) {
        statements.push_back(std::any_cast<ASTNodePtr>(visit(s)));
    }

    ASTNodePtr tail = nullptr;
    if (context->statementExpression() != nullptr) {
        // 带尾表达式的块
        tail = std::any_cast<ASTNodePtr>(visit(context->statementExpression()));
    }
    else if (!statements.empty()) {
        auto last = std::dynamic_pointer_cast<ExpressionStatement>(statements.back());
        if (last != nullptr && !last->hasSemi) {
            tail = last->expression;
            statements.pop_back();
        }
    }

    ASTNodePtr p = std::make_shared<BlockExpression>(line, std::move(statements), tail);
    return std::any(p);
}


std::any ASTBuilder::visitExpressionWithBlock(RxParser::ExpressionWithBlockContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    if (context->ifExpression() != nullptr) {
        return visit(context->ifExpression());
    }

    if (context->LOOP() != nullptr) {
        ASTNodePtr body = std::any_cast<ASTNodePtr>(visit(context->blockExpression()));
        ASTNodePtr p = std::make_shared<LoopExpression>(line, body);
        return std::any(p);
    }

    if (context->WHILE() != nullptr) {
        ASTNodePtr condition = std::any_cast<ASTNodePtr>(visit(context->conditionExpression()));
        ASTNodePtr body = std::any_cast<ASTNodePtr>(visit(context->blockExpression()));
        ASTNodePtr p = std::make_shared<WhileExpression>(line, condition, body);
        return std::any(p);
    }

    if (context->blockExpression() != nullptr) {
        return visit(context->blockExpression());
    }
}


std::any ASTBuilder::visitIfExpression(RxParser::IfExpressionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    ASTNodePtr condition = std::any_cast<ASTNodePtr>(visit(context->conditionExpression()));
    ASTNodePtr thenBranch = std::any_cast<ASTNodePtr>(visit(context->blockExpression(0)));

    ASTNodePtr elseBranch = nullptr;
    if (context->ELSE() != nullptr) {
        if (context->ifExpression() != nullptr) {
            elseBranch = std::any_cast<ASTNodePtr>(visit(context->ifExpression()));
        }
        else {
            elseBranch = std::any_cast<ASTNodePtr>(visit(context->blockExpression(1)));
        }
    }

    ASTNodePtr p = std::make_shared<IfExpression>(line, condition, thenBranch, elseBranch);
    return std::any(p);
}



// statement expression
std::any ASTBuilder::operate(antlr4::ParserRuleContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    ASTNodePtr p = nullptr;
    std::string nextOp;

    for (auto *child : context->children) {
        bool isOp = (dynamic_cast<antlr4::tree::TerminalNode *>(child) != nullptr
                    || dynamic_cast<RxParser::AdditiveOperatorContext *>(child) != nullptr
                    || dynamic_cast<RxParser::MultiplicativeOperatorContext *>(child) != nullptr
                    || dynamic_cast<RxParser::ComparisonExceptLtContext *>(child) != nullptr
                    || dynamic_cast<RxParser::ShiftRightContext *>(child) != nullptr);
        if (isOp) {
            nextOp = child->getText();
        }
        else {
            ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(child));
            if (!p) p = operand;
            else p = std::make_shared<BinaryExpression>(line, nextOp, p, operand);
        }
    }
    return std::any(p);
}


std::any ASTBuilder::visitStatementLogicalOrExpression(RxParser::StatementLogicalOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementLogicalAndExpression(RxParser::StatementLogicalAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementComparisonExpression(RxParser::StatementComparisonExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementBitOrExpression(RxParser::StatementBitOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementClosedBitOrExpression(RxParser::StatementClosedBitOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementBitXorExpression(RxParser::StatementBitXorExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementClosedBitXorExpression(RxParser::StatementClosedBitXorExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementBitAndExpression(RxParser::StatementBitAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementClosedBitAndExpression(RxParser::StatementClosedBitAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementShiftExpression(RxParser::StatementShiftExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementClosedShiftExpression(RxParser::StatementClosedShiftExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementAdditiveExpression(RxParser::StatementAdditiveExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementClosedAdditiveExpression(RxParser::StatementClosedAdditiveExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementMultiplicativeExpression(RxParser::StatementMultiplicativeExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitStatementClosedMultiplicativeExpression(RxParser::StatementClosedMultiplicativeExpressionContext *context) {
    return operate(context);
}


std::any ASTBuilder::visitStatementAssignmentExpression(RxParser::StatementAssignmentExpressionContext *context) {
    if (context->assignmentOperator() == nullptr) {
        return visit(context->statementLogicalOrExpression());
    }
    std::string op = context->assignmentOperator()->getText();
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->statementLogicalOrExpression()));
    ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->expression()));
    p = std::make_shared<AssignmentExpression>(static_cast<int>(context->getStart()->getLine()), op, p, value);
    return std::any(p);
}


std::any ASTBuilder::visitStatementCastExpression(RxParser::StatementCastExpressionContext *context) {
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->statementUnaryExpression()));
    auto types = context->typeRef();
    for (int i = 0; i < types.size(); ++i) {
        ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(types[i]));
        p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), p, type);
    }
    return std::any(p);
}


std::any ASTBuilder::visitStatementClosedCastExpression(RxParser::StatementClosedCastExpressionContext *context) {
    if (context->statementUnaryExpression() != nullptr) {
        return visit(context->statementUnaryExpression());
    }
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->statementCastExpression()));
    ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(context->closedCastType()));
    p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), p, type);
    return std::any(p);
}


std::any ASTBuilder::visitStatementUnaryExpression(RxParser::StatementUnaryExpressionContext *context) {
    if (context->unaryOperator() != nullptr) {
        std::string op = context->unaryOperator()->getText();
        ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(context->unaryExpression()));
        ASTNodePtr p = std::make_shared<UnaryExpression>(static_cast<int>(context->getStart()->getLine()), op, operand);
        return std::any(p);
    }
    return visit(context->statementPostfixExpression());
}


ASTNodePtr ASTBuilder::applyDotSuffix(ASTNodePtr object, RxParser::DotSuffixContext *context, int line) {
    if (context->callArguments() != nullptr) {
        // a.(...)
        std::string method = context->pathExprSegment()->getText(); // TODO
        auto args = collectArgs(context->callArguments());
        return std::make_shared<MethodCallExpression>(line, object, method, std::move(args));
    }
    else {
        // a.()
        std::string field = context->identifier()->getText();
        return std::make_shared<FieldAccessExpression>(line, object, field);
    }
}


ASTNodePtr ASTBuilder::applyPostfixSuffix(ASTNodePtr object, RxParser::PostfixSuffixContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    if (context->callArguments() != nullptr) {
        auto args = collectArgs(context->callArguments());
        return std::make_shared<CallExpression>(line, object, std::move(args));
    }

    if (context->dotSuffix() != nullptr) {
        return applyDotSuffix(object, context->dotSuffix(), line);
    }

    if (context->LBRACKET() != nullptr) {
        ASTNodePtr index = std::any_cast<ASTNodePtr>(visit(context->expression()));
        return std::make_shared<IndexExpression>(line, object, index);
    }
}


std::any ASTBuilder::visitStatementPostfixExpression(RxParser::StatementPostfixExpressionContext *context) {
    ASTNodePtr p = nullptr;

    if (context->nonBlockPrimary() != nullptr) {
        p = std::any_cast<ASTNodePtr>(visit(context->nonBlockPrimary()));
    }
    else {
        p = std::any_cast<ASTNodePtr>(visit(context->expressionWithBlock()));
        int line = static_cast<int>(context->dotSuffix()->getStart()->getLine());
        p = applyDotSuffix(p, context->dotSuffix(), line);
    }

    for (auto *postfix : context->postfixSuffix()) {
        p = applyPostfixSuffix(p, postfix);
    }

    return std::any(p);
}



// condition
std::any ASTBuilder::visitConditionLogicalOrExpression(RxParser::ConditionLogicalOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionLogicalAndExpression(RxParser::ConditionLogicalAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionComparisonExpression(RxParser::ConditionComparisonExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBitOrExpression(RxParser::ConditionBitOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionClosedBitOrExpression(RxParser::ConditionClosedBitOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBitXorExpression(RxParser::ConditionBitXorExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionClosedBitXorExpression(RxParser::ConditionClosedBitXorExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBitAndExpression(RxParser::ConditionBitAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionClosedBitAndExpression(RxParser::ConditionClosedBitAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionShiftExpression(RxParser::ConditionShiftExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionClosedShiftExpression(RxParser::ConditionClosedShiftExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionAdditiveExpression(RxParser::ConditionAdditiveExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionClosedAdditiveExpression(RxParser::ConditionClosedAdditiveExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionMultiplicativeExpression(RxParser::ConditionMultiplicativeExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionClosedMultiplicativeExpression(RxParser::ConditionClosedMultiplicativeExpressionContext *context) {
    return operate(context);
}


std::any ASTBuilder::visitConditionAssignmentExpression(RxParser::ConditionAssignmentExpressionContext *context) {
    if (context->assignmentOperator() == nullptr) {
        return visit(context->conditionLogicalOrExpression());
    }

    std::string op = context->assignmentOperator()->getText();
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->conditionLogicalOrExpression()));
    ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->conditionExpression()));
    p = std::make_shared<AssignmentExpression>(static_cast<int>(context->getStart()->getLine()), op, p, value);
    return std::any(p);
}


std::any ASTBuilder::visitConditionCastExpression(RxParser::ConditionCastExpressionContext *context) {
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->conditionUnaryExpression()));
    auto types = context->typeRef();
    for (int i = 0; i < types.size(); ++i) {
        ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(types[i]));
        p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), p, type);
    }
    return std::any(p);
}


std::any ASTBuilder::visitConditionClosedCastExpression(RxParser::ConditionClosedCastExpressionContext *context) {
    if (context->conditionUnaryExpression() != nullptr) {
        return visit(context->conditionUnaryExpression());
    }
    ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(context->conditionCastExpression()));
    ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(context->closedCastType()));
    ASTNodePtr p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), operand, type);
    return std::any(p);
}


std::any ASTBuilder::visitConditionUnaryExpression(RxParser::ConditionUnaryExpressionContext *context) {
    if (context->conditionPostfixExpression() != nullptr) {
        return visit(context->conditionPostfixExpression());
    }
    ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(context->conditionUnaryExpression()));
    std::string op = context->unaryOperator()->getText();
    ASTNodePtr p = std::make_shared<UnaryExpression>(static_cast<int>(context->getStart()->getLine()), op, operand);
    return std::any(p);
}


std::any ASTBuilder::visitConditionPostfixExpression(RxParser::ConditionPostfixExpressionContext *context) {
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->conditionPrimary()));
    for (auto *s : context->postfixSuffix()) {
        p = applyPostfixSuffix(p, s);
    }
    return std::any(p);
}


std::any ASTBuilder::visitConditionPrimaryWithoutBareBlock(RxParser::ConditionPrimaryWithoutBareBlockContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());

    if (context->literalExpression() != nullptr) {
        return visit(context->literalExpression());
    }

    if (context->pathInExpression() != nullptr) {
        return std::any(ASTNodePtr(std::make_shared<Identifier>(line, buildPath(context->pathInExpression()))));
    }

    if (context->LPAREN() != nullptr) {
        if (context->expression() == nullptr) {
            return std::any(ASTNodePtr(std::make_shared<UnitLiteral>(line)));
        }
        return visit(context->expression());
    }

    if (context->arrayExpression() != nullptr) {
        return visit(context->arrayExpression());
    }

    if (context->ifExpression() != nullptr) {
        return visit(context->ifExpression());
    }

    if (context->LOOP() != nullptr) {
        ASTNodePtr body = std::any_cast<ASTNodePtr>(visit(context->blockExpression()));
        ASTNodePtr p = std::make_shared<LoopExpression>(line, body);
        return std::any(p);
    }

    if (context->WHILE() != nullptr) {
        ASTNodePtr condition = std::any_cast<ASTNodePtr>(visit(context->conditionExpression()));
        ASTNodePtr body = std::any_cast<ASTNodePtr>(visit(context->blockExpression()));
        ASTNodePtr p = std::make_shared<WhileExpression>(line, condition, body);
        return std::any(p);
    }

    if (context->BREAK() != nullptr) {
        ASTNodePtr value = nullptr;
        if (context->conditionBreakExpression() != nullptr) {
            value = std::any_cast<ASTNodePtr>(visit(context->conditionBreakExpression()));
        }
        ASTNodePtr p = std::make_shared<BreakExpression>(line, value);
        return std::any(p);
    }

    if (context->RETURN() != nullptr) {
        ASTNodePtr value = nullptr;
        if (context->conditionExpression() != nullptr) {
            value = std::any_cast<ASTNodePtr>(visit(context->conditionExpression()));
        }
        ASTNodePtr p = std::make_shared<ReturnExpression>(line, value);
        return std::any(p);
    }

    if (context->CONTINUE() != nullptr) {
        ASTNodePtr p = std::make_shared<ContinueExpression>(line);
        return std::any(p);
    }
}



// condition break
std::any ASTBuilder::visitConditionBreakLogicalOrExpression(RxParser::ConditionBreakLogicalOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakLogicalAndExpression(RxParser::ConditionBreakLogicalAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakComparisonExpression(RxParser::ConditionBreakComparisonExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakBitOrExpression(RxParser::ConditionBreakBitOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakClosedBitOrExpression(RxParser::ConditionBreakClosedBitOrExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakBitXorExpression(RxParser::ConditionBreakBitXorExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakClosedBitXorExpression(RxParser::ConditionBreakClosedBitXorExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakBitAndExpression(RxParser::ConditionBreakBitAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakClosedBitAndExpression(RxParser::ConditionBreakClosedBitAndExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakShiftExpression(RxParser::ConditionBreakShiftExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakClosedShiftExpression(RxParser::ConditionBreakClosedShiftExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakAdditiveExpression(RxParser::ConditionBreakAdditiveExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakClosedAdditiveExpression(RxParser::ConditionBreakClosedAdditiveExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakMultiplicativeExpression(RxParser::ConditionBreakMultiplicativeExpressionContext *context) {
    return operate(context);
}
std::any ASTBuilder::visitConditionBreakClosedMultiplicativeExpression(RxParser::ConditionBreakClosedMultiplicativeExpressionContext *context) {
    return operate(context);
}

std::any ASTBuilder::visitConditionBreakAssignmentExpression(RxParser::ConditionBreakAssignmentExpressionContext *context) {
    if (context->assignmentOperator() == nullptr) {
        return visit(context->conditionBreakLogicalOrExpression());
    }
    std::string op = context->assignmentOperator()->getText();
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->conditionBreakLogicalOrExpression()));
    ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->conditionExpression()));
    p = std::make_shared<AssignmentExpression>(static_cast<int>(context->getStart()->getLine()), op, p, value);
    return std::any(p);
}


std::any ASTBuilder::visitConditionBreakCastExpression(RxParser::ConditionBreakCastExpressionContext *context) {
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->conditionBreakUnaryExpression()));
    auto types = context->typeRef();
    for (int i = 0; i < types.size(); ++i) {
        ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(types[i]));
        p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), p, type);
    }
    return std::any(p);
}


std::any ASTBuilder::visitConditionBreakClosedCastExpression(RxParser::ConditionBreakClosedCastExpressionContext *context) {
    if (context->conditionBreakUnaryExpression() != nullptr) {
        return visit(context->conditionBreakUnaryExpression());
    }
    ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(context->conditionBreakCastExpression()));
    ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(context->closedCastType()));
    ASTNodePtr p = std::make_shared<CastExpression>(static_cast<int>(context->getStart()->getLine()), operand, type);
    return std::any(p);
}


std::any ASTBuilder::visitConditionBreakUnaryExpression(RxParser::ConditionBreakUnaryExpressionContext *context) {
    if (context->conditionBreakPostfixExpression() != nullptr) {
        return visit(context->conditionBreakPostfixExpression());
    }
    std::string op = context->unaryOperator()->getText();
    ASTNodePtr operand = std::any_cast<ASTNodePtr>(visit(context->conditionUnaryExpression()));
    ASTNodePtr p = std::make_shared<UnaryExpression>(static_cast<int>(context->getStart()->getLine()), op, operand);
    return std::any(p);
}


std::any ASTBuilder::visitConditionBreakPostfixExpression(RxParser::ConditionBreakPostfixExpressionContext *context) {
    ASTNodePtr p = std::any_cast<ASTNodePtr>(visit(context->conditionPrimaryWithoutBareBlock()));
    for (auto *suffixCtx : context->postfixSuffix()) {
        p = applyPostfixSuffix(p, suffixCtx);
    }
    return std::any(p);
}



// item
std::any ASTBuilder::visitConstantItem(RxParser::ConstantItemContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    std::string name = context->identifier()->getText();
    ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(context->typeRef()));
    ASTNodePtr value = std::any_cast<ASTNodePtr>(visit(context->constValue()));
    ASTNodePtr p = std::make_shared<ConstantItem>(line, name, type, value);
    return std::any(p);
}


std::any ASTBuilder::visitStructDefinition(RxParser::StructDefinitionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    std::string name = context->identifier()->getText();

    std::vector<std::string> derives;
    for (auto *attribute : context->outerAttribute()) {
        for (auto *derive : attribute->deriveName()) {
            derives.push_back(derive->getText());
        }
    }

    std::vector<StructField> fields;
    for (auto *field : context->structField()) {
        StructField f;
        f.name = field->identifier()->getText();
        f.type = std::any_cast<ASTNodePtr>(visit(field->typeRef()));
        fields.push_back(std::move(f));
    }

    ASTNodePtr p = std::make_shared<StructDefinition>(line, name, derives, fields);
    return std::any(p);
}


std::any ASTBuilder::visitFunctionDefinition(RxParser::FunctionDefinitionContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    std::string name = context->identifier()->getText();

    ASTNodePtr selfParam = nullptr;
    std::vector<FunctionParameter> params;

    if (context->functionParameters() != nullptr) {
        auto *parameters = context->functionParameters();

        if (parameters->selfParam() != nullptr) {
            auto *self = parameters->selfParam();
            selfParam = std::make_shared<SelfParameter>(static_cast<int>(self->getStart()->getLine()), self->AMP() != nullptr, self->MUT() != nullptr);
        }

        for (auto *p : parameters->functionParam()) {
            FunctionParameter param;
            auto *binding = p->identifierBinding();
            param.isMut = (binding->MUT() != nullptr);
            param.name = binding->identifier()->getText();
            param.type = std::any_cast<ASTNodePtr>(visit(p->typeRef()));
            params.push_back(param);
        }
    }

    ASTNodePtr returnType = nullptr;
    if (context->typeRef() != nullptr) {
        returnType = std::any_cast<ASTNodePtr>(visit(context->typeRef()));
    }

    ASTNodePtr body = std::any_cast<ASTNodePtr>(visit(context->blockExpression()));
    
    bool hasGenericParams = (context->genericParams() != nullptr);
    ASTNodePtr p = std::make_shared<FunctionDefinition>(line, name, selfParam, std::move(params), returnType, body, hasGenericParams);
    return std::any(p);
}


std::any ASTBuilder::visitInherentImpl(RxParser::InherentImplContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    ASTNodePtr type = std::any_cast<ASTNodePtr>(visit(context->typeRef()));

    std::vector<ASTNodePtr> items;
    for (auto *i : context->associatedItem()) {
        items.push_back(std::any_cast<ASTNodePtr>(visit(i)));
    }

    ASTNodePtr p = std::make_shared<ImplDefinition>(line, type, std::move(items));
    return std::any(p);
}


std::any ASTBuilder::visitUseTree(RxParser::UseTreeContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    std::vector<std::string> path;
    if (context->usePath() != nullptr) {
        for (auto *segment : context->usePath()->usePathSegment()) {
            path.push_back(segment->getText());
        }
    }

    // glob
    if (context->STAR() != nullptr) {
        ASTNodePtr p = std::make_shared<UseTree>(line, std::move(path), UseTreeKind::Glob, std::vector<ASTNodePtr>{}, "");
        return std::any(p);
    }

    // group
    if (context->LBRACE() != nullptr) {
        std::vector<ASTNodePtr> children;
        for (auto *c : context->useTree()) {
            children.push_back(std::any_cast<ASTNodePtr>(visit(c)));
        }
        ASTNodePtr p = std::make_shared<UseTree>(line, std::move(path), UseTreeKind::Group, std::move(children), "");
        return std::any(p);
    }

    // simple
    std::string alias;
    if (context->AS() != nullptr) {
        alias = (context->identifier() != nullptr) ? context->identifier()->getText() : "_";
    }
    ASTNodePtr node = std::make_shared<UseTree>(line, std::move(path), UseTreeKind::Simple, std::vector<ASTNodePtr>{}, alias);
    return std::any(node);
}


std::any ASTBuilder::visitUseDeclaration(RxParser::UseDeclarationContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    ASTNodePtr tree = std::any_cast<ASTNodePtr>(visit(context->useTree()));
    ASTNodePtr p = std::make_shared<UseDeclaration>(line, tree);
    return std::any(p);
}


std::any ASTBuilder::visitCrate(RxParser::CrateContext *context) {
    int line = static_cast<int>(context->getStart()->getLine());
    std::vector<ASTNodePtr> items;
    for (auto *i : context->item()) {
        items.push_back(std::any_cast<ASTNodePtr>(visit(i)));
    }
    ASTNodePtr p = std::make_shared<Crate>(line, items);
    return std::any(p);
}


std::vector<TypePathSegment> ASTBuilder::buildPath(RxParser::PathInExpressionContext *context) {
    std::vector<TypePathSegment> segments;
    for (auto *s : context->pathExprSegment()) {
        TypePathSegment seg;
        seg.name = s->pathIdentSegment()->getText();

        if (s->genericArgs() != nullptr) {
            for (auto *arg : s->genericArgs()->genericArg()) {
                if (arg->typeRef() != nullptr) {
                    seg.genericArgs.push_back(std::any_cast<ASTNodePtr>(visit(arg->typeRef())));
                }
            }
        }
        segments.push_back(std::move(seg));
    }
    return segments;
}


ASTNodePtr ASTBuilder::makeIntLiteral(int line, const std::string &text) {
    // 后缀
    std::string number = text;
    std::string suffix;
    for (int i = 0; i < 4; ++i) {
        std::string suf;
        switch (i) {
            case 0: suf = "i32"; break;
            case 1: suf = "u32"; break;
            case 2: suf = "isize"; break;
            case 3: suf = "usize"; break;
        }
        int n = suf.size();
        if (number.size() > n && number.compare(number.size() - n, n, suf) == 0) {
            suffix = suf;
            number.erase(number.size() - n);
            break;
        }
    }
    // _
    std::string cur;
    for (char c : number) {
        if (c != '_') cur += c;
    }
    // 进制
    int base = 10;
    if (cur.size() > 2 && cur[0] == '0') {
        char c = cur[1];
        if (c == 'x') base = 16;
        else if (c == 'b') base = 2;
        else if (c == 'o') base = 8;
        if (base != 10) cur.erase(0, 2);
    }

    long long value = std::stoll(cur, nullptr, base);
    return std::make_shared<IntLiteral>(line, value, suffix);
}