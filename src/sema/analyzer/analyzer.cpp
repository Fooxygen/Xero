
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <limits>

#include "sema/defs/const.hpp"
#include "sema/analyzer/analyzer.hpp"

namespace sema {

    // Declare

    // └─ Expr

    void Analyzer::Declare(FnExpr& node, FnScope& fn_scope) {
        node.resolved_type_ = TypeTable::none_;

        // Return Type
        if (node.return_type_) {
            Process(*node.return_type_);
            node.return_resolved_type_ = node.return_type_->resolved_type_;
        }
        else {
            node.return_resolved_type_ = TypeTable::none_;
        }

        // Params Type
        std::vector<Type*> params_type = {};
        for (auto& e : node.params_->exprs_) {
            auto declexpr = (DeclExpr*)e.get();
            Process(*declexpr->decl_type_);     // a variable will be added incorrectly if Process(declexpr) is called

            declexpr->resolved_type_ = declexpr->decl_type_->resolved_type_;
            params_type.emplace_back(declexpr->resolved_type_);
        }

        // Overload
        node.overload_ = fn_scope.Add(
            node.name_, FnOverload(node.return_resolved_type_, params_type), node.loc_
        );
    }

    void Analyzer::Declare(StructDeclExpr& node) {
        // Path
        Path path = module_->namespaces();
        path.Add(node.name_);
        auto path_print = path.Print();

        // Type
        auto* type_raw = TypeTable::StructTypeSet(path_print, node.loc_);
        type_scope_.Declare(node.name_, type_raw);
        {
            type_raw->method_table().Add(type_protocol::kCopy,    FnOverload(type_raw));
            type_raw->method_table().Add(type_protocol::kRelease, FnOverload(TypeTable::none_));
        }
        node.resolved_type_ = type_raw;
    }

    void Analyzer::Declare(EnumDeclExpr& node) {
        // Path
        Path path = module_->namespaces();
        path.Add(node.name_);
        auto path_print = path.Print();

        // Type
        auto* type_raw = TypeTable::EnumTypeSet(path_print, node.loc_);
        type_scope_.Declare(node.name_, type_raw);
        {
            type_raw->method_table().Add(type_protocol::kCopy,    FnOverload(type_raw));
            type_raw->method_table().Add(type_protocol::kRelease, FnOverload(TypeTable::none_));
        }
        node.resolved_type_ = type_raw;
    }

    // └─ Common

    void Analyzer::Declare(DeclExpr& node) {
        // Module Inference
        if (!node.decl_type_) {
            throw LogErr(LogStage::Sema,
                "inferred declaration must not be at module scope", node.loc_
            );
        }

        // Module Constant
        if (node.modifier_ & VarModifier::Const) {
            if (!node.value_) {
                throw LogErr(LogStage::Sema, "constant must have an initializer", node.loc_);
            }

            module_const_scope_.Declare(node.id_, &node);
        }

        // Module Variable
        else {
            throw LogErr(LogStage::Sema, "unsupported module variable", node.loc_);
        }

        Process(*node.decl_type_);
        node.resolved_type_ = node.decl_type_->resolved_type_;
    }

    void Analyzer::Declare(Program& node) {
        auto& node_children = ((BlockExpr&)node).children_;

        // Decl
        for (auto& child : node_children) {
            if (child->type_ == AstNode::Type::StructDeclExpr) Declare((StructDeclExpr&)*child);
            if (child->type_ == AstNode::Type::EnumDeclExpr)   Declare((EnumDeclExpr&)*child);
        }

        // Member Decl
        bool has_enum_decl = false;
        for (auto& child : node_children) {
            if      (child->type_ == AstNode::Type::StructDeclExpr) {
                auto& struct_decl = (StructDeclExpr&)*child;
                auto* struct_type = (StructType*)struct_decl.resolved_type_;

                // Members
                for (auto& member : struct_decl.body_->children_) {
                    // Method
                    if (member->type_ == AstNode::Type::FnExpr) {
                        auto& fnexpr = (FnExpr&)*member;

                        // Constructor
                        if (fnexpr.name_ == type_protocol::kMake) {
                            Declare(fnexpr, struct_type->constructor_table());
                        }

                        // Method
                        else {
                            Declare(fnexpr, struct_type->method_table());
                        }
                    }

                    // Field
                    else {
                        auto& field_stmt = (ExprStmt&)*member;
                        auto& field_decl = (DeclExpr&)*field_stmt.expr_;

                        Process(*field_decl.decl_type_);
                        auto* field_type  = field_decl.decl_type_->resolved_type_;
                        auto  field_index = struct_type->fields().size();

                        // Redefinition
                        if (!struct_type->field_indices().emplace(field_decl.id_, field_index).second) {
                            throw LogErr(LogStage::Sema, std::format(
                                "redefinition of field '{}' in struct '{}'",
                                field_decl.id_, struct_type->name()
                            ), field_decl.loc_);
                        }
                        struct_type->fields().emplace_back(StructField{field_decl.id_, field_type, field_index});
                    }
                }

                // Type Protocol Methods
                {
                    // Default Constructor
                    if (!struct_type->constructor_table().LookupTry(type_protocol::kMake)) {
                        struct_type->constructor_table().Add(type_protocol::kMake, FnOverload(struct_type));
                    }
                }
            }
            else if (child->type_ == AstNode::Type::EnumDeclExpr) {
                has_enum_decl = true;

                auto& enum_decl = (EnumDeclExpr&)*child;
                auto* enum_type = (EnumType*)enum_decl.resolved_type_;

                // Members
                for (auto& member : enum_decl.body_->children_) {
                    // Method
                    if (member->type_ == AstNode::Type::FnExpr) {
                        auto& fnexpr = (FnExpr&)*member;

                        // Constructor
                        if (fnexpr.name_ == type_protocol::kMake) {
                            Declare(fnexpr, enum_type->constructor_table());
                        }

                        // Redefinition
                        else {
                            if (fnexpr.name_ == type_protocol::kCopy || fnexpr.name_ == type_protocol::kRelease ||
                                fnexpr.name_ == type_protocol::kEq   || fnexpr.name_ == type_protocol::kNeq     ||
                                fnexpr.name_ == type_protocol::kCast || fnexpr.name_ == type_protocol::kPrint
                            ) {
                                throw LogErr(LogStage::Sema, std::format(
                                    "redefinition of type protocol method '{}' in enum '{}'",
                                    fnexpr.name_, enum_type->name()
                                ), fnexpr.loc_);
                            }

                            Declare(fnexpr, enum_type->method_table());
                        }
                    }

                    // Variant
                    else {
                        auto& variant_stmt   = (ExprStmt&)*member;
                        auto& variant_id    = (IdExpr&)*variant_stmt.expr_;
                        auto  variant_index = enum_type->variants().size();
                        auto  variant_max   = static_cast<size_t>(std::numeric_limits<int32_t>::max());

                        if (variant_index >= variant_max) {
                            throw LogErr(LogStage::Sema, std::format(
                                "enum '{}' expects at most {} variants, got {}",
                                enum_type->name(), variant_max, variant_index + 1
                            ), variant_id.loc_);
                        }
                        if (!enum_type->variant_indices().emplace(variant_id.name_, variant_index).second) {
                            throw LogErr(LogStage::Sema, std::format(
                                "redefinition of variant '{}' in enum '{}'",
                                variant_id.name_, enum_type->name()
                            ), variant_id.loc_);
                        }
                        enum_type->variants().emplace_back(EnumVariant{variant_id.name_, variant_index});
                    }
                }

                // Type Protocol Methods
                {
                    enum_type->method_table().Add(type_protocol::kEq,    FnOverload(TypeTable::bool_, { enum_type }));
                    enum_type->method_table().Add(type_protocol::kNeq,   FnOverload(TypeTable::bool_, { enum_type }));
                    enum_type->method_table().Add(type_protocol::kCast,  FnOverload(TypeTable::i32_,  {}, std::nullopt, FnModifier::CastLossy));
                    enum_type->method_table().Add(type_protocol::kCast,  FnOverload(TypeTable::i64_,  {}, std::nullopt, FnModifier::CastLossy));
                    enum_type->method_table().Add(type_protocol::kPrint, FnOverload(TypeTable::none_));

                    // Default Constructor
                    if (!enum_type->constructor_table().LookupTry(type_protocol::kMake)) {
                        enum_type->constructor_table().Add(type_protocol::kMake, FnOverload(enum_type));
                    }
                }
            }
        }
        if (has_enum_decl) TypeTable::CastRecompute();

        // Other
        for (auto& child : node_children) {
            if (child->type_ == AstNode::Type::ExprStmt) {
                auto& stmt = (ExprStmt&)*child;
                if (stmt.expr_->type_ == AstNode::Type::DeclExpr) {
                    Declare((DeclExpr&)*stmt.expr_);
                }
                continue;
            }
            if (child->type_ != AstNode::Type::StructDeclExpr &&
                child->type_ != AstNode::Type::EnumDeclExpr
            ) {
                Declare(*child);
            }
        }
    }

    // Process

    // └─ Expr

    void Analyzer::Process(BlockExpr& node, const std::function<void()>& on_scope_ready) {
        node.resolved_type_ = TypeTable::none_;

        var_scope_.Push();
        if (on_scope_ready) on_scope_ready();

        try {
            for (auto& child : node.children_) Process(*child);
        }
        catch (...) {
            var_scope_.Pop();
            throw;
        }

        var_scope_.Pop();
    }

    void Analyzer::Process(TypeExpr& node) {
        auto& aliases       = module_->namespaces_alias();
        Type* type_resolved = nullptr;

        // Tuple Type
        if (!node.tuple_types_.empty()) {
            std::vector<Type*> elems = {};
            for (auto& t : node.tuple_types_) {
                Process(*t);
                elems.emplace_back(t->resolved_type_);
            }
            type_resolved = TypeTable::TupleTypeGet(elems, node.loc_);
        }

        // Basic Type
        else if (!node.params_) {
            type_resolved = type_scope_.Resolve(node.basic_type_, aliases, node.loc_);
        }

        // Parametric Type
        else {
            auto type_basic = type_scope_.Resolve(node.basic_type_, aliases, node.loc_);
            std::vector<Type*> params_type = {};
            for (auto& e : node.params_->exprs_) {
                if      (auto typeexpr = dynamic_cast<TypeExpr*>(e.get())) {
                    Process(*typeexpr);
                    params_type.emplace_back(typeexpr->resolved_type_);
                }
                else if (auto idexpr   = dynamic_cast<IdExpr*>(e.get())) {
                    Path param_path = {};
                    param_path.Add(idexpr->name_);
                    params_type.emplace_back(type_scope_.Resolve(param_path, aliases, idexpr->loc_));
                }
                else {
                    throw LogErr(LogStage::Sema, std::format(
                        "type parameter must be a type, not '{}'", e->TypeName()
                    ), e->loc_);
                }
            }

            if (params_type.empty())
                type_resolved = type_basic;
            else
                type_resolved = TypeTable::ParametricTypeGet(type_basic, params_type, node.loc_);
        }

        // Reference Type
        if (node.is_referred_) {
            type_resolved = TypeTable::ReferenceTypeGet(type_resolved);
        }

        node.resolved_type_ = type_resolved;
    }

    void Analyzer::Process(DeclExpr& node) {
        // Destructure
        if (!node.tuple_ids_.empty()) {
            if (node.modifier_ & VarModifier::Const) {
                throw LogErr(LogStage::Sema,
                    "destructuring declaration must be a variable", node.loc_
                );
            }

            // Value
            Process(*node.value_);
            auto* value_type = node.value_->resolved_type_->ReferenceUnwrap();
            auto* tuple_type = dynamic_cast<TupleType*>(value_type);

            if (!tuple_type) {
                throw LogErr(LogStage::Sema, std::format(
                    "destructuring source must be a tuple type, not '{}'", value_type->name()
                ), node.value_->loc_);
            }
            if (tuple_type->elems().size() != node.tuple_ids_.size()) {
                throw LogErr(LogStage::Sema, std::format(
                    "tuple type '{}' expects {} elements, got {}",
                    tuple_type->name(), tuple_type->elems().size(), node.tuple_ids_.size()
                ), node.loc_);
            }

            for (size_t i = 0; i < node.tuple_ids_.size(); i++) {
                if (node.tuple_ids_[i] == "_") continue;    // omit
                var_scope_.Declare(std::make_unique<Var>(
                    node.tuple_ids_[i], tuple_type->elems()[i], node.loc_, VarModifier::None
                ));
            }

            node.resolved_type_ = tuple_type;
            return;
        }

        // Decl Type
        if (node.decl_type_) {
            Process(*node.decl_type_);
            node.resolved_type_ = node.decl_type_->resolved_type_;

            // Expected Type
            if (node.value_) {
                node.value_->expected_type_ = node.resolved_type_->ReferenceUnwrap();
            }
        }

        // Inferred Type
        else {
            // Constant: const x := 3;
            if (node.modifier_ & VarModifier::Const) {
                throw LogErr(LogStage::Sema,
                    "inferred declaration must be a variable", node.loc_
                );
            }

            Process(*node.value_);
            node.resolved_type_ = node.value_->resolved_type_;
        }

        // Constant
        if (node.modifier_ & VarModifier::Const) {
            // Module
            if (fn_nest_ == 0) {
                // Reference Type
                if (node.decl_type_->is_referred_) {
                    throw LogErr(LogStage::Sema, "module constant cannot have a reference type", node.loc_);
                }

                Process(*node.value_);

                if (!AssignableCheck(node.value_->resolved_type_, node.decl_type_->resolved_type_)) {
                    throw LogErr(LogStage::Sema, std::format(
                        "type '{}' is not assignable to '{}'",
                        node.value_->resolved_type_->name(),
                        node.decl_type_->resolved_type_->name()
                    ), node.value_->loc_);
                }

                if (!ModuleConstantStructureCheck(*node.value_)) {
                    throw LogErr(LogStage::Sema, "module constant initializer must be a constant expression", node.value_->loc_);
                }

                if (!ModuleConstantTypeSupported(node.decl_type_->resolved_type_)) {
                    throw LogErr(LogStage::Sema, std::format(
                        "unsupported module constant type '{}'",
                        node.decl_type_->resolved_type_->name()
                    ), node.loc_);
                }

                return;
            }

            // Local
            else {
                if (!node.value_) {
                    throw LogErr(LogStage::Sema, "constant must have an initializer", node.loc_);
                }
            }
        }

        // Type-Specific Check
        {
            // struct
            if (auto* struct_type = dynamic_cast<StructType*>(node.resolved_type_)) {
                auto* litexpr = node.value_
                    ? dynamic_cast<StructLitExpr*>(node.value_.get())
                    : nullptr;

                // Reference Field
                {
                    std::vector<size_t> fields = {};
                    for (auto& field : struct_type->fields()) {
                        if (field.type_->kind() == Type::Kind::Reference) {
                            fields.emplace_back(field.index_);
                        }
                    }

                    if (!fields.empty()) {
                        if (!litexpr) {
                            throw LogErr(LogStage::Sema, std::format(
                                "struct '{}' with reference field must be initialized with a struct literal",
                                struct_type->name()
                            ), node.loc_);
                        }

                        std::vector<uint8_t> fields_initialized(struct_type->fields().size(), false);
                        for (auto& child : litexpr->body_->children_) {
                            if (auto* initexpr = dynamic_cast<FieldInitExpr*>(child.get())) {
                                auto it = struct_type->field_indices().find(initexpr->id_->name_);
                                if (it != struct_type->field_indices().end()) {
                                    fields_initialized[it->second] = true;
                                }
                            }
                        }
                        for (size_t index : fields) {
                            if (!fields_initialized[index]) {
                                throw LogErr(LogStage::Sema, std::format(
                                    "reference field '{}' of struct '{}' must be initialized",
                                    struct_type->fields()[index].name_, struct_type->name()
                                ), node.loc_);
                            }
                        }
                    }
                }
            }
        }

        // Assignable Check
        {
            if (node.decl_type_) {
                // Reference Type
                if (node.decl_type_->is_referred_) {
                    // x: i32& = &y;
                    if (node.value_)  {
                        if (!dynamic_cast<RefExpr*>(node.value_.get())) {
                            throw LogErr(LogStage::Sema, std::format(
                                "reference type '{}' must be initialized with '&identifier'",
                                node.decl_type_->resolved_type_->name()
                            ), node.value_->loc_);
                        }

                        Process(*node.value_);

                        if (!AssignableCheck(node.value_->resolved_type_, node.decl_type_->resolved_type_)) {
                            throw LogErr(LogStage::Sema, std::format(
                                "type '{}' is not assignable to '{}'",
                                node.value_->resolved_type_->name(),
                                node.decl_type_->resolved_type_->name()
                            ), node.value_->loc_);
                        }
                    }

                    // x: i32&;
                    else {
                        throw LogErr(LogStage::Sema, "reference type must have an initializer", node.loc_);
                    }
                }

                // Non-Reference Type
                else {
                    if (node.value_) {
                        Process(*node.value_);

                        if (!AssignableCheck(node.value_->resolved_type_, node.decl_type_->resolved_type_)) {
                            throw LogErr(LogStage::Sema, std::format(
                                "type '{}' is not assignable to '{}'",
                                node.value_->resolved_type_->name(),
                                node.decl_type_->resolved_type_->name()
                            ), node.value_->loc_);
                        }
                    }
                }
            }
        }

        // Declare
        var_scope_.Declare(std::make_unique<Var>(
            node.id_, node.resolved_type_, node.loc_, node.modifier_
        ));
    }

    void Analyzer::Process(IdExpr& node) {
        if (auto variable        = var_scope_.LookupTry(node.name_)) {
            node.resolved_type_ = variable->type_;
            return;
        }
        if (auto module_constant = module_const_scope_.LookupTry(
            Path::Resolve({ node.name_ }, module_->namespaces_alias())
        )) {
            node.module_const_decl_ = module_constant;
            node.resolved_type_     = module_constant->resolved_type_;
            return;
        }

        throw LogErr(LogStage::Sema, std::format(
            "undefined identifier '{}'", node.name_
        ), node.loc_);
    }

    void Analyzer::Process(RefExpr& node) {
        if (auto idexpr = dynamic_cast<IdExpr*>(node.target_.get())) {
            Process(*node.target_);
            auto var = var_scope_.LookupTry(idexpr->name_);

            if (idexpr->module_const_decl_ ||                       // module constant
                (var && (var->modifier_ & VarModifier::Const)))     // local  constant
            {
                throw LogErr(LogStage::Sema, std::format(
                    "cannot make a reference to constant '{}'", idexpr->name_
                ), node.loc_);
            }

            node.resolved_type_ = TypeTable::ReferenceTypeGet(node.target_->resolved_type_->ReferenceUnwrap());
            return;
        }

        throw LogErr(LogStage::Sema, "reference target must be an identifier", node.loc_);
    }

    void Analyzer::Process(OperExpr& node) {
        using enum OperType;

        // Unary
        Process(*node.lexpr_);
        {
            if (node.oper_type_ == Neg) {
                auto ltype           = node.lexpr_->resolved_type_->ReferenceUnwrap();
                auto method          = TypeTable::MethodLookup(ltype, type_protocol::kNeg, node.loc_);
                auto method_overload = method->OverloadLookup(ltype, {}, node.loc_);
                node.resolved_type_  = method_overload->return_type();
                return;
            }
            if (node.oper_type_ == Not) {
                node.resolved_type_ = TypeTable::bool_;
                return;
            }
        }

        // Binary
        Process(*node.rexpr_);
        {
            // Pick: a[b]
            if (node.oper_type_ == Pick) {
                auto caller_type = node.lexpr_->resolved_type_;
                auto idx_type    = node.rexpr_->resolved_type_->ReferenceUnwrap();

                auto method          = TypeTable::MethodLookup(caller_type, type_protocol::kPick, node.loc_);
                auto method_overload = method->OverloadLookup(caller_type, { idx_type }, node.loc_);
                node.resolved_type_  = method_overload->return_type();

                return;
            }

            // XXX
            // Normal: a oper b
            {
                auto ltype  = node.lexpr_->resolved_type_->ReferenceUnwrap();
                auto rtype  = node.rexpr_->resolved_type_->ReferenceUnwrap();
                if (auto com_type = TypeTable::CommonTypeGet({ ltype, rtype })) {
                    switch (node.oper_type_) {
                        case Gt:
                        case Lt:
                        case Ge:
                        case Le:
                        case Eq:
                        case Neq:
                        case And:
                        case Or:
                            node.resolved_type_ = TypeTable::bool_;
                            return;

                        default:
                            node.resolved_type_ = com_type;
                            return;
                    }
                }

                // Operator Method
                std::string_view method_name = {};
                switch (node.oper_type_) {
                    case Plus:  method_name = type_protocol::kPlus;  break;
                    case Minus: method_name = type_protocol::kMinus; break;
                    case Star:  method_name = type_protocol::kStar;  break;
                    case Slash: method_name = type_protocol::kSlash; break;
                    case ModT:  method_name = type_protocol::kModt;  break;
                    case ModF:  method_name = type_protocol::kModf;  break;
                    case Gt:    method_name = type_protocol::kGt;    break;
                    case Lt:    method_name = type_protocol::kLt;    break;
                    case Ge:    method_name = type_protocol::kGe;    break;
                    case Le:    method_name = type_protocol::kLe;    break;
                    case Eq:    method_name = type_protocol::kEq;    break;
                    case Neq:   method_name = type_protocol::kNeq;   break;
                    default: break;
                }
                if (method_name.empty()) {
                    throw LogErr(LogStage::Sema, std::format(
                        "cannot make type '{}' compatible with '{}'",
                        ltype->name(), rtype->name()
                    ), node.loc_);
                }

                // Left Fallback
                auto method = TypeTable::MethodLookupTry(ltype, method_name);
                if (!method) {
                    throw LogErr(LogStage::Sema, std::format(
                        "cannot make type '{}' compatible with '{}'",
                        ltype->name(), rtype->name()
                    ), node.loc_);
                }

                auto method_overload = method->OverloadLookup(ltype, { rtype }, node.loc_);
                node.resolved_type_ = method_overload->return_type();
            }
        }
    }

    void Analyzer::Process(RangeExpr& node) {
        // Boundary
        Process(*node.lexpr_);
        Process(*node.rexpr_);
        auto boundary_type = TypeTable::CommonTypeGet({
            node.lexpr_->resolved_type_->ReferenceUnwrap(),
            node.rexpr_->resolved_type_->ReferenceUnwrap()
        });
        if (!boundary_type) {
            throw LogErr(LogStage::Sema, std::format(
                "left bound type '{}' must be compatible with right bound type '{}'",
                node.lexpr_->resolved_type_->ReferenceUnwrap()->name(),
                node.rexpr_->resolved_type_->ReferenceUnwrap()->name()
            ), node.loc_);
        }

        // Step
        auto step_type = boundary_type;
        if (node.step_) {
            Process(*node.step_);
            step_type = node.step_->resolved_type_->ReferenceUnwrap();
            if (TypeTable::CommonTypeGet({ step_type, boundary_type }) != boundary_type) {
                throw LogErr(LogStage::Sema, std::format(
                    "step type '{}' must be compatible with boundary type '{}'",
                    step_type->name(), boundary_type->name()
                ), node.loc_);
            }
        }

        node.iter_type_     = boundary_type;
        node.resolved_type_ = TypeTable::ParametricTypeGet(
            TypeTable::range_, { node.iter_type_ }, node.loc_
        );
    }

    void Analyzer::Process(ArrayLitExpr& node) {
        auto& exprs = node.elems_->exprs_;

        // Empty Elems
        if (exprs.empty()) {
            node.resolved_type_ = (
                node.expected_type_ &&
                node.expected_type_->Is("array") &&
                node.expected_type_->kind() == Type::Kind::Parametric
            )
                ? node.expected_type_
                : TypeTable::ParametricTypeGet(TypeTable::array_, {});
            return;
        }

        // Non-Empty Elems
        else {
            Type* elem_type = nullptr;
            for (size_t i = 0; i < exprs.size(); i++) {
                auto& expr = exprs[i];

                expr->expected_type_ = (
                    node.expected_type_ &&
                    node.expected_type_->Is("array") &&
                    node.expected_type_->kind() == Type::Kind::Parametric
                )
                    ? ((ParametricType*)node.expected_type_)->params_type()[0]
                    : nullptr;

                Process(*expr);

                if (i == 0) {
                    elem_type = expr->resolved_type_->ReferenceUnwrap();
                }
                else if (expr->resolved_type_->ReferenceUnwrap() != elem_type) {
                    throw LogErr(LogStage::Sema, std::format(
                        "array element type '{}' must match '{}'",
                        expr->resolved_type_->name(),
                        elem_type->name()
                    ), expr->loc_);
                }
            }

            std::vector<Type*> params_type = {};
            if (elem_type) params_type.emplace_back(elem_type);

            node.elem_type_     = elem_type;
            node.resolved_type_ = TypeTable::ParametricTypeGet(TypeTable::array_, params_type);
        }
    }

    void Analyzer::Process(FnExpr& node) {
        if (!node.return_resolved_type_) Declare(node, fn_scope_);

        // Param Binding
        if (node.body_) {
            auto& exprs  = node.params_->exprs_;
            auto* caller = node.overload_->caller_type();

            fn_nest_++;
            try {
                Process(*node.body_, [&]() {
                    // Self
                    if (caller) {
                        var_scope_.Declare(std::make_unique<Var>(
                            "self", TypeTable::ReferenceTypeGet(caller), node.loc_)
                        );
                    }

                    for (auto& expr : exprs) {
                        auto declexpr = (DeclExpr*)expr.get();
                        var_scope_.Declare(std::make_unique<Var>(
                            declexpr->id_, expr->resolved_type_, declexpr->loc_)
                        );
                    }
                });
            }
            catch (...) {
                fn_nest_--;
                throw;
            }
            fn_nest_--;
        }
    }

    void Analyzer::Process(FnCallExpr& node) {
        // Args Type
        std::vector<Type*> args_type = {};
        for (auto& expr : node.args_->exprs_) {
            Process(*expr);
            args_type.emplace_back(expr->resolved_type_);
        }

        // Callee Path
        Path callee_path = {};
        if      (auto* idexpr   = dynamic_cast<IdExpr*>(node.callee_.get())) {
            callee_path.Add(idexpr->name_);
        }
        else if (auto* pathexpr = dynamic_cast<PathExpr*>(node.callee_.get())) {
            for (auto& segment : pathexpr->segments_) {
                callee_path.Add(segment->name_);
            }

            // Alias: a::b::c::fn -> d::fn
            callee_path = Path::Resolve(callee_path, module_->namespaces_alias());
        }
        else {
            throw LogErr(LogStage::Sema, std::format(
                "function callee must be an identifier or path, not '{}'", node.callee_->TypeName()
            ), node.loc_);
        }

        // Call
        {
            // Function: callee.fn()
            if (auto* fn = fn_scope_.LookupTry(callee_path)) {
                auto overload = fn->OverloadLookup(args_type, node.callee_->loc_);
                node.resolved_type_   = overload->return_type();
                node.callee_overload_ = overload;
                return;
            }

            // Type
            else if (auto type = type_scope_.ResolveTry(callee_path)) {
                // Constructor: T(expr...)
                if (auto constructor = TypeTable::ConstructorLookup(type, args_type, node.loc_)) {
                    node.resolved_type_   = type;
                    node.callee_overload_ = *constructor;
                    return;
                }

                // Cast: T(expr)
                if(args_type.size() == 1) {
                    auto* from = args_type[0]->ReferenceUnwrap();

                    if (from != type &&
                        !from->casts().contains(type) &&
                        !from->casts_lossy().contains(type)
                    ) {
                        throw LogErr(LogStage::Sema, std::format(
                            "type '{}' is not castable to '{}'",
                            from->name(), type->name()
                        ), node.loc_);
                    }

                    node.resolved_type_ = type;
                    node.cast_type_     = type;
                    return;
                }

                throw LogErr(LogStage::Sema, std::format(
                    "undefined constructor for type '{}'", type->name()
                ), node.loc_);
            }
        }

        throw LogErr(LogStage::Sema, std::format(
            "undefined function '{}'", callee_path.Print()
        ), node.loc_);
    }

    void Analyzer::Process(MethodCallExpr& node) {
        // Args Type
        std::vector<Type*> args_type = {};
        for (auto& expr : node.args_->exprs_) {
            Process(*expr);
            args_type.emplace_back(expr->resolved_type_);
        }

        // Caller
        Process(*node.caller_);
        auto caller_type = node.caller_->resolved_type_;

        // Callee
        auto callee = node.callee_->name_;
        {
            // Type Protocol Method
            if (!callee.empty() && callee[0] == '@') {
                throw LogErr(LogStage::Sema, std::format(
                    "type protocol method '{}' cannot be called directly", callee
                ), node.callee_->loc_);
            }
        }

        auto method          = TypeTable::MethodLookup(caller_type, callee, node.callee_->loc_);
        auto method_overload = method->OverloadLookup(caller_type, args_type, node.callee_->loc_);

        node.resolved_type_   = method_overload->return_type();
        node.callee_overload_ = method_overload;
    }

    void Analyzer::Process(StructDeclExpr& node) {
        auto* struct_type = (StructType*)node.resolved_type_;
        if (!struct_type) {
            throw LogErr(LogStage::Sema,
                "struct declaration must be at module scope",
                node.loc_
            );
        }

        // Cycle Definition Check
        {
            std::set<StructType*> visiting = {};
            std::function<void(StructType*)> CycleDefinitionCheck = [&](StructType* type) {
                if (!visiting.insert(type).second) {
                    throw LogErr(LogStage::Sema, std::format(
                        "cyclic definition of struct '{}' by value", type->name()
                    ));
                }

                for (auto& field : type->fields()) {
                    if (field.type_->kind() == Type::Kind::Reference) continue;

                    if (auto* field_struct_type = dynamic_cast<StructType*>(field.type_->BasicTypeGet())) {
                        CycleDefinitionCheck(field_struct_type);
                    }
                }

                visiting.erase(type);
            };

            CycleDefinitionCheck(struct_type);
        }

        // Methods
        {
            for (auto& child : node.body_->children_) {
                if (child->type_ == AstNode::Type::FnExpr) Process((FnExpr&)*child);
            }
        }
    }

    void Analyzer::Process(StructLitExpr& node) {
        Process(*node.lit_type_);
        auto* struct_type = dynamic_cast<StructType*>(node.lit_type_->resolved_type_);

        // Non-Struct Type
        if (!struct_type) {
            throw LogErr(LogStage::Sema, std::format(
                "struct literal type must be a struct type, not '{}'",
                node.lit_type_->resolved_type_->name()
            ), node.loc_);
        }

        // Struct Type
        else {
            // Fields
            std::vector<uint8_t> fields_initialized(struct_type->fields().size(), 0);

            for (size_t index = 0; index < node.body_->children_.size(); index++) {
                auto initexpr = (FieldInitExpr*)node.body_->children_[index].get();

                // Sequential supplementation of Unnamed Field
                if (initexpr->id_->name_.empty()) {
                    if (index >= struct_type->fields().size()) {
                        throw LogErr(LogStage::Sema, std::format(
                            "struct literal of type '{}' expects at most {} fields, got {}",
                            struct_type->name(),
                            struct_type->fields().size(),
                            node.body_->children_.size()
                        ), initexpr->loc_);
                    }
                    initexpr->id_->name_ = struct_type->fields()[index].name_;
                }

                // Undefined Field
                auto it = struct_type->field_indices().find(initexpr->id_->name_);
                if (it == struct_type->field_indices().end()) {
                    throw LogErr(LogStage::Sema, std::format(
                        "undefined field '{}' in struct '{}'",
                        initexpr->id_->name_, struct_type->name()
                    ), initexpr->id_->loc_);
                }

                // Duplicated Field
                auto field_index = it->second;
                if (fields_initialized[field_index]) {
                    throw LogErr(LogStage::Sema, std::format(
                        "duplicate field '{}' in struct literal of type '{}'",
                        initexpr->id_->name_, struct_type->name()
                    ), initexpr->id_->loc_);
                }
                fields_initialized[field_index] = 1;

                // Field
                auto& field = struct_type->fields()[field_index];

                // Value
                initexpr->value_->expected_type_ = field.type_->ReferenceUnwrap();
                Process(*initexpr->value_);
                auto* field_value_type = initexpr->value_->resolved_type_;

                if (!AssignableCheck(field_value_type, field.type_)) {
                    throw LogErr(LogStage::Sema, std::format(
                        "type '{}' is not assignable to '{}'",
                        field_value_type->name(),
                        field.type_->name()
                    ), initexpr->value_->loc_);
                }
            }

            node.resolved_type_ = struct_type;
        }
    }

    void Analyzer::Process(FieldAccessExpr& node) {
        Process(*node.base_);
        auto* base_type = node.base_->resolved_type_->ReferenceUnwrap();

        // Struct Type
        if (auto* struct_type = dynamic_cast<StructType*>(base_type)) {
            auto it = struct_type->field_indices().find(node.field_->name_);
            if (it == struct_type->field_indices().end()) {
                throw LogErr(LogStage::Sema, std::format(
                    "undefined field '{}' in struct '{}'",
                    node.field_->name_, struct_type->name()
                ), node.field_->loc_);
            }

            node.field_index_   = it->second;
            node.resolved_type_ = TypeTable::ReferenceTypeGet(struct_type->fields()[it->second].type_);
        }

        // Non-Struct Type
        else {
            throw LogErr(LogStage::Sema, std::format(
                "base of field access must be a struct type, not '{}'", base_type->name()
            ), node.loc_);
        }
    }

    void Analyzer::Process(EnumDeclExpr& node) {
        auto* enum_type = (EnumType*)node.resolved_type_;
        if (!enum_type) {
            throw LogErr(LogStage::Sema,
                "enum declaration must be at module scope",
                node.loc_
            );
        }

        // Methods
        {
            for (auto& child : node.body_->children_) {
                if (child->type_ == AstNode::Type::FnExpr) Process((FnExpr&)*child);
            }
        }
    }

    void Analyzer::Process(TupleLitExpr& node) {
        auto& exprs = node.elems_->exprs_;

        // Expected Tuple
        auto* expected_tuple = node.expected_type_
            ? dynamic_cast<TupleType*>(node.expected_type_->ReferenceUnwrap())
            : nullptr;
        bool  is_expected_match = 
            expected_tuple &&
            expected_tuple->elems().size() == exprs.size();

        // Elems
        std::vector<Type*> elems = {};
        for (size_t i = 0; i < exprs.size(); i++) {
            auto& expr = exprs[i];

            // Expected Elem
            Type* expected_elem = is_expected_match
                ? expected_tuple->elems()[i]
                : nullptr;
            expr->expected_type_ = expected_elem
                ? expected_elem->ReferenceUnwrap()
                : nullptr;

            Process(*expr);

            if (expected_elem) {
                if (!AssignableCheck(expr->resolved_type_, expected_elem)) {
                    throw LogErr(LogStage::Sema, std::format(
                        "type '{}' is not assignable to '{}'",
                        expr->resolved_type_->name(), expected_elem->name()
                    ), expr->loc_);
                }
                elems.emplace_back(expected_elem);
            }
            else {
                elems.emplace_back(expr->resolved_type_->ReferenceUnwrap());
            }
        }

        node.resolved_type_ = TypeTable::TupleTypeGet(elems, node.loc_);
    }

    void Analyzer::Process(PathExpr& node) {
        Path path = {}, path_prefix = {};

        for (auto& segment : node.segments_) {
            path.Add(segment->name_);
        }
        path = Path::Resolve(path, module_->namespaces_alias());
        for (size_t i = 0; i + 1 < path.Length(); i++) {
            path_prefix.Add(path[i]);
        }

        // Resolve
        auto* resolved_module_constant = module_const_scope_.LookupTry(path);
        auto* resolved_type            = type_scope_.LookupTry(path_prefix);

        if (resolved_module_constant && resolved_type) {
            throw LogErr(LogStage::Sema, std::format(
                "ambiguous path '{}'", path.Print()
            ), node.loc_);
        }
        else {
            // Function:            a::callee.fn(), reduce as FnCallExpr or MethodCallExpr

            // Module Constant:     a::constant
            if (resolved_module_constant) {
                node.resolved_target_ = resolved_module_constant;
                node.resolved_type_   = resolved_module_constant->resolved_type_;
                return;
            }

            // Type Member:         a::type::...
            if (resolved_type) {
                const auto& member    = path.Back();

                // Enum Variant:    a::enum::variant
                if (auto* enum_type = dynamic_cast<EnumType*>(resolved_type)) {
                    auto it = enum_type->variant_indices().find(member);
                    if (it == enum_type->variant_indices().end()) {
                        throw LogErr(LogStage::Sema, std::format(
                            "undefined variant '{}' in enum '{}'",
                            member, enum_type->name()
                        ), node.loc_);
                    }

                    node.resolved_target_ = &enum_type->variants()[it->second];
                    node.resolved_type_   = enum_type;
                    return;
                }

                throw LogErr(LogStage::Sema, std::format(
                    "undefined member '{}' in type '{}'",
                    member, resolved_type->name()
                ), node.loc_);
            }
        }

        throw LogErr(LogStage::Sema, std::format(
            "undefined identifier '{}'", path.Print()
        ), node.loc_);
    }

    // └─ Const

    void Analyzer::Process(NumConst& node) {
        const auto& numstr = node.value_;

        // Integer
        if (!numstr.contains(".")) {
            // i32
            {
                int32_t x = 0;
                auto [ptr, ec] = std::from_chars(numstr.data(), numstr.data() + numstr.size(), x);
                if (ec == std::errc{}) {
                    node.resolved_type_ = TypeTable::i32_;
                    node.resolved_value_.integer_ = x;
                    return;
                }
            }

            // i64
            {
                int64_t x = 0;
                auto [ptr, ec] = std::from_chars(numstr.data(), numstr.data() + numstr.size(), x);
                if (ec != std::errc{}) {
                    throw LogErr(LogStage::Sema, std::format(
                        "numeric overflow '{}'", numstr
                    ), node.loc_);
                }

                node.resolved_type_ = TypeTable::i64_;
                node.resolved_value_.integer_ = x;
                return;
            }
        }

        // Floating
        else {
            // error: 3.14.15
            if (numstr.substr(numstr.find(".") + 1).contains(".")) {
                throw LogErr(LogStage::Sema, std::format(
                    "invalid float format '{}'", numstr
                ), node.loc_);
            }

            // f64
            double x = 0.0;
            auto [ptr, ec] = std::from_chars(numstr.data(), numstr.data() + numstr.size(), x);
            if (ec != std::errc{}) {
                throw LogErr(LogStage::Sema, std::format(
                    "numeric overflow '{}'", numstr
                ), node.loc_);
            }

            node.resolved_type_ = TypeTable::f64_;
            node.resolved_value_.floating_ = x;
            return;
        }
    }

    void Analyzer::Process(BoolConst& node) {
        node.resolved_type_ = TypeTable::bool_;
    }

    void Analyzer::Process(CharConst& node) {
        node.resolved_type_ = TypeTable::char_;
    }

    void Analyzer::Process(StringConst& node) {
        node.resolved_type_ = TypeTable::string_;
    }

    // └─ Stmt

    void Analyzer::Process(ExprStmt& node) {
        node.resolved_type_ = TypeTable::none_;
        Process(*node.expr_);
    }

    void Analyzer::Process(AssignStmt& node) {
        node.resolved_type_ = TypeTable::none_;

        // Target
        Process(*node.target_);
        auto target_type = node.target_->resolved_type_->ReferenceUnwrap();

        // Value
        node.value_->expected_type_ = target_type;
        Process(*node.value_);

        if (auto idexpr   = dynamic_cast<IdExpr*>(node.target_.get())) {
            // Module Constant
            if (idexpr->module_const_decl_) {
                throw LogErr(LogStage::Sema, std::format(
                    "cannot assign to constant '{}'", idexpr->module_const_decl_->id_
                ), node.target_->loc_);
            }
            // Variable
            if (auto var = var_scope_.LookupTry(idexpr->name_)) {
                // Constant
                if (var->modifier_ & VarModifier::Const) {
                    throw LogErr(LogStage::Sema, std::format(
                        "cannot assign to constant '{}'", idexpr->name_
                    ), node.target_->loc_);
                }
            }
        }
        if (auto pathexpr = dynamic_cast<PathExpr*>(node.target_.get())) {
            // Constant
            if (auto* module_constant = pathexpr->ModuleConstDeclGet()) {
                throw LogErr(LogStage::Sema, std::format(
                    "cannot assign to constant '{}'", module_constant->id_
                ), node.target_->loc_);
            }
            // Enum
            if (auto* enum_variant    = pathexpr->EnumVariantGet()) {
                throw LogErr(LogStage::Sema, std::format(
                    "cannot assign to enum variant '{}'", enum_variant->name_
                ), node.target_->loc_);
            }
        }

        // Assignable Check
        {
            auto* value_type  = node.value_->resolved_type_;
            if (!AssignableCheck(value_type, target_type)) {
                throw LogErr(LogStage::Sema, std::format(
                    "type '{}' is not assignable to '{}'",
                    value_type->name(),
                    target_type->name()
                ), node.value_->loc_);
            }
        }
    }

    void Analyzer::Process(CondStmt& node) {
        node.resolved_type_ = TypeTable::none_;

        // Cond
        if (node.cond_) {
            Process(*node.cond_);
            if (node.cond_->resolved_type_ && !node.cond_->resolved_type_->Is("bool")) {
                throw LogErr(LogStage::Sema, std::format(
                    "'condition' must be 'bool', not '{}'",
                    node.cond_->resolved_type_->name()
                ), node.loc_);
            }
        }

        // Then
        Process(*node.then_);

        // Next
        if (node.next_) Process(*node.next_);
    }

    void Analyzer::Process(MatchStmt& node) {
        node.resolved_type_ = TypeTable::none_;
        Process(*node.target_);

        auto* target_type           = node.target_->resolved_type_->ReferenceUnwrap();
        auto* target_struct_type    = dynamic_cast<StructType*>(target_type);
        auto* target_enum_type      = dynamic_cast<EnumType*>(target_type);
        bool  is_target_scalar_type =
            target_type->Is("i32")  || target_type->Is("i64") ||
            target_type->Is("bool") || target_type->Is("char");

        // Struct Target
        if (target_struct_type) {
            bool has_always_match = false;

            // Branches
            for (auto& child : node.body_->children_) {
                auto& branch = (MatchBranchExpr&)*child;

                // Unreachable: an always-match branch exists before this
                if (has_always_match) {
                    LogWarn(LogStage::Sema, "unreachable pattern", branch.loc_).Print();
                }

                // Pattern
                auto result = PatternCheck(*branch.pattern_, target_type);
                if (result.always_match_) {
                    has_always_match = true;
                }

                // Body
                Process(*branch.body_);
            }

            // No Always-Match Branch
            if (!has_always_match) {
                throw LogErr(LogStage::Sema, std::format(
                    "match on type '{}' must have an 'else' pattern",
                    target_type->name()
                ), node.loc_);
            }

            return;
        }

        // Const Target
        else if (is_target_scalar_type || target_enum_type) {
            std::set<int64_t> cases            = {};
            bool              has_always_match = false;

            // Domain: finite domain size
            //     - enum:        all of variant
            //     - bool:        2
            //     - other const: unrestricted
            std::optional<size_t> domain = std::nullopt;
            if      (target_enum_type) {
                domain = target_enum_type->variants().size();
            }
            else if (target_type->Is("bool")) {
                domain = 2;
            }

            // Branches
            for (auto& child : node.body_->children_) {
                auto& branch = (MatchBranchExpr&)*child;

                // Unreachable:
                //     - an always-match branch exists before this
                //     - out of domain
                if (has_always_match || (domain && cases.size() == *domain)) {
                    LogWarn(LogStage::Sema, "unreachable pattern", branch.loc_).Print();
                }

                // Pattern
                auto result = PatternCheck(*branch.pattern_, target_type);
                if (result.always_match_) {
                    has_always_match = true;
                }
                if (result.case_value_) {
                    if (!cases.emplace(*result.case_value_).second) {
                        throw LogErr(LogStage::Sema, "duplicate match pattern", branch.loc_);
                    }
                }

                // Body
                Process(*branch.body_);
            }

            // No Always-Match Branch
            if (!has_always_match) {
                // Open domain
                if (!domain) {
                    throw LogErr(LogStage::Sema, std::format(
                        "match on type '{}' must have an 'else' pattern",
                        target_type->name()
                    ), node.loc_);
                }

                // Incomplete Finite Domain
                if (cases.size() != *domain) {
                    throw LogErr(LogStage::Sema, std::format(
                        "match expects {} patterns, got {}",
                        *domain, cases.size()
                    ), node.loc_);
                }
            }

            return;
        }

        throw LogErr(LogStage::Sema, std::format(
            "match target must be an enum, scalar, or struct type, not '{}'",
            target_type->name()
        ), node.target_->loc_);
    }

    void Analyzer::Process(ReturnSignalStmt& node) {
        node.resolved_type_ = TypeTable::none_;

        if (node.value_) Process(*node.value_);
    }

    void Analyzer::Process(ForStmt& node) {
        node.resolved_type_ = TypeTable::none_;
        Process(*node.data_);

        Type* iter_type = nullptr;
        auto  data_type = node.data_->resolved_type_->ReferenceUnwrap();

        if (data_type->Is("array")  || data_type->Is("arrayview")) {
            if (data_type->kind() == Type::Kind::Parametric) {
                auto* parametric_type = static_cast<ParametricType*>(data_type);
                auto  params_type     = parametric_type->params_type();
                if (!params_type.empty()) iter_type = params_type[0];
            }
        }
        if (data_type->Is("string") || data_type->Is("stringview")) {
            iter_type = TypeTable::char_;
        }
        if (data_type->Is("range")) {
            if (data_type->kind() == Type::Kind::Parametric) {
                auto* parametric_type = static_cast<ParametricType*>(data_type);
                auto  params_type     = parametric_type->params_type();
                if (!params_type.empty()) iter_type = params_type[0];
            }
        }

        if (!iter_type) {
            throw LogErr(LogStage::Sema, std::format(
                "type '{}' must be iterable", data_type->name()
            ), node.data_->loc_);
        }

        Process(*node.body_, [&]() {
            var_scope_.Declare(std::make_unique<Var>(
                node.iter_->name_, iter_type, node.iter_->loc_)
            );
        });
    }

    void Analyzer::Process(WhileStmt& node) {
        node.resolved_type_ = TypeTable::none_;

        if (node.cond_) {
            Process(*node.cond_);
            if (node.cond_->resolved_type_ && !node.cond_->resolved_type_->Is("bool")) {
                throw LogErr(LogStage::Sema, std::format(
                    "'condition' must be 'bool', not '{}'",
                    node.cond_->resolved_type_->name()
                ), node.loc_);
            }
        }
        Process(*node.body_);
    }

    // └─ Program

    void Analyzer::Process(Program& node) {
        node.resolved_type_ = TypeTable::none_;

        var_scope_.Push();
        try {
            // Struct and Enum
            for (auto& child : node.children_) {
                if (child->type_ == AstNode::Type::StructDeclExpr) Process((StructDeclExpr&)*child);
                if (child->type_ == AstNode::Type::EnumDeclExpr)   Process((EnumDeclExpr&)*child);
            }

            // Other
            for (auto& child : node.children_) {
                if (child->type_ == AstNode::Type::StructDeclExpr ||
                    child->type_ == AstNode::Type::EnumDeclExpr
                ) {
                    continue;
                }
                Process(*child);
            }
        }
        catch (...) {
            var_scope_.Pop();
            throw;
        }
        var_scope_.Pop();
    }
}
