
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <format>
#include <vector>

#include "sema/defs/const.hpp"
#include "llvm/IR/Constants.h"
#include "llvm/IR/ConstantFold.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instructions.h"

#include "common/log.hpp"
#include "common/defs/opertype.hpp"
#include "common/utils/utf8.hpp"
#include "xcompiler/builtin.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/defs/fn.hpp"
#include "xcompiler/ir/gen.hpp"

namespace xcompiler {

    // Declare

    // └─ Expr

    void IRGen::Declare(FnExpr& node) {
        auto* caller      = node.overload_->caller_type();
        bool  is_function = caller == nullptr;
        bool  is_main     = is_function && node.name_ == "main";

        // Return Type
        auto return_llvm_type = LlvmType(node.return_resolved_type_);
        if (is_main) {
            return_llvm_type = llvm::Type::getInt32Ty(llvm_context());
        }

        // Params Type
        std::vector<llvm::Type*> params_type = {};
        if (!is_function) {
            params_type.emplace_back(llvm::PointerType::get(llvm_context(), 0));    // self
        }
        if (node.params_) {
            for (auto& e : node.params_->exprs_) {
                auto param = (DeclExpr*)(e.get());
                params_type.emplace_back(LlvmType(param->resolved_type_));
            }
        }

        // Llvm Function
        std::string fn_name = "main";
        if (!is_main) {
            if (is_function) fn_name = module_name_full_ + "::";
            else             fn_name = caller->name() + "::";
            fn_name += node.name_ + node.overload_->ParamsPrint();
        }

        auto fn_llvm_type = llvm::FunctionType::get(
            return_llvm_type, params_type, false    // non-variable params
        );
        
        auto fn = llvm::Function::Create(
            fn_llvm_type,
            llvm::Function::ExternalLinkage,
            fn_name,
            llvm_module()
        );
        llvm_fn_table_.Add(&node, fn);

        // Implement
        if (caller) {
            TypeImplTable::Lookup(caller)->MethodAdd(
                node.name_, fn, *node.overload_
            );
        }
        else if (node.name_ != "main") {
            FnImplTable::Add(node.name_, node.overload_, std::make_unique<LangFnImpl>(fn));
        }
    }

    void IRGen::Declare(StructDeclExpr& node) {
        bool has_make = false;
        
        for (auto& child : node.body_->children_) {
            if (child->type_ == AstNode::Type::FnExpr) {
                auto& fnexpr = (FnExpr&)*child;
                if (fnexpr.name_ == sema::type_protocol::kMake) has_make = true;
                Declare(fnexpr);
            }
        }

        if (!has_make) {
            auto* type  = node.resolved_type_;
            auto* basic = (sema::BasicType*)type->BasicTypeGet();

            if (basic->constructor_table().LookupTry(sema::type_protocol::kMake)) {
                TypeImplTable::Lookup(type)->ConstructorAdd(sema::type_protocol::kMake,
                    [type](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
                        return llvm::Constant::getNullValue(gen.LlvmType(type));
                    },
                    sema::FnOverload(type)
                );
            }
        }
    }

    void IRGen::Declare(EnumDeclExpr& node) {
        bool has_make = false;
        for (auto& child : node.body_->children_) {
            if (child->type_ == AstNode::Type::FnExpr) {
                auto& fnexpr = (FnExpr&)*child;
                if (fnexpr.name_ == sema::type_protocol::kMake) has_make = true;
                Declare(fnexpr);
            }
        }

        if (!has_make) {
            auto* type = node.resolved_type_;

            TypeImplTable::Lookup(type)->ConstructorAdd(sema::type_protocol::kMake,
                [type](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
                    return llvm::Constant::getNullValue(gen.LlvmType(type));
                },
                sema::FnOverload(type)
            );
        }
    }

    // └─ Program

    void IRGen::Declare(Program& node) {
        for (auto& child : ((BlockExpr&)node).children_) {
            Declare(*child);
        }
    }

    // Process

    // └─ Expr

    llvm::Value* IRGen::Process(BlockExpr& node, const std::function<void()>& on_scope_ready) {

        // Scope Push
        slot_scope_.Push();
        state_.release_var_scopes_.emplace_back();
        state_.release_val_scopes_.emplace_back();
        if (on_scope_ready) on_scope_ready();

        try {
            for (auto& child : node.children_) {
                if (HasBlockTerm()) continue;   // ignore code after term
                Process(*child);
            }
        }
        catch (...) {

            // Scope Pop
            slot_scope_.Pop();
            state_.release_var_scopes_.pop_back();
            state_.release_val_scopes_.pop_back();
            throw;
        }

        // Release variables
        // For normal block, it will release all normal variables.
        // But if it belongs to a block that contains an early exit stmt,
        // this stmt will concurrently perform the ReleaseEmit() when it is executed
        if (!HasBlockTerm()) ReleaseEmit(state_.release_var_scopes_.size() - 1);

        // Scope Pop
        slot_scope_.Pop();
        state_.release_var_scopes_.pop_back();
        state_.release_val_scopes_.pop_back();
        return nullptr;
    }

    llvm::Value* IRGen::Process(DeclExpr& node) {
        // Module: only constants are allowed, and they have no storage
        if (!state_.fn_) {
            if (node.modifier_ & VarModifier::Const) return nullptr;
        }

        // Destructure
        if (!node.tuple_ids_.empty()) {
            auto* tuple_type = (sema::TupleType*)node.value_->resolved_type_->ReferenceUnwrap();
            auto  value      = ValCopy(*node.value_);

            for (size_t i = 0; i < node.tuple_ids_.size(); i++) {
                auto& name = node.tuple_ids_[i];
                if (name == "_") continue;

                auto* elem_type = tuple_type->elems()[i];
                auto* elem_val  = llvm_builder().CreateExtractValue(value, i);
                auto* elem_slot = SlotCreate(LlvmType(elem_type), name);
                llvm_builder().CreateStore(elem_val, elem_slot);

                if (elem_type->kind() != sema::Type::Kind::Reference) {
                    state_.release_var_scopes_.back().emplace_back(elem_slot, elem_type);
                }
                slot_scope_.Declare(name, elem_slot);
            }
            return nullptr;
        }

        auto var_type = node.resolved_type_;
        auto var_slot = SlotCreate(LlvmType(var_type), node.id_);

        // Reference Type
        if (node.resolved_type_->kind() == sema::Type::Kind::Reference) {
            llvm::Value* addr = nullptr;

            // x: i32& = &y, or x := &y
            if (auto* refexpr = dynamic_cast<RefExpr*>(node.value_.get())) {
                addr = Process(*refexpr);
            }

            // x := r, r is a reference variable
            else if (auto* idexpr = dynamic_cast<IdExpr*>(node.value_.get())) {
                addr = IdAddrGet(*idexpr);
            }

            // x = fn(), return a reference
            else {
                addr = Process(*node.value_);
            }

            llvm_builder().CreateStore(addr, var_slot);
        }

        // Non-Reference Type
        else {
            if (node.value_) {
                auto val_type = node.value_->resolved_type_->ReferenceUnwrap();
                auto val      = ValCopy(*node.value_);

                llvm_builder().CreateStore(
                    TypeImplTable::Cast(*this, val, val_type, var_type, node.loc_),
                    var_slot
                );
            }
            else {
                llvm_builder().CreateStore(
                    llvm::Constant::getNullValue(var_slot->getAllocatedType()), var_slot
                );
            }

            // Register for release at scope exit
            state_.release_var_scopes_.back().emplace_back(var_slot, var_type);
        }

        slot_scope_.Declare(node.id_, var_slot);
        return nullptr;
    }

    llvm::Value* IRGen::Process(IdExpr& node) {
        if (node.module_const_decl_) {
            return ModuleConstantValueGet(node.module_const_decl_);
        }

        auto var       = IdAddrGet(node);
        auto llvm_type = LlvmType(node.resolved_type_->ReferenceUnwrap());
        return llvm_builder().CreateLoad(llvm_type, var, node.name_);
    }

    llvm::Value* IRGen::Process(RefExpr& node) {
        return IdAddrGet(*(IdExpr*)node.target_.get());
    }

    llvm::Value* IRGen::Process(OperExpr& node) {
        using enum OperType;

        auto OperCall = [&](sema::Type* type, std::string_view name, std::vector<Arg> args) {
            return ValOwn(
                TypeImplTable::Lookup(type, node.loc_)->MethodCall(*this, name, std::move(args), node.loc_),
                node.resolved_type_
            );
        };

        // Binary: Pick

        if (node.oper_type_ == Pick) {
            auto caller_type      = node.lexpr_->resolved_type_;
            auto caller_type_impl = TypeImplTable::Lookup(caller_type, node.loc_);
            auto idx_type         = node.rexpr_->resolved_type_->ReferenceUnwrap();

            llvm::Value* caller_addr = nullptr;
            {
                // IdExpr
                if      (auto idexpr = dynamic_cast<IdExpr*>(node.lexpr_.get())) {
                    caller_addr = IdAddrGet(*idexpr);
                }
                
                // Reference Type
                else if (node.lexpr_->resolved_type_->kind() == sema::Type::Kind::Reference) {
                    caller_addr = Process(*node.lexpr_);
                }
                
                // Temp Value
                else {
                    caller_addr = ValBorrow(ExprValGet(*node.lexpr_), node.lexpr_->resolved_type_);
                }
            }
            auto caller_arg = Arg(
                caller_addr,
                sema::TypeTable::ReferenceTypeGet(caller_type->ReferenceUnwrap())
            );

            if (idx_type->Is("range")) {
                return caller_type_impl->MethodCall(*this, sema::type_protocol::kPick, {
                    caller_arg, Arg(ExprValGet(*node.rexpr_), idx_type)
                }, node.loc_);
            }
            else {
                auto* const i64_ = sema::TypeTable::i64_;
                auto  idx_val    = TypeImplTable::Cast(*this, ExprValGet(*node.rexpr_), idx_type, i64_, node.loc_);
                return caller_type_impl->MethodCall(*this, sema::type_protocol::kPick, {
                    caller_arg, Arg(idx_val, i64_)
                }, node.loc_);
            }
        }

        // Unary

        auto lval = ExprValGet(*node.lexpr_);
        {
            auto ltype = node.lexpr_->resolved_type_->ReferenceUnwrap();
            switch (node.oper_type_) {
                case Neg: return OperCall(ltype, sema::type_protocol::kNeg, { ArgRefMake(lval, ltype) });  // tmp value is packaged as arg
                case Not: return OperCall(ltype, sema::type_protocol::kNot, { ArgRefMake(lval, ltype) });
                default:  break;
            }
        }

        // Binary

        // └─ Short Circuit Boolean Evaluation
        if (node.oper_type_ == OperType::And || node.oper_type_ == OperType::Or) {

            // Blocks
            auto fn         = llvm_builder().GetInsertBlock()->getParent();
            auto block_lval = llvm_builder().GetInsertBlock();
            auto block_rval = BlockCreate(".shortcircuit.rval", fn);
            auto block_end  = BlockCreate(".shortcircuit.end", fn);

            // Lval Block: Add Jump Instruction
            if (node.oper_type_ == OperType::And) {
                // true && -> rval block
                // false   -> end  block
                llvm_builder().CreateCondBr(lval, block_rval, block_end);
            }
            else {
                llvm_builder().CreateCondBr(lval, block_end, block_rval);
            }

            // Rval Block
            llvm_builder().SetInsertPoint(block_rval);  // write in rval block
            auto rval = Process(*node.rexpr_);
            auto rval_end = llvm_builder().GetInsertBlock(); 
            BlockTermCreate(block_end);

            // End Block
            llvm_builder().SetInsertPoint(block_end);
            auto phi = llvm_builder().CreatePHI(
                llvm_builder().getInt1Ty(), 2
            );
            
            if (node.oper_type_ == OperType::And) {
                // false &&
                phi->addIncoming(llvm_builder().getFalse(), block_lval);
                // true &&
                phi->addIncoming(rval, rval_end);
            }
            else {
                // true ||
                phi->addIncoming(llvm_builder().getTrue(), block_lval);
                // false ||
                phi->addIncoming(rval, rval_end);
            }

            return ValOwn(phi, node.resolved_type_);
        }

        auto rval = ExprValGet(*node.rexpr_);
        {
            // XXX
            // Left, Right and Common Type
            auto ltype    = node.lexpr_->resolved_type_->ReferenceUnwrap();
            auto rtype    = node.rexpr_->resolved_type_->ReferenceUnwrap();
            auto com_type = sema::TypeTable::CommonTypeGet({ ltype, rtype });

            // Left Fallback
            if (!com_type) {
                std::string_view method_name = {};
                switch (node.oper_type_) {
                    case Plus:  method_name = sema::type_protocol::kPlus;  break;
                    case Minus: method_name = sema::type_protocol::kMinus; break;
                    case Star:  method_name = sema::type_protocol::kStar;  break;
                    case Slash: method_name = sema::type_protocol::kSlash; break;
                    case ModT:  method_name = sema::type_protocol::kModt;  break;
                    case ModF:  method_name = sema::type_protocol::kModf;  break;
                    case Gt:    method_name = sema::type_protocol::kGt;    break;
                    case Lt:    method_name = sema::type_protocol::kLt;    break;
                    case Ge:    method_name = sema::type_protocol::kGe;    break;
                    case Le:    method_name = sema::type_protocol::kLe;    break;
                    case Eq:    method_name = sema::type_protocol::kEq;    break;
                    case Neq:   method_name = sema::type_protocol::kNeq;   break;
                    default: break;
                }

                if (method_name.empty()) {
                    throw LogErr(LogStage::Xcompiler, std::format(
                        "cannot make type '{}' compatible with '{}'",
                        ltype->name(), rtype->name()
                    ), node.loc_);
                }

                auto method          = sema::TypeTable::MethodLookup(ltype, method_name, node.loc_);
                auto method_overload = method->OverloadLookup(ltype, { rtype }, node.loc_);
                auto method_params   = method_overload->params_type_fix()[0];

                if (rtype != method_params) {
                    rval = TypeImplTable::Cast(*this, rval, rtype, method_params, node.loc_);
                }

                return OperCall(ltype, method_name, {
                    ArgRefMake(lval, ltype),
                    Arg(rval, method_params)
                });
            }

            // Call
            lval = TypeImplTable::Cast(*this, lval, ltype, com_type, node.loc_);
            rval = TypeImplTable::Cast(*this, rval, rtype, com_type, node.loc_);
            switch (node.oper_type_) {
                case Plus:  return OperCall(com_type, sema::type_protocol::kPlus,  { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Minus: return OperCall(com_type, sema::type_protocol::kMinus, { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Star:  return OperCall(com_type, sema::type_protocol::kStar,  { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Slash: return OperCall(com_type, sema::type_protocol::kSlash, { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case ModT:  return OperCall(com_type, sema::type_protocol::kModt,  { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case ModF:  return OperCall(com_type, sema::type_protocol::kModf,  { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Gt:    return OperCall(com_type, sema::type_protocol::kGt,    { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Lt:    return OperCall(com_type, sema::type_protocol::kLt,    { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Ge:    return OperCall(com_type, sema::type_protocol::kGe,    { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Le:    return OperCall(com_type, sema::type_protocol::kLe,    { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Eq:    return OperCall(com_type, sema::type_protocol::kEq,    { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Neq:   return OperCall(com_type, sema::type_protocol::kNeq,   { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case And:   return OperCall(com_type, sema::type_protocol::kAnd,   { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                case Or:    return OperCall(com_type, sema::type_protocol::kOr,    { ArgRefMake(lval, com_type), Arg(rval, com_type) });
                default:    return nullptr;
            }
        }
    }

    llvm::Value* IRGen::Process(RangeExpr& node) {

        // Value
        auto iter_type      = node.iter_type_;
        auto iter_llvm_type = LlvmType(iter_type);

        auto left_val = TypeImplTable::Cast(*this,
            ExprValGet(*node.lexpr_), node.lexpr_->resolved_type_->ReferenceUnwrap(), iter_type, node.loc_
        );
        auto right_val = TypeImplTable::Cast(*this,
            ExprValGet(*node.rexpr_), node.rexpr_->resolved_type_->ReferenceUnwrap(), iter_type, node.loc_
        );
        
        llvm::Value* step_val = nullptr;
        if (node.step_) {
            step_val = TypeImplTable::Cast(*this,
                Process(*node.step_), node.step_->resolved_type_->ReferenceUnwrap(), iter_type, node.loc_
            );
        }
        else {
            if (iter_type->Is("i32") || iter_type->Is("i64")) {
                step_val = llvm::ConstantInt::get(iter_llvm_type, 1);
            }
            else {
                step_val = llvm::ConstantFP::get(iter_llvm_type, 1.0);
            }
        }

        auto is_closed_val = llvm_builder().getInt1(node.is_closed_);

        // Package
        auto gen_type = llvm::StructType::get(
            llvm_context(),
            // left, right, step, is_closed
            { iter_llvm_type, iter_llvm_type, iter_llvm_type, llvm_builder().getInt1Ty() }
        );
        return StructTypeValCreate(
            gen_type,
            { left_val, right_val, step_val, is_closed_val }
        );
    }

    llvm::Value* IRGen::Process(ArrayLitExpr& node) {
        auto& exprs = node.elems_->exprs_;

        // Empty
        if (!node.elem_type_) {
            auto null_data = llvm::ConstantPointerNull::get(
                llvm::PointerType::get(llvm_context(), 0)
            );
            return ValOwn(StructTypeValCreate(
                LlvmType(node.resolved_type_),
                { null_data, llvm_builder().getInt64(0) }
            ), node.resolved_type_);
        }

        // Non-Empty
        else {

            // Elem
            size_t len       = exprs.size();
            size_t size_elem = llvm_module()->getDataLayout().getTypeAllocSize(
                LlvmType(node.elem_type_)
            );
            size_t size      = len * size_elem;

            // Data
            auto data = llvm_builder().CreateCall(LibC_malloc(*this), {
                llvm_builder().getInt64(size)
            });
            for (size_t i = 0; i < len; i++) {
                auto addr = llvm_builder().CreateInBoundsGEP(
                    llvm_builder().getInt8Ty(), data, {
                        llvm_builder().getInt64(i * size_elem)
                    }
                );
                llvm_builder().CreateStore(ValCopy(*exprs[i]), addr);
            }

            // Package
            return ValOwn(StructTypeValCreate(
                LlvmType(node.resolved_type_),
                { data, llvm_builder().getInt64(len) }
            ), node.resolved_type_);
        }
    }

    llvm::Value* IRGen::Process(FnExpr& node) {

        // Llvm Function
        auto fn = llvm_fn_table_.Lookup(&node);

        // IR
        auto block_entry = BlockCreate(".entry", fn);
        llvm_builder().SetInsertPoint(block_entry);

        // State
        state_.fn_ = fn;
        state_.fn_return_type_ = node.return_resolved_type_;

        // Args Name
        auto*  caller = node.overload_->caller_type();
        size_t offset = caller ? 1 : 0;
        {
            size_t i = 0;
            for (auto& arg : fn->args()) {
                if (i == 0 && caller) {
                    arg.setName("self");
                }
                else {
                    auto p = (DeclExpr*)(node.params_->exprs_[i - offset].get());
                    arg.setName(p->id_);
                }
                i++;
            }
        }

        // Block
        Process(*node.body_, [&]() {
            size_t i = 0;
            for (auto& arg : fn->args()) {

                // Self
                if (i == 0 && caller) {
                    auto self_slot = SlotCreate(arg.getType(), "self");

                    llvm_builder().CreateStore(&arg, self_slot);
                    slot_scope_.Declare("self", self_slot);
                    i++;
                    continue;
                }

                auto param      = (DeclExpr*)node.params_->exprs_[i - offset].get();
                auto param_type = param->resolved_type_;
                auto var_name   = arg.getName().str();
                auto var_slot   = SlotCreate(arg.getType(), var_name);

                // Store Arg's Value
                llvm_builder().CreateStore(&arg, var_slot);

                // Copy if not Reference Type
                if (param_type->kind() != sema::Type::Kind::Reference) {
                    auto copied = TypeImplTable::Lookup(param_type)->MethodCall(*this, sema::type_protocol::kCopy, {
                        Arg(var_slot, sema::TypeTable::ReferenceTypeGet(param_type))
                    });
                    
                    llvm_builder().CreateStore(copied, var_slot);
                    state_.release_var_scopes_.back().emplace_back(var_slot, param_type);
                }

                slot_scope_.Declare(var_name, var_slot);
                i++;
            }
        });

        // Return Stmt
        // Each block requires a terminal symbol,
        // including return value, the unreachable stmt...
        BlockTermCreate([&]() {
            auto return_llvm_type = fn->getReturnType();
            if (return_llvm_type->isVoidTy())
                llvm_builder().CreateRetVoid();
            else
                llvm_builder().CreateRet(llvm::ConstantInt::get(return_llvm_type, 0));
        });

        state_.fn_ = nullptr;
        return nullptr;
    }

    llvm::Value* IRGen::Process(FnCallExpr& node) {

        // Cast: i32(expr)
        if (node.cast_type_) {
            auto& arg  = *node.args_->exprs_[0];
            auto  val  = ExprValGet(arg);
            auto  from = arg.resolved_type_->ReferenceUnwrap();

            return ValOwn(
                TypeImplTable::Cast(*this, val, from, node.cast_type_, node.loc_),
                node.resolved_type_
            );
        }
        
        // Constructor: T(expr...)
        // FnCall:      fn(expr)
        else {
            // Overload
            auto* overload   = node.callee_overload_;
            auto& params_fix = overload->params_type_fix();

            // Args
            std::vector<Arg> args = {};
            if (node.args_) {
                for (size_t i = 0; i < node.args_->exprs_.size(); i++) {
                    auto& expr = node.args_->exprs_[i];

                    // Reference Type
                    if (i < params_fix.size() &&
                        params_fix[i] &&
                        params_fix[i]->kind() == sema::Type::Kind::Reference
                    ) {
                        llvm::Value* addr = nullptr;

                        // call fn(a), a: i32;
                        if (auto idexpr = dynamic_cast<IdExpr*>(expr.get())) {
                            addr = IdAddrGet(*idexpr);
                        }

                        // call fn(&a)
                        else {
                            addr = Process(*expr);
                        }

                        args.emplace_back(addr, params_fix[i]);
                    }

                    // Non-Reference Type
                    else {
                        auto arg_val  = ExprValGet(*expr);
                        auto arg_type = expr->resolved_type_->ReferenceUnwrap();
                        auto param    = (i < params_fix.size()) ? params_fix[i] : nullptr;

                        if (param && arg_type != param) {
                            arg_val  = TypeImplTable::Cast(*this, arg_val, arg_type, param, node.loc_);
                            arg_type = param;
                        }

                        args.emplace_back(arg_val, arg_type);
                    }
                }
            }

            // Call
            if (auto impl = FnImplTable::LookupTry(overload)) {
                if (auto native = dynamic_cast<NativeFnImpl*>(impl)) {
                    return ValOwn(native->impl()(*this, args), node.resolved_type_);
                }
                if (auto lang   = dynamic_cast<LangFnImpl*>(impl)) {
                    std::vector<llvm::Value*> vals = {};
                    for (auto& arg : args) {
                        vals.emplace_back(arg.val());
                    }
                    return ValOwn(
                        llvm_builder().CreateCall(lang->impl(), vals), node.resolved_type_
                    );
                }
            }

            throw LogErr(LogStage::Xcompiler, std::format(
                "undefined function '{}'", overload->name()
            ), node.loc_);
        }
    }

    llvm::Value* IRGen::Process(MethodCallExpr& node) {
        
        // Overload
        auto  overload   = node.callee_overload_;
        auto& params_fix = overload->params_type_fix();

        // Caller
        auto caller_type      = node.caller_->resolved_type_;
        auto caller_type_impl = TypeImplTable::Lookup(caller_type->BasicTypeGet(), node.loc_);

        llvm::Value* caller_addr = nullptr;
        {
            // IdExpr: a.len()
            if (auto idexpr = dynamic_cast<IdExpr*>(node.caller_.get())) {
                caller_addr = IdAddrGet(*idexpr);
            }

            // Reference Type: str[0].clear()
            else if (node.caller_->resolved_type_->kind() == sema::Type::Kind::Reference) {
                caller_addr = Process(*node.caller_);
            }

            // Temp Value: 3.plus(4)
            else {
                caller_addr = ValBorrow(ExprValGet(*node.caller_), node.caller_->resolved_type_);
            }
        }

        // Args
        std::vector<Arg> args = {};
        args.emplace_back(Arg{
            caller_addr,
            sema::TypeTable::ReferenceTypeGet(caller_type->ReferenceUnwrap())
        });
        if (node.args_) {
            for (size_t i = 0; i < node.args_->exprs_.size(); i++) {
                auto& expr = node.args_->exprs_[i];

                // Reference Type
                if (i < params_fix.size() &&
                    params_fix[i] &&
                    params_fix[i]->kind() == sema::Type::Kind::Reference
                ) {
                    llvm::Value* addr = nullptr;

                    // call fn(a), a: i32;
                    if (auto idexpr = dynamic_cast<IdExpr*>(expr.get())) {
                        addr = IdAddrGet(*idexpr);
                    }

                    // call fn(&a)
                    else {
                        addr = Process(*expr);
                    }

                    args.emplace_back(addr, params_fix[i]);
                }

                // Non-Reference Type
                else {
                    auto arg_val  = ExprValGet(*expr);
                    auto arg_type = expr->resolved_type_->ReferenceUnwrap();
                    auto param    = (i < params_fix.size()) ? params_fix[i] : nullptr;

                    if (param && arg_type != param) {
                        arg_val  = TypeImplTable::Cast(*this, arg_val, arg_type, param, node.loc_);
                        arg_type = param;
                    }

                    args.emplace_back(arg_val, arg_type);
                }
            }
        }

        // Call
        if (auto impl = caller_type_impl->MethodLookupTry(overload)) {
            if (auto native = dynamic_cast<NativeFnImpl*>(impl)) {
                return ValOwn(native->impl()(*this, args), node.resolved_type_);
            }
            if (auto lang   = dynamic_cast<LangFnImpl*>(impl)) {
                std::vector<llvm::Value*> vals = {};
                for (auto& arg : args) {
                    vals.emplace_back(arg.val());
                }
                return ValOwn(
                    llvm_builder().CreateCall(lang->impl(), vals), node.resolved_type_
                );
            }
        }

        throw LogErr(LogStage::Xcompiler, std::format(
            "undefined method '{}'", overload->name()
        ), node.loc_);
    }

    llvm::Value* IRGen::Process(StructDeclExpr& node) {
        for (auto& child : node.body_->children_) {
            if (child->type_ == AstNode::Type::FnExpr) Process((FnExpr&)*child);
        }
        return nullptr;
    }

    llvm::Value* IRGen::Process(StructLitExpr& node) {
        auto* struct_type      = (sema::StructType*)node.lit_type_->resolved_type_;
        auto  struct_llvm_type = StructTypeGet(struct_type);

        // Value
        llvm::Value* value = llvm::Constant::getNullValue(struct_llvm_type);

        // Fields
        std::function<void(FieldInitExpr&)> FieldInitProcess = [&](FieldInitExpr& init) {
            auto& field = struct_type->fields()[struct_type->field_indices().at(init.id_->name_)];

            // Reference Type
            if (field.type_->kind() == sema::Type::Kind::Reference) {
                // IdExpr
                if (auto* idexpr = dynamic_cast<IdExpr*>(init.value_.get())) {
                    value = llvm_builder().CreateInsertValue(
                        value, IdAddrGet(*idexpr), field.index_
                    );
                }

                // RefExpr
                else {
                    value = llvm_builder().CreateInsertValue(
                        value, Process(*init.value_), field.index_
                    );
                }
            }

            // Non-Reference Type
            else {
                auto*        field_val_type = init.value_->resolved_type_->ReferenceUnwrap();
                llvm::Value* field_val      = ValCopy(*init.value_);

                // Cast
                if (field_val_type != field.type_) {
                    field_val = TypeImplTable::Cast(
                        *this, field_val, field_val_type, field.type_, node.loc_
                    );
                }

                value = llvm_builder().CreateInsertValue(value, field_val, field.index_);
            }
        };

        for (auto& child : node.body_->children_) {
            if (child->type_ == AstNode::Type::Exprs) {
                for (auto& expr : ((Exprs&)*child).exprs_) {
                    FieldInitProcess((FieldInitExpr&)*expr);
                }
            }
            else {
                FieldInitProcess((FieldInitExpr&)*child);
            }
        }

        return ValOwn(value, node.resolved_type_);
    }

    llvm::Value* IRGen::Process(FieldAccessExpr& node) {
        auto* struct_type      = (sema::StructType*)node.base_->resolved_type_->ReferenceUnwrap();
        auto  struct_llvm_type = StructTypeGet(struct_type);

        // Base
        llvm::Value* base_addr = nullptr;
        {
            // IdExpr
            if      (auto* idexpr = dynamic_cast<IdExpr*>(node.base_.get())) {
                base_addr = IdAddrGet(*idexpr);
            }
            
            // Reference Type
            else if (node.base_->resolved_type_->kind() == sema::Type::Kind::Reference) {
                base_addr = Process(*node.base_);
            }
            
            // Temp Value
            else {
                base_addr = ValBorrow(ExprValGet(*node.base_), struct_type);
            }
        }

        // Field
        auto* field_addr = llvm_builder().CreateStructGEP(struct_llvm_type, base_addr, node.field_index_);
        auto& field      = struct_type->fields()[node.field_index_];
        if (field.type_->kind() == sema::Type::Kind::Reference) {
            return llvm_builder().CreateLoad(
                llvm::PointerType::get(llvm_context(), 0), field_addr
            );
        }

        return field_addr;
    }

    llvm::Value* IRGen::Process(EnumDeclExpr& node) {
        for (auto& child : node.body_->children_) {
            if (child->type_ == AstNode::Type::FnExpr) Process((FnExpr&)*child);
        }
        return nullptr;
    }

    llvm::Value* IRGen::Process(TupleLitExpr& node) {
        auto* tuple_type      = (sema::TupleType*)node.resolved_type_;
        auto  tuple_llvm_type = TupleTypeGet(tuple_type);

        // Value
        llvm::Value* value = llvm::Constant::getNullValue(tuple_llvm_type);

        auto& exprs = node.elems_->exprs_;
        for (size_t i = 0; i < exprs.size(); i++) {
            auto& expr      = exprs[i];
            auto* elem_type = tuple_type->elems()[i];

            // Reference Type
            if (elem_type->kind() == sema::Type::Kind::Reference) {
                // IdExpr
                if (auto* idexpr = dynamic_cast<IdExpr*>(expr.get())) {
                    value = llvm_builder().CreateInsertValue(
                        value, IdAddrGet(*idexpr), i
                    );
                }

                // RefExpr
                else {
                    value = llvm_builder().CreateInsertValue(
                        value, Process(*expr), i
                    );
                }
            }

            // Non-Reference Type
            else {
                auto*        expr_type = expr->resolved_type_->ReferenceUnwrap();
                llvm::Value* expr_val  = ValCopy(*expr);

                if (expr_type != elem_type) {
                    expr_val = TypeImplTable::Cast(
                        *this, expr_val, expr_type, elem_type, node.loc_
                    );
                }

                value = llvm_builder().CreateInsertValue(value, expr_val, i);
            }
        }

        return ValOwn(value, node.resolved_type_);
    }

    llvm::Value* IRGen::Process(PathExpr& node) {
        if (auto* module_constant = node.ModuleConstDeclGet()) {
            return ModuleConstantValueGet(module_constant);
        }
        if (auto* enum_variant    = node.EnumVariantGet()) {
            return llvm::ConstantInt::get(LlvmType(node.resolved_type_), enum_variant->index_);
        }

        Path path = {};
        for (auto& segment : node.segments_) path.Add(segment->name_);

        throw LogErr(LogStage::Xcompiler, std::format(
            "undefined identifier '{}'", path.Print()
        ), node.loc_);
    }

    // └─ Const

    llvm::Value* IRGen::Process(NumConst& node) {
        auto type = node.resolved_type_;
        if (type->Is("i32")) return llvm::ConstantInt::get(llvm::Type::getInt32Ty(llvm_context()), node.resolved_value_.integer_);
        if (type->Is("i64")) return llvm::ConstantInt::get(llvm::Type::getInt64Ty(llvm_context()), node.resolved_value_.integer_);
        if (type->Is("f32")) return llvm::ConstantFP::get(llvm::Type::getFloatTy(llvm_context()),  node.resolved_value_.floating_);
        if (type->Is("f64")) return llvm::ConstantFP::get(llvm::Type::getDoubleTy(llvm_context()), node.resolved_value_.floating_);
        std::unreachable();
    }

    llvm::Value* IRGen::Process(BoolConst& node) {
        return node.value_
            ? llvm::ConstantInt::getTrue(llvm_context())
            : llvm::ConstantInt::getFalse(llvm_context());
    }

    llvm::Value* IRGen::Process(CharConst& node) {
        return llvm::ConstantInt::get(llvm::Type::getInt32Ty(llvm_context()), node.codepoint_);
    }

    llvm::Value* IRGen::Process(StringConst& node) {
        
        // Codepoints
        size_t i = 0;
        auto& str = node.value_;    // store as bytes
        std::vector<uint32_t> codepoints = {};
        while (i < str.size()) {
            // 0xxxxxxx
            // 110xxxxx 10xxxxxx
            // 1110xxxx 10xxxxxx 10xxxxxx
            // 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
            // getting bytes_len from the first byte

            auto&  codepoint = codepoints.emplace_back(0);
            size_t bytes_len = utf8::BytesCntGet((uint8_t)str[i], LogStage::Xcompiler, node.loc_);
            utf8::Decode(
                reinterpret_cast<const uint8_t *>(str.data()) + i,
                str.size() - i,
                codepoint,
                LogStage::Xcompiler,
                node.loc_
            );
            i += bytes_len;
        }

        // Data
        auto len  = codepoints.size();
        auto size = len * 4;    // utf32, 4bytes
        auto data = llvm_builder().CreateCall(LibC_malloc(*this), {
            llvm_builder().getInt64(size)
        });
        
        for (size_t j = 0; j < len; j++) {
            auto addr = llvm_builder().CreateInBoundsGEP(
                llvm_builder().getInt32Ty(), data, { llvm_builder().getInt64(j) }
            );
            llvm_builder().CreateStore(
                llvm_builder().getInt32(codepoints[j]), addr
            );
        }

        // Package
        return ValOwn(StructTypeValCreate(
            LlvmType(node.resolved_type_),
            { data, llvm_builder().getInt64(len) }
        ), node.resolved_type_);
    }

    // └─ Stmt

    llvm::Value* IRGen::Process(ExprStmt& node) {
        if (!node.expr_) return nullptr;

        ExprValGet(*node.expr_);
        return nullptr;
    }

    llvm::Value* IRGen::Process(AssignStmt& node) {
        auto target_type = node.target_->resolved_type_->ReferenceUnwrap();

        // Use @assign
        if (sema::TypeTable::MethodLookupTry(target_type, sema::type_protocol::kAssign)) {
            auto target_val  = Process(*node.target_);
            auto target_addr = ValBorrow(target_val, target_type);

            auto val_type = node.value_->resolved_type_->ReferenceUnwrap();
            auto val      = ExprValGet(*node.value_);

            TypeImplTable::Lookup(target_type, node.loc_)->MethodCall(*this, sema::type_protocol::kAssign, {
                Arg(target_addr, sema::TypeTable::ReferenceTypeGet(target_type)),
                Arg(val, val_type)
            }, node.loc_);
            return nullptr;
        }

        // Replace
        else {
            llvm::Value* target_addr = nullptr;
            if      (auto idexpr = dynamic_cast<IdExpr*>(node.target_.get())) {
                target_addr = IdAddrGet(*idexpr);
            }
            else if (node.target_->resolved_type_->kind() == sema::Type::Kind::Reference) {
                target_addr = Process(*node.target_);
            }
            else {
                throw LogErr(LogStage::Xcompiler, "cannot assign to a non-referenceable value", node.loc_);
            }

            // Value
            auto val_type = node.value_->resolved_type_->ReferenceUnwrap();
            auto val      = ValCopy(*node.value_);

            // Release Var's Value
            TypeImplTable::Lookup(target_type, node.loc_)->MethodCall(*this, sema::type_protocol::kRelease, {
                Arg(target_addr, sema::TypeTable::ReferenceTypeGet(target_type))
            }, node.loc_);

            // Assign
            llvm_builder().CreateStore(
                TypeImplTable::Cast(*this, val, val_type, target_type, node.loc_),
                target_addr
            );
            return nullptr;
        }
    }

    llvm::Value* IRGen::Process(CondStmt& node) {
        auto fn        = llvm_builder().GetInsertBlock()->getParent();
        auto block_end = BlockCreate(".cond.end", fn);

        std::function<void(CondStmt&)> Emit = [&](CondStmt& node_sub) {

            // Cond
            if (!node_sub.cond_) {
                Process(*node_sub.then_);
                BlockTermCreate(block_end);
                return;
            }
            auto cond_val = Process(*node_sub.cond_);

            // Blocks
            auto fn_sub     = llvm_builder().GetInsertBlock()->getParent();
            auto block_then = BlockCreate(".cond.then", fn_sub);
            auto block_else = BlockCreate(".cond.else", fn_sub);

            // This Block
            llvm_builder().CreateCondBr(cond_val, block_then, block_else);

            // Then Block
            llvm_builder().SetInsertPoint(block_then);
            Process(*node_sub.then_);
            BlockTermCreate(block_end);

            // Else Block
            llvm_builder().SetInsertPoint(block_else);
            if (node_sub.next_)
                Emit(*node_sub.next_);
            else
                BlockTermCreate(block_end);
        };

        Emit(node);
        llvm_builder().SetInsertPoint(block_end);
        return nullptr;
    }

    llvm::Value* IRGen::Process(MatchStmt& node) {
        auto* target_type = node.target_->resolved_type_->ReferenceUnwrap();
        auto* target_val  = ExprValGet(*node.target_);

        // Blocks
        auto* fn          = llvm_builder().GetInsertBlock()->getParent();
        auto* block_end   = BlockCreate(".match.end", fn);

        // Struct Target
        if (auto* struct_type = dynamic_cast<sema::StructType*>(target_type)) {
            auto* target_slot = SlotCreate(LlvmType(struct_type), ".match.target");
            llvm_builder().CreateStore(target_val, target_slot);

            std::function<llvm::Value*(Pattern&, llvm::Value*, sema::Type*)>
                PatternTest = [&](Pattern& pattern, llvm::Value* addr, sema::Type* type)
                -> llvm::Value*
            {
                switch (pattern.type_) {
                    // Any Pattern
                    case AstNode::Type::AnyPattern: {
                        return llvm_builder().getTrue();
                    }

                    // Const Pattern
                    case AstNode::Type::ConstPattern: {
                        auto& const_pattern = (ConstPattern&)pattern;
                        auto* value         = llvm_builder().CreateLoad(
                            LlvmType(type), addr
                        );
                        auto* constant = ModuleConstantEval(
                            *const_pattern.value_, type
                        );

                        return llvm_builder().CreateICmpEQ(value, constant);
                    }

                    // Struct Pattern
                    case AstNode::Type::StructPattern: {
                        auto& struct_pattern         = (StructPattern&)pattern;
                        auto* field_struct_type      = (sema::StructType*)type;
                        auto* field_struct_llvm_type = StructTypeGet(field_struct_type);
                        llvm::Value* result          = llvm_builder().getTrue();

                        for (auto& field : struct_pattern.fields_) {
                            auto  it           = field_struct_type->field_indices().find(field.id_);
                            auto& target_field = field_struct_type->fields()[it->second];
                            auto* field_addr   = llvm_builder().CreateStructGEP(
                                field_struct_llvm_type, addr, target_field.index_
                            );

                            auto* test = PatternTest(
                                *field.pattern_,
                                field_addr,
                                target_field.type_
                            );
                            result = llvm_builder().CreateAnd(result, test);
                        }

                        return result;
                    }
                
                    default: std::unreachable();
                }
            };

            // Branches
            auto& branches = node.body_->children_;
            for (size_t i = 0; i < branches.size(); i++) {
                auto& branch = (MatchBranchExpr&)*branches[i];

                // Any Pattern
                if (branch.pattern_->type_ == AstNode::Type::AnyPattern) {
                    Process(*branch.body_);
                    BlockTermCreate(block_end);
                    break;
                }

                // Test
                auto* block_body = BlockCreate(".match.body", fn);
                auto* block_next = i + 1 < branches.size()
                    ? BlockCreate(".match.next", fn)
                    : block_end;

                auto* test = PatternTest(
                    *branch.pattern_, target_slot, struct_type
                );
                llvm_builder().CreateCondBr(test, block_body, block_next);

                // Body
                llvm_builder().SetInsertPoint(block_body);
                Process(*branch.body_);
                BlockTermCreate(block_end);

                if (i + 1 >= branches.size()) break;
                llvm_builder().SetInsertPoint(block_next);
            }

            llvm_builder().SetInsertPoint(block_end);
            return nullptr;
        }

        // Const Target
        else {
            auto* switch_inst = llvm_builder().CreateSwitch(target_val, block_end);

            for (auto& child : node.body_->children_) {
                auto& branch = (MatchBranchExpr&)*child;
                auto* block  = BlockCreate(".match.branch", fn);

                // Const Pattern
                if      (branch.pattern_->type_ == AstNode::Type::ConstPattern) {
                    auto& pattern  = (ConstPattern&)*branch.pattern_;
                    auto* constant = llvm::cast<llvm::ConstantInt>(
                        ModuleConstantEval(*pattern.value_, target_type)
                    );
                    switch_inst->addCase(constant, block);
                }

                // Any Pattern
                else if (branch.pattern_->type_ == AstNode::Type::AnyPattern) {
                    switch_inst->setDefaultDest(block);
                }

                // Body
                llvm_builder().SetInsertPoint(block);
                Process(*branch.body_);
                BlockTermCreate(block_end);
            }

            llvm_builder().SetInsertPoint(block_end);
        }
        
        return nullptr;
    }

    llvm::Value* IRGen::Process(LoopSignalStmt& node) {
        if (state_.loop_nextblocks_.empty()) {
            throw LogErr(LogStage::Xcompiler, "'break' or 'continue' outside of loop", node.loc_);
        }

        auto& nextblock = state_.loop_nextblocks_.back();

        // Release loop-body scopes before leaving the body
        ReleaseEmit(nextblock.release_scope_depth_);

        llvm_builder().CreateBr(
            node.signal_ == LoopSignal::Continue ?
                nextblock.continue_ : nextblock.break_
        );
        return nullptr;
    }

    llvm::Value* IRGen::Process(ReturnSignalStmt& node) {
        if (node.value_) {
            auto val_type = node.value_->resolved_type_->ReferenceUnwrap();
            auto val      = ValCopy(*node.value_);

            // Release all scopes before leaving the function
            ReleaseEmit(0);

            llvm_builder().CreateRet(
                TypeImplTable::Cast(*this, val, val_type, state_.fn_return_type_, node.loc_)
            );
        }
        else {
            ReleaseEmit(0);
            llvm_builder().CreateRetVoid();
        }
        return nullptr;
    }

    llvm::Value* IRGen::Process(ForStmt& node) {
        auto data = ExprValGet(*node.data_);

        auto Iterate = [&](llvm::Value* data_ptr, llvm::Value* offset, llvm::Value* len, llvm::Type* elem_llvm_type) {
            auto& builder   = llvm_builder();
            auto  elem_size = llvm_module()->getDataLayout().getTypeAllocSize(elem_llvm_type);
            auto  iter_slot = SlotCreate(elem_llvm_type, node.iter_->name_);

            // Blocks
            auto fn          = builder.GetInsertBlock()->getParent();
            auto block_entry = builder.GetInsertBlock();
            auto block_cond  = BlockCreate(".for.cond", fn);
            auto block_body  = BlockCreate(".for.body", fn);
            auto block_step  = BlockCreate(".for.step", fn);
            auto block_end   = BlockCreate(".for.end",  fn);

            // Cond Block
            builder.CreateBr(block_cond);
            builder.SetInsertPoint(block_cond);
            auto counter = builder.CreatePHI(builder.getInt64Ty(), 2);
            {
                counter->addIncoming(builder.getInt64(0), block_entry);
                builder.CreateCondBr(builder.CreateICmpSLT(counter, len), block_body, block_end);
            }

            // Body Block
            builder.SetInsertPoint(block_body);
            {
                auto idx      = builder.CreateAdd(offset, counter);
                auto byte_off = builder.CreateMul(idx, builder.getInt64(elem_size));
                auto elem     = builder.CreateInBoundsGEP(builder.getInt8Ty(), data_ptr, { byte_off });
                builder.CreateStore(builder.CreateLoad(elem_llvm_type, elem), iter_slot);

                state_.loop_nextblocks_.emplace_back(State::LoopNextBlock{
                    block_step, block_end, state_.release_var_scopes_.size()
                });
                Process(*node.body_, [&] { slot_scope_.Declare(node.iter_->name_, iter_slot); });
                state_.loop_nextblocks_.pop_back();

                BlockTermCreate(block_step);
            }

            // Step Block
            builder.SetInsertPoint(block_step);
            {
                auto next = builder.CreateAdd(counter, builder.getInt64(1));
                builder.CreateBr(block_cond);
                counter->addIncoming(next, builder.GetInsertBlock());
            }

            // End Block
            builder.SetInsertPoint(block_end);
        };

        // range
        if      (node.data_->resolved_type_->Is("range")) {
            auto range_type     = (sema::ParametricType*)node.data_->resolved_type_->ReferenceUnwrap();
            auto iter_type      = range_type->params_type()[0];
            auto iter_type_impl = TypeImplTable::Lookup(iter_type, node.loc_);
            auto left_val       = llvm_builder().CreateExtractValue(data, 0);
            auto right_val      = llvm_builder().CreateExtractValue(data, 1);
            auto step_val       = llvm_builder().CreateExtractValue(data, 2);
            auto is_closed_val  = llvm_builder().CreateExtractValue(data, 3);

            auto Cmp = [&](std::string_view name, llvm::Value* a, llvm::Value* b) {
                return iter_type_impl->MethodCall(*this, name, {
                    ArgRefMake(a, iter_type), Arg(b, iter_type)
                }, node.loc_);
            };

            // Iterator
            auto iter_slot = SlotCreate(LlvmType(iter_type), node.iter_->name_);
            llvm_builder().CreateStore(left_val, iter_slot);

            // Blocks
            auto fn         = llvm_builder().GetInsertBlock()->getParent();
            auto block_cond = BlockCreate(".for.cond", fn);
            auto block_body = BlockCreate(".for.body", fn);
            auto block_step = BlockCreate(".for.step", fn);
            auto block_end  = BlockCreate(".for.end", fn);

            // Cond Block
            llvm_builder().CreateBr(block_cond);
            llvm_builder().SetInsertPoint(block_cond);
            {
                auto iter_val = llvm_builder().CreateLoad(LlvmType(iter_type), iter_slot);

                auto is_up = Cmp(sema::type_protocol::kGe, right_val, left_val);   // increasing
                auto ge    = Cmp(sema::type_protocol::kGe, iter_val, right_val);
                auto gt    = Cmp(sema::type_protocol::kGt, iter_val, right_val);
                auto le    = Cmp(sema::type_protocol::kLe, iter_val, right_val);
                auto lt    = Cmp(sema::type_protocol::kLt, iter_val, right_val);

                auto overstep_inc = llvm_builder().CreateSelect(is_closed_val, gt, ge);
                auto overstep_dec = llvm_builder().CreateSelect(is_closed_val, lt, le);
                auto overstep     = llvm_builder().CreateSelect(is_up, overstep_inc, overstep_dec);

                llvm_builder().CreateCondBr(overstep, block_end, block_body);
            }

            // Body Block
            llvm_builder().SetInsertPoint(block_body);
            {
                state_.loop_nextblocks_.emplace_back(State::LoopNextBlock{
                    block_step, block_end, state_.release_var_scopes_.size()
                });
                Process(*node.body_, [&] { slot_scope_.Declare(node.iter_->name_, iter_slot); });
                state_.loop_nextblocks_.pop_back();

                // Entry step block to iterate var
                // Before this, there might already be a term here, such as 'break'
                // So it is necessary to determine the existence of term
                BlockTermCreate(block_step);
            }

            // Step Block
            llvm_builder().SetInsertPoint(block_step);
            {
                auto iter_val      = llvm_builder().CreateLoad(LlvmType(iter_type), iter_slot);
                auto iter_val_next = Cmp(sema::type_protocol::kPlus, iter_val, step_val);
                llvm_builder().CreateStore(iter_val_next, iter_slot);
                llvm_builder().CreateBr(block_cond);
            }

            // End Block
            llvm_builder().SetInsertPoint(block_end);
        }

        // array
        else if (node.data_->resolved_type_->Is("array")) {
            auto array_type = (sema::ParametricType*)node.data_->resolved_type_->ReferenceUnwrap();
            auto elem_type  = array_type->params_type()[0];
            Iterate(
                llvm_builder().CreateExtractValue(data, 0),
                llvm_builder().getInt64(0),
                llvm_builder().CreateExtractValue(data, 1),
                LlvmType(elem_type)
            );
        }

        // arrayview
        else if (node.data_->resolved_type_->Is("arrayview")) {
            auto view_type = (sema::ParametricType*)node.data_->resolved_type_->ReferenceUnwrap();
            auto elem_type = view_type->params_type()[0];
            auto arr_val   = llvm_builder().CreateLoad(LlvmType(sema::TypeTable::array_), llvm_builder().CreateExtractValue(data, 0));
            Iterate(
                llvm_builder().CreateExtractValue(arr_val, 0),
                llvm_builder().CreateExtractValue(data, 1),
                llvm_builder().CreateExtractValue(data, 2),
                LlvmType(elem_type)
            );
        }

        // string
        else if (node.data_->resolved_type_->Is("string")) {
            Iterate(
                llvm_builder().CreateExtractValue(data, 0),
                llvm_builder().getInt64(0),
                llvm_builder().CreateExtractValue(data, 1),
                llvm_builder().getInt32Ty()
            );
        }

        // stringview
        else if (node.data_->resolved_type_->Is("stringview")) {
            auto str_val = llvm_builder().CreateLoad(LlvmType(sema::TypeTable::string_), llvm_builder().CreateExtractValue(data, 0));
            Iterate(
                llvm_builder().CreateExtractValue(str_val, 0),
                llvm_builder().CreateExtractValue(data, 1),
                llvm_builder().CreateExtractValue(data, 2),
                llvm_builder().getInt32Ty()
            );
        }

        return nullptr;
    }

    llvm::Value* IRGen::Process(WhileStmt& node) {

        // Blocks
        auto fn         = llvm_builder().GetInsertBlock()->getParent();
        auto block_cond = BlockCreate(".while.cond", fn);
        auto block_body = BlockCreate(".while.body", fn);
        auto block_end  = BlockCreate(".while.end", fn);
    
        // This Block
        llvm_builder().CreateBr(block_cond);

        // Cond Block
        llvm_builder().SetInsertPoint(block_cond);
        auto cond_val = Process(*node.cond_);
        llvm_builder().CreateCondBr(cond_val, block_body, block_end);

        // Body Block
        llvm_builder().SetInsertPoint(block_body);
        state_.loop_nextblocks_.emplace_back(State::LoopNextBlock{
            .continue_            = block_cond,
            .break_               = block_end,
            .release_scope_depth_ = state_.release_var_scopes_.size()
        });
        Process(*node.body_);
        state_.loop_nextblocks_.pop_back();
        BlockTermCreate(block_cond);

        llvm_builder().SetInsertPoint(block_end);
        return nullptr;
    }

    // └─ Program

    llvm::Value* IRGen::Process(Program& node) {
        for (auto& child : node.children_) Process(*child);
        return nullptr;
    }
}
