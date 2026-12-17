
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <format>

#include "common/defs/ast.hpp"
#include "common/defs/path.hpp"
#include "common/log.hpp"
#include "context/module.hpp"

namespace context {

    class Deps {
    private:
        Module& module_;

    private:
        std::vector<Path> paths_ = {};

        // Process

        // └─ Entry

        void Process(Program& node);

        // └─ Pattern

        void Process(ConstPattern& node);
        void Process(StructPattern& node);

        // └─ Expr

        void Process(BlockExpr& node);
        void Process(TypeExpr& node);
        void Process(DeclExpr& node);
        void Process(RefExpr& node);
        void Process(OperExpr& node);
        void Process(RangeExpr& node);
        void Process(ArrayLitExpr& node);
        void Process(FnExpr& node);
        void Process(FnCallExpr& node);
        void Process(MethodCallExpr& node);
        void Process(StructDeclExpr& node);
        void Process(StructLitExpr& node);
        void Process(FieldInitExpr& node);
        void Process(FieldAccessExpr& node);
        void Process(EnumDeclExpr& node);
        void Process(TupleLitExpr& node);
        void Process(MatchBranchExpr& node);
        void Process(PathExpr& node);
        void Process(UseExpr& node);

        // └─ Stmt

        void Process(ExprStmt& node);
        void Process(AssignStmt& node);
        void Process(CondStmt& node);
        void Process(MatchStmt& node);
        void Process(ReturnSignalStmt& node);
        void Process(ForStmt& node);
        void Process(WhileStmt& node);

        // └─ Common

        void Process(Exprs& node);

    public:
        Deps(Module& module)
        :   module_(module) {}

        const std::vector<Path>& paths() const { return paths_; }

    public:
        // Process

        void Process(AstNode& node) {
            switch (node.type_) {

                // Entry
                case AstNode::Type::Program:            Process((Program&)node);            return;

                // Const
                case AstNode::Type::NumConst:
                case AstNode::Type::BoolConst:
                case AstNode::Type::CharConst:
                case AstNode::Type::StringConst:
                    return;

                // Pattern
                case AstNode::Type::AnyPattern:         return;
                case AstNode::Type::ConstPattern:       Process((ConstPattern&)node);       return;
                case AstNode::Type::StructPattern:      Process((StructPattern&)node);      return;

                // Expr
                case AstNode::Type::BlockExpr:          Process((BlockExpr&)node);          return;
                case AstNode::Type::TypeExpr:           Process((TypeExpr&)node);           return;
                case AstNode::Type::DeclExpr:           Process((DeclExpr&)node);           return;
                case AstNode::Type::IdExpr:             return;
                case AstNode::Type::RefExpr:            Process((RefExpr&)node);            return;
                case AstNode::Type::OperExpr:           Process((OperExpr&)node);           return;
                case AstNode::Type::RangeExpr:          Process((RangeExpr&)node);          return;
                case AstNode::Type::ArrayLitExpr:       Process((ArrayLitExpr&)node);       return;
                case AstNode::Type::FnExpr:             Process((FnExpr&)node);             return;
                case AstNode::Type::FnCallExpr:         Process((FnCallExpr&)node);         return;
                case AstNode::Type::MethodCallExpr:     Process((MethodCallExpr&)node);     return;
                case AstNode::Type::StructDeclExpr:     Process((StructDeclExpr&)node);     return;
                case AstNode::Type::StructLitExpr:      Process((StructLitExpr&)node);      return;
                case AstNode::Type::FieldInitExpr:      Process((FieldInitExpr&)node);      return;
                case AstNode::Type::FieldAccessExpr:    Process((FieldAccessExpr&)node);    return;
                case AstNode::Type::EnumDeclExpr:       Process((EnumDeclExpr&)node);       return;
                case AstNode::Type::TupleLitExpr:       Process((TupleLitExpr&)node);       return;
                case AstNode::Type::MatchBranchExpr:    Process((MatchBranchExpr&)node);    return;
                case AstNode::Type::PathExpr:           Process((PathExpr&)node);           return;
                case AstNode::Type::UseExpr:            Process((UseExpr&)node);            return;

                // Stmt
                case AstNode::Type::ExprStmt:           Process((ExprStmt&)node);           return;
                case AstNode::Type::AssignStmt:         Process((AssignStmt&)node);         return;
                case AstNode::Type::CondStmt:           Process((CondStmt&)node);           return;
                case AstNode::Type::MatchStmt:          Process((MatchStmt&)node);          return;
                case AstNode::Type::LoopSignalStmt:     return;
                case AstNode::Type::ReturnSignalStmt:   Process((ReturnSignalStmt&)node);   return;
                case AstNode::Type::ForStmt:            Process((ForStmt&)node);            return;
                case AstNode::Type::WhileStmt:          Process((WhileStmt&)node);          return;

                // Common
                case AstNode::Type::Exprs:              Process((Exprs&)node);              return;

                default: {
                    throw LogErr(LogStage::Undefined, std::format(
                        "unhandled ast node '{}'",
                        node.TypeName()
                    ));
                }
            }
        }
    };
}
