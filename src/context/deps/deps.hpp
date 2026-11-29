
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
                case AstType::Program:          Process((Program&)node);          return;

                // Const
                case AstType::NumConst:
                case AstType::BoolConst:
                case AstType::CharConst:
                case AstType::StringConst:
                    return;

                // Pattern
                case AstType::ConstPattern:     Process((ConstPattern&)node);     return;
                case AstType::WildcardPattern:  return;
                case AstType::StructPattern:    Process((StructPattern&)node);    return;

                // Expr
                case AstType::BlockExpr:        Process((BlockExpr&)node);        return;
                case AstType::TypeExpr:         Process((TypeExpr&)node);         return;
                case AstType::DeclExpr:         Process((DeclExpr&)node);         return;
                case AstType::IdExpr:           return;
                case AstType::RefExpr:          Process((RefExpr&)node);          return;
                case AstType::OperExpr:         Process((OperExpr&)node);         return;
                case AstType::RangeExpr:        Process((RangeExpr&)node);        return;
                case AstType::ArrayLitExpr:     Process((ArrayLitExpr&)node);     return;
                case AstType::FnExpr:           Process((FnExpr&)node);           return;
                case AstType::FnCallExpr:       Process((FnCallExpr&)node);       return;
                case AstType::MethodCallExpr:   Process((MethodCallExpr&)node);   return;
                case AstType::StructDeclExpr:   Process((StructDeclExpr&)node);   return;
                case AstType::StructLitExpr:    Process((StructLitExpr&)node);    return;
                case AstType::FieldInitExpr:    Process((FieldInitExpr&)node);    return;
                case AstType::FieldAccessExpr:  Process((FieldAccessExpr&)node);  return;
                case AstType::EnumDeclExpr:     Process((EnumDeclExpr&)node);     return;
                case AstType::MatchBranchExpr:  Process((MatchBranchExpr&)node);  return;
                case AstType::PathExpr:         Process((PathExpr&)node);         return;
                case AstType::UseExpr:          Process((UseExpr&)node);          return;

                // Stmt
                case AstType::ExprStmt:         Process((ExprStmt&)node);         return;
                case AstType::AssignStmt:       Process((AssignStmt&)node);       return;
                case AstType::CondStmt:         Process((CondStmt&)node);         return;
                case AstType::MatchStmt:        Process((MatchStmt&)node);        return;
                case AstType::LoopSignalStmt:   return;
                case AstType::ReturnSignalStmt: Process((ReturnSignalStmt&)node); return;
                case AstType::ForStmt:          Process((ForStmt&)node);          return;
                case AstType::WhileStmt:        Process((WhileStmt&)node);        return;

                // Common
                case AstType::Exprs:            Process((Exprs&)node);            return;

                default:
                    throw LogErr(LogStage::Undefined, std::format(
                        "unhandled ast node '{}' while scanning dependencies",
                        node.TypeName()
                    ));
            }
        }
    };
}
