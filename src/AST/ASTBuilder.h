#pragma once
#include "Expression.h"
#include <memory>
#include "RxParser.h"
#include "RxParserBaseVisitor.h"
#include "Type.h"
#include "Statement.h"
#include "Item.h"

class ASTBuilder : public RxParserBaseVisitor {
public:
    std::any visitLiteralExpression(RxParser::LiteralExpressionContext *context) override;
    std::any visitAdditiveExpression(RxParser::AdditiveExpressionContext *context) override;
    std::any visitMultiplicativeExpression(RxParser::MultiplicativeExpressionContext *context) override;
    std::any visitNonBlockPrimary(RxParser::NonBlockPrimaryContext *context) override;
    std::any visitLogicalAndExpression(RxParser::LogicalAndExpressionContext *context) override;
    std::any visitLogicalOrExpression(RxParser::LogicalOrExpressionContext *context) override;
    std::any visitBitOrExpression(RxParser::BitOrExpressionContext *context) override;
    std::any visitBitXorExpression(RxParser::BitXorExpressionContext *context) override;
    std::any visitBitAndExpression(RxParser::BitAndExpressionContext *context) override;
    std::any visitComparisonExpression(RxParser::ComparisonExpressionContext *context) override;
    std::any visitShiftExpression(RxParser::ShiftExpressionContext *context) override;
    std::any visitClosedShiftExpression(RxParser::ClosedShiftExpressionContext *context) override;
    std::any visitClosedBitOrExpression(RxParser::ClosedBitOrExpressionContext *context) override;
    std::any visitClosedBitXorExpression(RxParser::ClosedBitXorExpressionContext *context) override;
    std::any visitClosedBitAndExpression(RxParser::ClosedBitAndExpressionContext *context) override;
    std::any visitClosedAdditiveExpression(RxParser::ClosedAdditiveExpressionContext *context) override;
    std::any visitClosedMultiplicativeExpression(RxParser::ClosedMultiplicativeExpressionContext *context) override;
    
    std::any visitUnaryExpression(RxParser::UnaryExpressionContext *context) override;
    std::any visitCastExpression(RxParser::CastExpressionContext *context) override;
    std::any visitClosedCastExpression(RxParser::ClosedCastExpressionContext *context) override;
    std::any visitPostfixExpression(RxParser::PostfixExpressionContext *context) override;
    std::any visitAssignmentExpression(RxParser::AssignmentExpressionContext *context) override;
    std::any visitArrayExpression(RxParser::ArrayExpressionContext *context) override;
    std::any visitConstValue(RxParser::ConstValueContext *context) override;
    std::any visitMagnitude(RxParser::MagnitudeContext *context) override;

    // type
    std::any visitTypePath(RxParser::TypePathContext *context) override;
    std::any visitReferenceType(RxParser::ReferenceTypeContext *context) override;
    std::any visitArrayType(RxParser::ArrayTypeContext *context) override;
    std::any visitTypeRef(RxParser::TypeRefContext *context) override;
    std::any visitClosedCastType(RxParser::ClosedCastTypeContext *context) override;

    // statement
    std::any visitLetStatement(RxParser::LetStatementContext *context) override;
    std::any visitStatement(RxParser::StatementContext *context) override;

    std::any visitBlockExpression(RxParser::BlockExpressionContext *context) override;
    std::any visitExpressionWithBlock(RxParser::ExpressionWithBlockContext *context) override;
    std::any visitIfExpression(RxParser::IfExpressionContext *context) override;

    // statement expression
    std::any visitStatementLogicalOrExpression(RxParser::StatementLogicalOrExpressionContext *context) override;
    std::any visitStatementLogicalAndExpression(RxParser::StatementLogicalAndExpressionContext *context) override;
    std::any visitStatementComparisonExpression(RxParser::StatementComparisonExpressionContext *context) override;
    std::any visitStatementBitOrExpression(RxParser::StatementBitOrExpressionContext *context) override;
    std::any visitStatementClosedBitOrExpression(RxParser::StatementClosedBitOrExpressionContext *context) override;
    std::any visitStatementBitXorExpression(RxParser::StatementBitXorExpressionContext *context) override;
    std::any visitStatementClosedBitXorExpression(RxParser::StatementClosedBitXorExpressionContext *context) override;
    std::any visitStatementBitAndExpression(RxParser::StatementBitAndExpressionContext *context) override;
    std::any visitStatementClosedBitAndExpression(RxParser::StatementClosedBitAndExpressionContext *context) override;
    std::any visitStatementShiftExpression(RxParser::StatementShiftExpressionContext *context) override;
    std::any visitStatementClosedShiftExpression(RxParser::StatementClosedShiftExpressionContext *context) override;
    std::any visitStatementAdditiveExpression(RxParser::StatementAdditiveExpressionContext *context) override;
    std::any visitStatementClosedAdditiveExpression(RxParser::StatementClosedAdditiveExpressionContext *context) override;
    std::any visitStatementMultiplicativeExpression(RxParser::StatementMultiplicativeExpressionContext *context) override;
    std::any visitStatementClosedMultiplicativeExpression(RxParser::StatementClosedMultiplicativeExpressionContext *context) override;
    std::any visitStatementAssignmentExpression(RxParser::StatementAssignmentExpressionContext *context) override;
    std::any visitStatementCastExpression(RxParser::StatementCastExpressionContext *context) override;
    std::any visitStatementClosedCastExpression(RxParser::StatementClosedCastExpressionContext *context) override;
    std::any visitStatementUnaryExpression(RxParser::StatementUnaryExpressionContext *context) override;
    std::any visitStatementPostfixExpression(RxParser::StatementPostfixExpressionContext *context) override;


    // condition
    std::any visitConditionLogicalOrExpression(RxParser::ConditionLogicalOrExpressionContext *context) override;
    std::any visitConditionLogicalAndExpression(RxParser::ConditionLogicalAndExpressionContext *context) override;
    std::any visitConditionComparisonExpression(RxParser::ConditionComparisonExpressionContext *context) override;
    std::any visitConditionBitOrExpression(RxParser::ConditionBitOrExpressionContext *context) override;
    std::any visitConditionClosedBitOrExpression(RxParser::ConditionClosedBitOrExpressionContext *context) override;
    std::any visitConditionBitXorExpression(RxParser::ConditionBitXorExpressionContext *context) override;
    std::any visitConditionClosedBitXorExpression(RxParser::ConditionClosedBitXorExpressionContext *context) override;
    std::any visitConditionBitAndExpression(RxParser::ConditionBitAndExpressionContext *context) override;
    std::any visitConditionClosedBitAndExpression(RxParser::ConditionClosedBitAndExpressionContext *context) override;
    std::any visitConditionShiftExpression(RxParser::ConditionShiftExpressionContext *context) override;
    std::any visitConditionClosedShiftExpression(RxParser::ConditionClosedShiftExpressionContext *context) override;
    std::any visitConditionAdditiveExpression(RxParser::ConditionAdditiveExpressionContext *context) override;
    std::any visitConditionClosedAdditiveExpression(RxParser::ConditionClosedAdditiveExpressionContext *context) override;
    std::any visitConditionMultiplicativeExpression(RxParser::ConditionMultiplicativeExpressionContext *context) override;
    std::any visitConditionClosedMultiplicativeExpression(RxParser::ConditionClosedMultiplicativeExpressionContext *context) override;
    std::any visitConditionAssignmentExpression(RxParser::ConditionAssignmentExpressionContext *context) override;
    std::any visitConditionCastExpression(RxParser::ConditionCastExpressionContext *context) override;
    std::any visitConditionClosedCastExpression(RxParser::ConditionClosedCastExpressionContext *context) override;
    std::any visitConditionUnaryExpression(RxParser::ConditionUnaryExpressionContext *context) override;
    std::any visitConditionPostfixExpression(RxParser::ConditionPostfixExpressionContext *context) override;

    std::any visitConditionPrimaryWithoutBareBlock(RxParser::ConditionPrimaryWithoutBareBlockContext *context) override;


    // condition break
    std::any visitConditionBreakLogicalOrExpression(RxParser::ConditionBreakLogicalOrExpressionContext *context) override;
    std::any visitConditionBreakLogicalAndExpression(RxParser::ConditionBreakLogicalAndExpressionContext *context) override;
    std::any visitConditionBreakComparisonExpression(RxParser::ConditionBreakComparisonExpressionContext *context) override;
    std::any visitConditionBreakBitOrExpression(RxParser::ConditionBreakBitOrExpressionContext *context) override;
    std::any visitConditionBreakClosedBitOrExpression(RxParser::ConditionBreakClosedBitOrExpressionContext *context) override;
    std::any visitConditionBreakBitXorExpression(RxParser::ConditionBreakBitXorExpressionContext *context) override;
    std::any visitConditionBreakClosedBitXorExpression(RxParser::ConditionBreakClosedBitXorExpressionContext *context) override;
    std::any visitConditionBreakBitAndExpression(RxParser::ConditionBreakBitAndExpressionContext *context) override;
    std::any visitConditionBreakClosedBitAndExpression(RxParser::ConditionBreakClosedBitAndExpressionContext *context) override;
    std::any visitConditionBreakShiftExpression(RxParser::ConditionBreakShiftExpressionContext *context) override;
    std::any visitConditionBreakClosedShiftExpression(RxParser::ConditionBreakClosedShiftExpressionContext *context) override;
    std::any visitConditionBreakAdditiveExpression(RxParser::ConditionBreakAdditiveExpressionContext *context) override;
    std::any visitConditionBreakClosedAdditiveExpression(RxParser::ConditionBreakClosedAdditiveExpressionContext *context) override;
    std::any visitConditionBreakMultiplicativeExpression(RxParser::ConditionBreakMultiplicativeExpressionContext *context) override;
    std::any visitConditionBreakClosedMultiplicativeExpression(RxParser::ConditionBreakClosedMultiplicativeExpressionContext *context) override;
    std::any visitConditionBreakAssignmentExpression(RxParser::ConditionBreakAssignmentExpressionContext *context) override;
    std::any visitConditionBreakCastExpression(RxParser::ConditionBreakCastExpressionContext *context) override;
    std::any visitConditionBreakClosedCastExpression(RxParser::ConditionBreakClosedCastExpressionContext *context) override;
    std::any visitConditionBreakUnaryExpression(RxParser::ConditionBreakUnaryExpressionContext *context) override;
    std::any visitConditionBreakPostfixExpression(RxParser::ConditionBreakPostfixExpressionContext *context) override;


    std::any visitConstantItem(RxParser::ConstantItemContext *context) override;
    std::any visitStructDefinition(RxParser::StructDefinitionContext *context) override;
    std::any visitFunctionDefinition(RxParser::FunctionDefinitionContext *context) override;
    std::any visitInherentImpl(RxParser::InherentImplContext *context) override;
    std::any visitUseTree(RxParser::UseTreeContext *context) override;
    std::any visitUseDeclaration(RxParser::UseDeclarationContext *context) override;
    std::any visitCrate(RxParser::CrateContext *context) override;

private:
    std::vector<ASTNodePtr> collectArgs(RxParser::CallArgumentsContext *context);
    std::any operate(antlr4::ParserRuleContext *context);
    ASTNodePtr applyDotSuffix(ASTNodePtr object, RxParser::DotSuffixContext *context, int line); // a.(), a.(...)
    ASTNodePtr applyPostfixSuffix(ASTNodePtr object, RxParser::PostfixSuffixContext *context); // 调用，下标，点号
    std::vector<TypePathSegment> buildPath(RxParser::PathInExpressionContext *context);
    ASTNodePtr makeIntLiteral(int line, const std::string &text);
};