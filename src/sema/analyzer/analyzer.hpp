
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <functional>

#include "common/defs/ast.hpp"
#include "context/module.hpp"
#include "sema/defs/var.hpp"
#include "sema/defs/fn.hpp"

namespace sema {

    class Analyzer {
    private:
        // Table

        VarScope            var_scope_;             // scope variable table
        ModuleConstantScope module_const_scope_;    // global module constant table
        TypeScope           type_scope_;            // global type scope
        FnScope&            fn_scope_;              // global function scope

        // Function

        size_t fn_nest_ = 0;                        // the nesting depth of the function being processed

        // Module

        const context::Module* module_ = nullptr;

        // Pattern

        struct PatternResult {
            bool                   always_match_ = false;
            std::optional<int64_t> case_value_   = std::nullopt;
        };

    private:
        // Declare

        void Declare(DeclExpr& node);
        void Declare(FnExpr& node, FnScope& fn_scope);
        void Declare(StructDeclExpr& node);
        void Declare(EnumDeclExpr& node);

        void Declare(Program& node);

        // Process

        void Process(BlockExpr& node, const std::function<void()>& on_scope_ready = nullptr);
        void Process(TypeExpr& node);
        void Process(DeclExpr& node);
        void Process(IdExpr& node);
        void Process(RefExpr& node);
        void Process(OperExpr& node);
        void Process(RangeExpr& node);
        void Process(ArrayLitExpr& node);
        void Process(FnExpr& node);
        void Process(FnCallExpr& node);
        void Process(MethodCallExpr& node);
        void Process(StructDeclExpr& node);
        void Process(StructLitExpr& node);
        void Process(FieldAccessExpr& node);
        void Process(EnumDeclExpr& node);
        void Process(TupleLitExpr& node);
        void Process(PathExpr& node);

        void Process(NumConst& node);
        void Process(BoolConst& node);
        void Process(CharConst& node);
        void Process(StringConst& node);

        void Process(ExprStmt& node);
        void Process(AssignStmt& node);
        void Process(CondStmt& node);
        void Process(MatchStmt& node);
        void Process(ReturnSignalStmt& node);
        void Process(ForStmt& node);
        void Process(WhileStmt& node);

        void Process(Program& node);

    public:
        Analyzer(FnScope& fn_scope) : fn_scope_(fn_scope) {}

        ModuleConstantScope& module_const_scope() { return module_const_scope_; }
        TypeScope&           type_scope()         { return type_scope_; }
        FnScope&             fn_scope()           { return fn_scope_; }

    public:
        // Utility

        // └─ Builtin

        void BuiltinFnRegister();

        // └─ Module

        void ModuleSet(const context::Module& module) { module_ = &module; }

        bool ModuleConstantStructureCheck(Expr& node);
        bool ModuleConstantTypeSupported(Type* type);

        // └─ Type

        bool AssignableCheck(Type* from, Type* to);

        // └─ Pattern

        PatternResult PatternCheck(Pattern& node, Type* target_type);

        // Declare

        void Declare(AstNode& node) {
            switch (node.type_) {
                case AstNode::Type::DeclExpr:           Declare((DeclExpr&)node);           return;
                case AstNode::Type::FnExpr:             Declare((FnExpr&)node, fn_scope_);  return;
                case AstNode::Type::StructDeclExpr:     Declare((StructDeclExpr&)node);     return;
                case AstNode::Type::EnumDeclExpr:       Declare((EnumDeclExpr&)node);       return;

                case AstNode::Type::Program:            Declare((Program&)node);            return;

                default: return;
            }
        }

        // Process

        void Process(AstNode& node) {
            switch (node.type_) {
                case AstNode::Type::BlockExpr:          Process((BlockExpr&)node);          return;
                case AstNode::Type::TypeExpr:           Process((TypeExpr&)node);           return;
                case AstNode::Type::DeclExpr:           Process((DeclExpr&)node);           return;
                case AstNode::Type::IdExpr:             Process((IdExpr&)node);             return;
                case AstNode::Type::RefExpr:            Process((RefExpr&)node);            return;
                case AstNode::Type::OperExpr:           Process((OperExpr&)node);           return;
                case AstNode::Type::RangeExpr:          Process((RangeExpr&)node);          return;
                case AstNode::Type::ArrayLitExpr:       Process((ArrayLitExpr&)node);       return;
                case AstNode::Type::FnExpr:             Process((FnExpr&)node);             return;
                case AstNode::Type::FnCallExpr:         Process((FnCallExpr&)node);         return;
                case AstNode::Type::MethodCallExpr:     Process((MethodCallExpr&)node);     return;
                case AstNode::Type::StructDeclExpr:     Process((StructDeclExpr&)node);     return;
                case AstNode::Type::StructLitExpr:      Process((StructLitExpr&)node);      return;
                case AstNode::Type::FieldAccessExpr:    Process((FieldAccessExpr&)node);    return;
                case AstNode::Type::EnumDeclExpr:       Process((EnumDeclExpr&)node);       return;
                case AstNode::Type::TupleLitExpr:       Process((TupleLitExpr&)node);       return;
                case AstNode::Type::PathExpr:           Process((PathExpr&)node);           return;

                case AstNode::Type::NumConst:           Process((NumConst&)node);           return;
                case AstNode::Type::BoolConst:          Process((BoolConst&)node);          return;
                case AstNode::Type::CharConst:          Process((CharConst&)node);          return;
                case AstNode::Type::StringConst:        Process((StringConst&)node);        return;

                case AstNode::Type::ExprStmt:           Process((ExprStmt&)node);           return;
                case AstNode::Type::AssignStmt:         Process((AssignStmt&)node);         return;
                case AstNode::Type::CondStmt:           Process((CondStmt&)node);           return;
                case AstNode::Type::MatchStmt:          Process((MatchStmt&)node);          return;
                case AstNode::Type::ReturnSignalStmt:   Process((ReturnSignalStmt&)node);   return;
                case AstNode::Type::ForStmt:            Process((ForStmt&)node);            return;
                case AstNode::Type::WhileStmt:          Process((WhileStmt&)node);          return;

                case AstNode::Type::Program:            Process((Program&)node);            return;

                default: return;
            }
        }
    };
}
