
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "context/deps/deps.hpp"

namespace context {

    // Process

    // └─ Entry

    void Deps::Process(Program& node) {
        for (auto& child : node.children_) Process(*child);
    }

    // └─ Pattern

    void Deps::Process(ConstPattern& node) {
        if (node.value_) Process(*node.value_);
    }

    void Deps::Process(StructPattern& node) {
        if (node.lit_type_) Process(*node.lit_type_);

        for (auto& field : node.fields_) {
            if (field.pattern_) Process(*field.pattern_);
        }
    }

    // └─ Expr

    void Deps::Process(BlockExpr& node) {
        for (auto& child : node.children_) Process(*child);
    }

    void Deps::Process(TypeExpr& node) {
        if (!node.basic_type_.IsEmpty()) {
            paths_.emplace_back(node.basic_type_);
        }

        for (auto& t : node.tuple_types_) {
            if (t) Process(*t);
        }

        if (node.params_) Process(*node.params_);
    }

    void Deps::Process(DeclExpr& node) {
        if (node.decl_type_) Process(*node.decl_type_);
        if (node.value_)     Process(*node.value_);
    }

    void Deps::Process(RefExpr& node) {
        if (node.target_) Process(*node.target_);
    }

    void Deps::Process(OperExpr& node) {
        if (node.lexpr_) Process(*node.lexpr_);
        if (node.rexpr_) Process(*node.rexpr_);
    }

    void Deps::Process(RangeExpr& node) {
        if (node.lexpr_) Process(*node.lexpr_);
        if (node.rexpr_) Process(*node.rexpr_);
        if (node.step_)  Process(*node.step_);
    }

    void Deps::Process(ArrayLitExpr& node) {
        if (node.elems_) Process(*node.elems_);
    }

    void Deps::Process(FnExpr& node) {
        if (node.return_type_) Process(*node.return_type_);
        if (node.params_)      Process(*node.params_);
        if (node.body_)        Process(*node.body_);
    }

    void Deps::Process(FnCallExpr& node) {
        if (node.callee_) Process(*node.callee_);
        if (node.args_)   Process(*node.args_);
    }

    void Deps::Process(MethodCallExpr& node) {
        if (node.caller_) Process(*node.caller_);
        if (node.callee_) Process(*node.callee_);
        if (node.args_)   Process(*node.args_);
    }

    void Deps::Process(StructDeclExpr& node) {
        if (node.body_) Process(*node.body_);
    }

    void Deps::Process(StructLitExpr& node) {
        if (node.lit_type_) Process(*node.lit_type_);
        if (node.body_)     Process(*node.body_);
    }

    void Deps::Process(FieldInitExpr& node) {
        if (node.id_)    Process(*node.id_);
        if (node.value_) Process(*node.value_);
    }

    void Deps::Process(FieldAccessExpr& node) {
        if (node.base_)  Process(*node.base_);
        if (node.field_) Process(*node.field_);
    }

    void Deps::Process(EnumDeclExpr& node) {
        if (node.body_) Process(*node.body_);
    }

    void Deps::Process(TupleLitExpr& node) {
        if (node.elems_) Process(*node.elems_);
    }

    void Deps::Process(MatchBranchExpr& node) {
        if (node.pattern_) Process(*node.pattern_);
        if (node.body_)    Process(*node.body_);
    }

    void Deps::Process(PathExpr& node) {
        Path path = {};
        for (auto& seg : node.segments_) {
            path.Add(seg->name_);
        }
        paths_.emplace_back(std::move(path));
    }

    void Deps::Process(UseExpr& node) {
        if (node.path_) {
            Process(*node.path_);

            Path namespaces = {};
            for (auto& seg : node.path_->segments_) {
                namespaces.Add(seg->name_);
            }

            auto& aliases = module_.namespaces_alias();
            auto& alias   = namespaces.Back();
            auto  it      = aliases.find(alias);
            if (it != aliases.end() && it->second != namespaces) {
                throw LogErr(LogStage::Context, std::format(
                    "redefinition of alias '{}' in same module", alias
                ), node.loc_);
            }
            aliases[alias] = namespaces;
        }
    }

    // └─ Stmt

    void Deps::Process(ExprStmt& node) {
        if (node.expr_) Process(*node.expr_);
    }

    void Deps::Process(AssignStmt& node) {
        if (node.target_) Process(*node.target_);
        if (node.value_)  Process(*node.value_);
    }

    void Deps::Process(CondStmt& node) {
        if (node.cond_) Process(*node.cond_);
        if (node.then_) Process(*node.then_);
        if (node.next_) Process(*node.next_);
    }

    void Deps::Process(MatchStmt& node) {
        if (node.target_) Process(*node.target_);
        if (node.body_)   Process(*node.body_);
    }

    void Deps::Process(ReturnSignalStmt& node) {
        if (node.value_) Process(*node.value_);
    }

    void Deps::Process(ForStmt& node) {
        if (node.iter_) Process(*node.iter_);
        if (node.data_) Process(*node.data_);
        if (node.body_) Process(*node.body_);
    }

    void Deps::Process(WhileStmt& node) {
        if (node.cond_) Process(*node.cond_);
        if (node.body_) Process(*node.body_);
    }

    // └─ Common

    void Deps::Process(Exprs& node) {
        for (auto& e : node.exprs_) Process(*e);
    }
}
