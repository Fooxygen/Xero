
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <iostream>
#include <memory>
#include <vector>
#include <utility>
#include <variant>

#include "common/terminal.hpp"
#include "common/defs/loc.hpp"
#include "common/defs/path.hpp"
#include "common/utils/format.hpp"
#include "common/defs/token.hpp"
#include "common/defs/opertype.hpp"
#include "common/defs/signal.hpp"
#include "common/defs/var.hpp"

namespace sema {
    class Type;
    class FnOverload;
    class EnumVariant;
}

// Node of Abstract Syntax Tree
class AstNode {
protected:
    template <typename T>
    static std::unique_ptr<T> ChildClone(const std::unique_ptr<T>& child) {
        return child
            ? std::unique_ptr<T>(static_cast<T*>(child->Clone().release()))
            : nullptr;
    }

public:
    enum class Type {
        Undefined,

        // Entry
        Program,            //  entrance

        // Const
        Const,              //  base ------
        NumConst,           //  number
        BoolConst,          //  boolean
        CharConst,          //  char
        StringConst,        //  string

        // Pattern
        Pattern,            //  base ------
        AnyPattern,         //  any
        ConstPattern,       //  constant
        StructPattern,      //  struct

        // Expr
        Expr,               //  base ------
        BlockExpr,          //  astnode list
        TypeExpr,           //  type
        DeclExpr,           //  variable declaration
        IdExpr,             //  identity
        RefExpr,            //  variable reference
        OperExpr,           //  operation
        RangeExpr,          //  range
        ArrayLitExpr,       //  array literal
        FnExpr,             //  function
        FnCallExpr,         //  function calling
        MethodCallExpr,     //  method calling
        StructDeclExpr,     //  struct declaration
        StructLitExpr,      //  struct literal
        FieldInitExpr,      //  field initializer
        FieldAccessExpr,    //  accessing field
        EnumDeclExpr,       //  enum declaration
        TupleLitExpr,       //  tuple literal
        MatchBranchExpr,    //  match branch
        PathExpr,           //  a::b::c
        UseExpr,            //  use a::b::c

        // Stmt
        Stmt,               //  base ------
        ExprStmt,           //  expr used as stmt
        AssignStmt,         //  assignment
        CondStmt,           //  condition
        MatchStmt,          //  match
        LoopSignalStmt,     //  loop signal
        ReturnSignalStmt,   //  return signal
        ForStmt,            //  for
        WhileStmt,          //  while

        // Common
        Exprs,              //  expr list
    };

public:
    Type type_ = Type::Undefined;
    Loc  loc_;

public:
    sema::Type* resolved_type_ = nullptr;

public:
    virtual ~AstNode() = default;

public:
    // Metadata

    std::string_view TypeName() const {
        using enum Type;
        switch (type_) {
            case Exprs:             return "Exprs";

            case BlockExpr:         return "BlockExpr";
            case TypeExpr:          return "TypeExpr";
            case DeclExpr:          return "DeclExpr";
            case IdExpr:            return "IdExpr";
            case RefExpr:           return "RefExpr";
            case OperExpr:          return "OperExpr";
            case RangeExpr:         return "RangeExpr";
            case ArrayLitExpr:      return "ArrayLitExpr";
            case FnExpr:            return "FnExpr";
            case FnCallExpr:        return "FnCallExpr";
            case MethodCallExpr:    return "MethodCallExpr";
            case StructDeclExpr:    return "StructDeclExpr";
            case StructLitExpr:     return "StructLitExpr";
            case FieldInitExpr:     return "FieldInitExpr";
            case FieldAccessExpr:   return "FieldAccessExpr";
            case EnumDeclExpr:      return "EnumDeclExpr";
            case TupleLitExpr:      return "TupleLitExpr";
            case MatchBranchExpr:   return "MatchBranchExpr";
            case PathExpr:          return "PathExpr";
            case UseExpr:           return "UseExpr";
            case Expr:              return "Expr";

            case NumConst:          return "NumConst";
            case BoolConst:         return "BoolConst";
            case CharConst:         return "CharConst";
            case StringConst:       return "StringConst";
            case Const:             return "Const";

            case AnyPattern:        return "AnyPattern";
            case ConstPattern:      return "ConstPattern";
            case StructPattern:     return "StructPattern";
            case Pattern:           return "Pattern";

            case ExprStmt:          return "ExprStmt";
            case AssignStmt:        return "AssignStmt";
            case CondStmt:          return "CondStmt";
            case MatchStmt:         return "MatchStmt";
            case LoopSignalStmt:    return "LoopSignalStmt";
            case ReturnSignalStmt:  return "ReturnSignalStmt";
            case ForStmt:           return "ForStmt";
            case WhileStmt:         return "WhileStmt";
            case Stmt:              return "Stmt";

            case Program:           return "Program";

            case Undefined:         return "Undefined";
        }
        std::unreachable();
    }

    static Type      BaseTypeGet(Type type) {
        using enum Type;
        switch (type) {
            case NumConst:
            case BoolConst:
            case CharConst:
            case StringConst:
                return Const;
            case Const:
                return Expr;

            case AnyPattern:
            case ConstPattern:
            case StructPattern:
                return Pattern;
            case Pattern:
                return Expr;

            case BlockExpr:
            case TypeExpr:
            case DeclExpr:
            case IdExpr:
            case RefExpr:
            case OperExpr:
            case RangeExpr:
            case ArrayLitExpr:
            case FnExpr:
            case FnCallExpr:
            case MethodCallExpr:
            case StructDeclExpr:
            case StructLitExpr:
            case FieldInitExpr:
            case FieldAccessExpr:
            case EnumDeclExpr:
            case TupleLitExpr:
            case MatchBranchExpr:
            case PathExpr:
            case UseExpr:
                return Expr;

            case ExprStmt:
            case AssignStmt:
            case CondStmt:
            case MatchStmt:
            case LoopSignalStmt:
            case ReturnSignalStmt:
            case ForStmt:
            case WhileStmt:
                return Stmt;

            case Exprs:
            case Expr:
            case Stmt:
            case Program:
            case Undefined:
                return Undefined;
        }
        std::unreachable();
    }

    static bool      IsTypeCompatible(Type expected, Type actual) {
        if (expected == Type::Undefined || actual   == Type::Undefined)
            return false;
        if (expected == actual)
            return true;
        return IsTypeCompatible(expected, BaseTypeGet(actual));
    }

    // Print

    virtual void     PrintImpl(const std::string&) = 0;
    void             Print(std::string prefix = "", std::string alias = "", bool is_begin_node = false) {
        std::cerr << prefix;
        if (!is_begin_node) std::cerr << "└── ";

        size_t indent_alias = 0;
        if (alias != "") {
            indent_alias = alias.length() + 3;
            HighlightPrint("[" + alias + "] ", Highlight::Orange);
        }
        std::cerr << TypeName() << std::endl;

        PrintImpl(prefix + "    " + std::string(indent_alias, ' '));
    }
    void             PrintLabel(const std::string& name, std::string prefix = "") {
        std::cerr << prefix << "└── ";
        HighlightPrint("[" + name + "] ", Highlight::Orange);
    }

    // Data

    virtual std::unique_ptr<AstNode> Clone() const = 0;
};

// Base

class Expr              : public AstNode {
public:
    sema::Type* expected_type_ = nullptr;
};
class Const             : public Expr {
};
class Pattern           : public Expr {
};
class Stmt              : public AstNode {
};

// Common

class Exprs             : public AstNode {
public:
    std::vector<std::unique_ptr<Expr>> exprs_ = {};

public:
    Exprs(std::vector<std::unique_ptr<Expr>>& exprs) : exprs_(std::move(exprs)) {
        type_ = Type::Exprs;
    }

    void PrintImpl(const std::string& prefix) override {
        for (auto& e : exprs_) e->Print(prefix);
    }

    std::unique_ptr<AstNode> Clone() const override {
        std::vector<std::unique_ptr<Expr>> exprs = {};
        for (auto& e : exprs_) {
            exprs.emplace_back(ChildClone(e));
        }

        auto node = std::make_unique<Exprs>(exprs);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};

// Expr

class BlockExpr         : public Expr {
public:
    std::vector<std::unique_ptr<AstNode>> children_ = {};

public:
    BlockExpr(std::vector<std::unique_ptr<AstNode>>& children)
    :   children_(std::move(children))
    {
        type_ = Type::BlockExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        for (auto& child : children_) child->Print(prefix);
    }

    std::unique_ptr<AstNode> Clone() const override {
        std::vector<std::unique_ptr<AstNode>> children = {};
        for (auto& child : children_) {
            children.emplace_back(ChildClone(child));
        }

        auto node = std::make_unique<BlockExpr>(children);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class TypeExpr          : public Expr {
public:
    Path                   basic_type_  = {};
    std::vector<std::unique_ptr<TypeExpr>> tuple_types_ = {};
    std::unique_ptr<Exprs> params_      = nullptr;
    bool                   is_referred_ = false;

public:
    TypeExpr(
        const std::string&     basic_type,
        std::unique_ptr<Exprs> params,
        bool                   is_referred
    )
    :   params_(std::move(params)),
        is_referred_(is_referred)
    {
        basic_type_.Add(basic_type);
        type_ = Type::TypeExpr;
    }

    TypeExpr(
        const Path&            basic_type,
        std::unique_ptr<Exprs> params,
        bool                   is_referred
    )
    :   basic_type_(basic_type),
        params_(std::move(params)),
        is_referred_(is_referred)
    {
        type_ = Type::TypeExpr;
    }

    TypeExpr(
        std::vector<std::unique_ptr<TypeExpr>> tuple_types,
        bool                                   is_referred
    )
    :   tuple_types_(std::move(tuple_types)),
        is_referred_(is_referred)
    {
        type_ = Type::TypeExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("basic_type", prefix); {
            HighlightLinePrint(basic_type_.Print(), Highlight::Blue);
        }

        for (auto& t : tuple_types_) t->Print(prefix, "tuple_type");

        if (params_) params_->Print(prefix, "params");

        PrintLabel("is_referred", prefix);
        if (is_referred_) {
            HighlightLinePrint("true", Highlight::Green);
        }
        else {
            HighlightLinePrint("false", Highlight::Red);
        }
    }

    std::unique_ptr<AstNode> Clone() const override {
        std::vector<std::unique_ptr<TypeExpr>> tuple_types = {};
        for (auto& t : tuple_types_) {
            tuple_types.emplace_back(std::unique_ptr<TypeExpr>((TypeExpr*)ChildClone(t).release()));
        }

        auto node = std::make_unique<TypeExpr>(
            basic_type_,
            ChildClone(params_),
            is_referred_
        );
        node->tuple_types_ = std::move(tuple_types);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class DeclExpr          : public Expr {
public:
    std::string               id_        = "";
    std::vector<std::string>  tuple_ids_ = {};
    std::unique_ptr<TypeExpr> decl_type_ = nullptr;
    std::unique_ptr<Expr>     value_     = nullptr;
    VarModifier               modifier_  = VarModifier::None;

public:
    DeclExpr(
        const std::string&        id,
        std::unique_ptr<TypeExpr> decl_type,
        std::unique_ptr<Expr>     value
    )
    :   id_(id),
        decl_type_(std::move(decl_type)),
        value_(std::move(value))
    {
        type_ = Type::DeclExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("id", prefix); {
            HighlightLinePrint(id_, Highlight::Blue);
        }

        if (decl_type_) decl_type_->Print(prefix, "decl_type");
        if (value_)     value_->Print(prefix, "value");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<DeclExpr>(
            id_,
            ChildClone(decl_type_),
            ChildClone(value_)
        );
        node->modifier_      = modifier_;
        node->tuple_ids_     = tuple_ids_;
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class IdExpr            : public Expr {
public:
    std::string name_ = "";

public:
    const DeclExpr* module_const_decl_ = nullptr;

public:
    IdExpr(const std::string& name) : name_(name) {
        type_ = Type::IdExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("name", prefix);
        HighlightLinePrint(name_, Highlight::Blue);
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<IdExpr>(name_);

        node->module_const_decl_ = module_const_decl_;

        node->resolved_type_     = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class RefExpr           : public Expr {
public:
    std::unique_ptr<Expr> target_ = nullptr;

public:
    RefExpr(std::unique_ptr<Expr> target) : target_(std::move(target)) {
        type_ = Type::RefExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (target_) target_->Print(prefix, "target");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<RefExpr>(ChildClone(target_));
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class OperExpr          : public Expr {
public:
    OperType              oper_type_ = OperType::Undefined;
    std::unique_ptr<Expr> lexpr_     = nullptr;
    std::unique_ptr<Expr> rexpr_     = nullptr;

public:
    OperExpr(
        OperType              oper_type,
        std::unique_ptr<Expr> lexpr,
        std::unique_ptr<Expr> rexpr
    )
    :   oper_type_(oper_type),
        lexpr_(std::move(lexpr)),
        rexpr_(std::move(rexpr))
    {
        type_ = Type::OperExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("type", prefix); {
            HighlightLinePrint(OperTypeName(oper_type_), Highlight::Magenta);
        }

        if (lexpr_) lexpr_->Print(prefix, "lexpr");
        if (rexpr_) rexpr_->Print(prefix, "rexpr");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node =  std::make_unique<OperExpr>(
            oper_type_,
            ChildClone(lexpr_),
            ChildClone(rexpr_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class RangeExpr         : public Expr {
public:
    std::unique_ptr<Expr> lexpr_ = nullptr;
    std::unique_ptr<Expr> rexpr_ = nullptr;
    std::unique_ptr<Expr> step_  = nullptr;
    bool is_closed_ = false;

public:
    sema::Type* iter_type_ = nullptr;

public:
    RangeExpr(
        std::unique_ptr<Expr> lexpr,
        std::unique_ptr<Expr> rexpr,
        std::unique_ptr<Expr> step,
        bool is_closed
    )
    :   lexpr_(std::move(lexpr)),
        rexpr_(std::move(rexpr)),
        step_(std::move(step)),
        is_closed_(is_closed)
    {
        type_ = Type::RangeExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("type", prefix); {
            HighlightLinePrint(
                is_closed_
                    ? Token::TypeName(Token::Type::DotDotEq)
                    : Token::TypeName(Token::Type::DotDot),
                Highlight::Magenta
            );
        }

        if (lexpr_) lexpr_->Print(prefix, "lexpr");
        if (rexpr_) rexpr_->Print(prefix, "rexpr");
        if (step_)  step_->Print(prefix, "step");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<RangeExpr>(
            ChildClone(lexpr_),
            ChildClone(rexpr_),
            ChildClone(step_),
            is_closed_
        );

        node->iter_type_ = iter_type_;

        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class ArrayLitExpr      : public Expr {
public:
    std::unique_ptr<Exprs> elems_;

public:
    sema::Type* elem_type_ = nullptr;

public:
    ArrayLitExpr(std::unique_ptr<Exprs> elems)
    :   elems_(std::move(elems))
    {
        type_ = Type::ArrayLitExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (elems_) elems_->Print(prefix, "elems");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<ArrayLitExpr>(ChildClone(elems_));

        node->elem_type_ = elem_type_;

        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class FnExpr            : public Expr {
public:
    std::string                name_        = "";
    std::unique_ptr<TypeExpr>  return_type_ = nullptr;
    std::unique_ptr<Exprs>     params_      = nullptr;
    std::unique_ptr<BlockExpr> body_        = nullptr;

public:
    sema::Type*             return_resolved_type_ = nullptr;
    const sema::FnOverload* overload_             = nullptr;

public:
    FnExpr(
        std::string                name,
        std::unique_ptr<TypeExpr>  return_type,
        std::unique_ptr<Exprs>     params,
        std::unique_ptr<BlockExpr> body
    )
    :   name_(name),
        return_type_(std::move(return_type)),
        params_(std::move(params)),
        body_(std::move(body))
    {
        type_ = Type::FnExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("name", prefix); {
            HighlightLinePrint(name_, Highlight::Blue);
        }

        if (return_type_)
            return_type_->Print(prefix, "return_type");
        if (params_ && !params_->exprs_.empty())
            params_->Print(prefix, "params");
        if (body_)
            body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<FnExpr>(
            name_,
            ChildClone(return_type_),
            ChildClone(params_),
            ChildClone(body_)
        );

        node->return_resolved_type_ = return_resolved_type_;
        node->overload_             = overload_;

        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class FnCallExpr        : public Expr {
public:
    std::unique_ptr<Expr>  callee_ = nullptr;
    std::unique_ptr<Exprs> args_   = nullptr;

public:
    const sema::FnOverload* callee_overload_ = nullptr;
    sema::Type*             cast_type_       = nullptr;

public:
    FnCallExpr(
        std::unique_ptr<Expr>  callee,
        std::unique_ptr<Exprs> args
    )
    :   callee_(std::move(callee)),
        args_(std::move(args))
    {
        type_ = Type::FnCallExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (callee_) callee_->Print(prefix, "callee");
        if (args_)   args_->Print(prefix, "args");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<FnCallExpr>(
            ChildClone(callee_),
            ChildClone(args_)
        );

        node->callee_overload_ = callee_overload_;
        node->cast_type_       = cast_type_;

        node->resolved_type_   = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class MethodCallExpr    : public Expr {
public:
    std::unique_ptr<Expr>   caller_ = nullptr;
    std::unique_ptr<IdExpr> callee_ = nullptr;
    std::unique_ptr<Exprs>  args_   = nullptr;

public:
    const sema::FnOverload* callee_overload_ = nullptr;

public:
    MethodCallExpr(
        std::unique_ptr<Expr>   caller,
        std::unique_ptr<IdExpr> callee,
        std::unique_ptr<Exprs>  args
    )
    :   caller_(std::move(caller)),
        callee_(std::move(callee)),
        args_(std::move(args))
    {
        type_ = Type::MethodCallExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (caller_) caller_->Print(prefix, "caller");
        if (callee_) callee_->Print(prefix, "callee");
        if (args_)   args_->Print(prefix, "args");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<MethodCallExpr>(
            ChildClone(caller_),
            ChildClone(callee_),
            ChildClone(args_)
        );

        node->callee_overload_ = callee_overload_;

        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class StructDeclExpr    : public Expr {
public:
    std::string                name_ = "";
    std::unique_ptr<BlockExpr> body_ = nullptr;

public:
    StructDeclExpr(const std::string& name, std::unique_ptr<BlockExpr> body)
    :   name_(name),
        body_(std::move(body))
    {
        type_ = Type::StructDeclExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("name", prefix); {
            HighlightLinePrint(name_, Highlight::Blue);
        }

        if (body_) body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<StructDeclExpr>(name_, ChildClone(body_));
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class StructLitExpr     : public Expr {
public:
    std::unique_ptr<TypeExpr>  lit_type_ = nullptr;
    std::unique_ptr<BlockExpr> body_     = nullptr;

public:
    StructLitExpr(std::unique_ptr<TypeExpr> lit_type, std::unique_ptr<BlockExpr> body)
    :   lit_type_(std::move(lit_type)),
        body_(std::move(body))
    {
        type_ = Type::StructLitExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (lit_type_) lit_type_->Print(prefix, "type");
        if (body_)     body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<StructLitExpr>(
            ChildClone(lit_type_),
            ChildClone(body_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class FieldInitExpr     : public Expr {
public:
    std::unique_ptr<IdExpr> id_    = nullptr;
    std::unique_ptr<Expr>   value_ = nullptr;

public:
    FieldInitExpr(std::unique_ptr<IdExpr> id, std::unique_ptr<Expr> value)
    :   id_(std::move(id)),
        value_(std::move(value))
    {
        type_ = Type::FieldInitExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (id_)    id_->Print(prefix, "id");
        if (value_) value_->Print(prefix, "value");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<FieldInitExpr>(
            ChildClone(id_),
            ChildClone(value_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class FieldAccessExpr   : public Expr {
public:
    std::unique_ptr<Expr>   base_  = nullptr;
    std::unique_ptr<IdExpr> field_ = nullptr;

public:
    size_t field_index_ = 0;

public:
    FieldAccessExpr(
        std::unique_ptr<Expr>   base,
        std::unique_ptr<IdExpr> field
    )
    :   base_(std::move(base)),
        field_(std::move(field))
    {
        type_ = Type::FieldAccessExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (base_)  base_->Print(prefix, "base");
        if (field_) field_->Print(prefix, "field");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<FieldAccessExpr>(
            ChildClone(base_),
            ChildClone(field_)
        );

        node->field_index_ = field_index_;

        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class EnumDeclExpr      : public Expr {
public:
    std::string                name_ = "";
    std::unique_ptr<BlockExpr> body_ = nullptr;

public:
    EnumDeclExpr(const std::string& name, std::unique_ptr<BlockExpr> body)
    :   name_(name),
        body_(std::move(body))
    {
        type_ = Type::EnumDeclExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("name", prefix); {
            HighlightLinePrint(name_, Highlight::Blue);
        }

        if (body_) body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<EnumDeclExpr>(name_, ChildClone(body_));
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class TupleLitExpr      : public Expr {
public:
    std::unique_ptr<Exprs> elems_ = nullptr;

public:
    TupleLitExpr(std::unique_ptr<Exprs> elems)
    :   elems_(std::move(elems))
    {
        type_ = Type::TupleLitExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (elems_) elems_->Print(prefix, "elems");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<TupleLitExpr>(ChildClone(elems_));

        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class MatchBranchExpr   : public Expr {
public:
    std::unique_ptr<Pattern>   pattern_ = nullptr;
    std::unique_ptr<BlockExpr> body_    = nullptr;

public:
    MatchBranchExpr(
        std::unique_ptr<Pattern>   pattern,
        std::unique_ptr<BlockExpr> body
    )
    :   pattern_(std::move(pattern)),
        body_(std::move(body))
    {
        type_ = Type::MatchBranchExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (pattern_) pattern_->Print(prefix, "pattern");
        if (body_)    body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<MatchBranchExpr>(
            ChildClone(pattern_),
            ChildClone(body_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class PathExpr          : public Expr {
public:
    using ResolvedTarget = std::variant<
        std::monostate,
        const DeclExpr*,
        const sema::EnumVariant*
    >;

public:
    std::vector<std::unique_ptr<IdExpr>> segments_ = {};

public:
    ResolvedTarget resolved_target_;

public:
    PathExpr(std::vector<std::unique_ptr<IdExpr>>& segments)
    :   segments_(std::move(segments))
    {
        type_ = Type::PathExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        for (auto& seg : segments_) seg->Print(prefix);
    }

    std::unique_ptr<AstNode> Clone() const override {
        std::vector<std::unique_ptr<IdExpr>> segments = {};
        for (auto& seg : segments_) {
            segments.emplace_back(ChildClone(seg));
        }
        auto node = std::make_unique<PathExpr>(segments);

        node->resolved_target_ = resolved_target_;

        node->resolved_type_   = resolved_type_;
        node->loc_ = loc_;
        return node;
    }

public:
    const DeclExpr*          ModuleConstDeclGet() const {
        if (auto* decl = std::get_if<const DeclExpr*>(&resolved_target_)) return *decl;
        return nullptr;
    }

    const sema::EnumVariant* EnumVariantGet()     const {
        if (auto* var  = std::get_if<const sema::EnumVariant*>(&resolved_target_)) return *var;
        return nullptr;
    }
};
class UseExpr           : public Expr {
public:
    std::unique_ptr<PathExpr> path_  = nullptr;
    std::unique_ptr<IdExpr>   alias_ = nullptr;

public:
    UseExpr(
        std::unique_ptr<PathExpr> path,
        std::unique_ptr<IdExpr>   alias
    )
    :   path_(std::move(path)),
        alias_(std::move(alias))
    {
        type_ = Type::UseExpr;
    }

    void PrintImpl(const std::string& prefix) override {
        if (path_)  path_->Print(prefix, "path");
        if (alias_) alias_->Print(prefix, "alias");
    }

    std::unique_ptr<AstNode> Clone() const override {
         auto node = std::make_unique<UseExpr>(
            ChildClone(path_),
            ChildClone(alias_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};

// Const

class NumConst          : public Const {
public:
    std::string value_ = "";

public:
    union {
        int64_t integer_;
        double  floating_;
    } resolved_value_ = {};

public:
    NumConst(const std::string& value)
    :   value_(value)
    {
        type_ = Type::NumConst;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("value", prefix);
        HighlightLinePrint(value_, Highlight::Orange);
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<NumConst>(value_);

        node->resolved_value_ = resolved_value_;

        node->resolved_type_  = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class BoolConst         : public Const {
public:
    bool value_ = false;

public:
    BoolConst(bool value)
    :   value_(value)
    {
        type_ = Type::BoolConst;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("value", prefix);
        if (value_) {
            HighlightLinePrint("true", Highlight::Green);
        }
        else {
            HighlightLinePrint("false", Highlight::Red);
        }
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<BoolConst>(value_);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class CharConst         : public Const {
public:
    uint32_t    codepoint_ = 0;
    std::string format_    = "";

public:
    CharConst(uint32_t codepoint, const std::string& format)
    :   codepoint_(codepoint), format_(format)
    {
        type_ = Type::CharConst;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("format", prefix);
        HighlightLinePrint(
            "'" + format::ContainedEscapePrint(format_) + "'",
            Highlight::Green
        );
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<CharConst>(codepoint_, format_);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class StringConst       : public Const {
public:
    std::string value_ = "";

public:
    StringConst(const std::string& value)
    :   value_(value)
    {
        type_ = Type::StringConst;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("value", prefix);
        HighlightLinePrint(
            "\"" + format::ContainedEscapePrint(value_) + "\"",
            Highlight::Green
        );
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<StringConst>(value_);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};

// Pattern

class AnyPattern        : public Pattern {
public:
    AnyPattern() {
        type_ = Type::AnyPattern;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("pattern", prefix);
        HighlightLinePrint("else", Highlight::Magenta);
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<AnyPattern>();
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class ConstPattern      : public Pattern {
public:
    std::unique_ptr<Expr> value_ = nullptr;

public:
    ConstPattern(std::unique_ptr<Expr> value)
    :   value_(std::move(value))
    {
        type_ = Type::ConstPattern;
    }

    void PrintImpl(const std::string& prefix) override {
        if (value_) value_->Print(prefix, "value");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<ConstPattern>(ChildClone(value_));
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class StructPattern     : public Pattern {
public:
    class Field {
    public:
        std::string              id_      = "";
        std::unique_ptr<Pattern> pattern_ = nullptr;
        Loc                      loc_;
    };

public:
    std::unique_ptr<TypeExpr> lit_type_ = nullptr;
    std::vector<Field>        fields_   = {};

public:
    StructPattern(
        std::unique_ptr<TypeExpr> lit_type,
        std::vector<Field>        fields
    )
    :   lit_type_(std::move(lit_type)),
        fields_(std::move(fields))
    {
        type_ = Type::StructPattern;
    }

    void PrintImpl(const std::string& prefix) override {
        if (lit_type_) lit_type_->Print(prefix, "type");
        for (auto& field : fields_) {
            if (field.pattern_) field.pattern_->Print(prefix, field.id_);
        }
    }

    std::unique_ptr<AstNode> Clone() const override {
        std::vector<Field> fields = {};
        for (auto& field : fields_) {
            fields.emplace_back(Field{
                field.id_, ChildClone(field.pattern_), field.loc_
            });
        }
        auto node = std::make_unique<StructPattern>(
            ChildClone(lit_type_),
            std::move(fields)
        );

        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};

// Stmt

class ExprStmt          : public Stmt {
public:
    std::unique_ptr<Expr> expr_ = nullptr;

public:
    ExprStmt(std::unique_ptr<Expr> expr)
    :   expr_(std::move(expr))
    {
        type_ = Type::ExprStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        if (expr_) expr_->Print(prefix, "expr");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<ExprStmt>(ChildClone(expr_));
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class AssignStmt        : public Stmt {
public:
    std::unique_ptr<Expr> target_ = nullptr;
    std::unique_ptr<Expr> value_  = nullptr;

public:
    AssignStmt(
        std::unique_ptr<Expr> target,
        std::unique_ptr<Expr> value
    )
    :   target_(std::move(target)),
        value_(std::move(value))
    {
        type_ = Type::AssignStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        if (target_) target_->Print(prefix, "target");
        if (value_)  value_->Print(prefix, "value");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<AssignStmt>(
            ChildClone(target_),
            ChildClone(value_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class CondStmt          : public Stmt {
public:
    std::unique_ptr<Expr>      cond_ = nullptr;
    std::unique_ptr<BlockExpr> then_ = nullptr;
    std::unique_ptr<CondStmt>  next_ = nullptr;

public:
    CondStmt(
        std::unique_ptr<Expr>      cond,
        std::unique_ptr<BlockExpr> then,
        std::unique_ptr<CondStmt>  next
    )
    :   cond_(std::move(cond)),
        then_(std::move(then)),
        next_(std::move(next))
    {
        type_ = Type::CondStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        if (cond_) cond_->Print(prefix, "cond");
        if (then_) then_->Print(prefix, "then");
        if (next_) next_->Print(prefix, "next");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<CondStmt>(
            ChildClone(cond_),
            ChildClone(then_),
            ChildClone(next_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class MatchStmt         : public Stmt {
public:
    std::unique_ptr<Expr>      target_ = nullptr;
    std::unique_ptr<BlockExpr> body_   = nullptr;

public:
    MatchStmt(
        std::unique_ptr<Expr>      target,
        std::unique_ptr<BlockExpr> body
    )
    :   target_(std::move(target)),
        body_(std::move(body))
    {
        type_ = Type::MatchStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        if (target_) target_->Print(prefix, "target");
        if (body_)   body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<MatchStmt>(
            ChildClone(target_),
            ChildClone(body_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class LoopSignalStmt    : public Stmt {
public:
    LoopSignal signal_;

public:
    LoopSignalStmt(LoopSignal signal)
    :   signal_(signal)
    {
        type_ = Type::LoopSignalStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        PrintLabel("signal", prefix);
        HighlightLinePrint(LoopSignalName(signal_), Highlight::Magenta);
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<LoopSignalStmt>(signal_);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class ReturnSignalStmt  : public Stmt {
public:
    std::unique_ptr<Expr> value_;

public:
    ReturnSignalStmt(std::unique_ptr<Expr> value)
    :   value_(std::move(value))
    {
        type_ = Type::ReturnSignalStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        if (value_) value_->Print(prefix, "value");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<ReturnSignalStmt>(ChildClone(value_));
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class ForStmt           : public Stmt {
public:
    std::unique_ptr<IdExpr>     iter_;
    std::unique_ptr<Expr>       data_;
    std::unique_ptr<BlockExpr>  body_;

public:
    ForStmt(
        std::unique_ptr<IdExpr>     iter,
        std::unique_ptr<Expr>       data,
        std::unique_ptr<BlockExpr>  body
    )
    :   iter_(std::move(iter)),
        data_(std::move(data)),
        body_(std::move(body))
    {
        type_ = Type::ForStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        if (iter_) iter_->Print(prefix, "iter");
        if (data_) data_->Print(prefix, "data");
        if (body_) body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<ForStmt>(
            ChildClone(iter_),
            ChildClone(data_),
            ChildClone(body_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
class WhileStmt         : public Stmt {
public:
    std::unique_ptr<Expr>      cond_;
    std::unique_ptr<BlockExpr> body_;

public:
    WhileStmt(
        std::unique_ptr<Expr>      cond,
        std::unique_ptr<BlockExpr> body
    )
    :   cond_(std::move(cond)),
        body_(std::move(body))
    {
        type_ = Type::WhileStmt;
    }

    void PrintImpl(const std::string& prefix) override {
        if (cond_) cond_->Print(prefix, "cond");
        if (body_) body_->Print(prefix, "body");
    }

    std::unique_ptr<AstNode> Clone() const override {
        auto node = std::make_unique<WhileStmt>(
            ChildClone(cond_),
            ChildClone(body_)
        );
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};

// Program

class Program           : public BlockExpr {
public:
    Program(std::vector<std::unique_ptr<AstNode>>& children)
    :   BlockExpr(children)
    {
        type_ = Type::Program;
    }

    std::unique_ptr<AstNode> Clone() const override {
        std::vector<std::unique_ptr<AstNode>> children = {};
        for (auto& child : children_) {
            children.emplace_back(ChildClone(child));
        }

        auto node = std::make_unique<Program>(children);
        node->resolved_type_ = resolved_type_;
        node->loc_ = loc_;
        return node;
    }
};
