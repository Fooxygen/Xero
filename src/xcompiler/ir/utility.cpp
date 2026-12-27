
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/defs/const.hpp"
#include "llvm/ADT/APSInt.h"

#include "xcompiler/defs/fn.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/ir/gen.hpp"

namespace xcompiler {

    // Type

    llvm::Type*       IRGen::LlvmType(sema::Type* type) {
        if (type->kind() == sema::Type::Kind::Reference) {
            return llvm::PointerType::get(llvm_context(), 0);
        }

        if (type->kind() == sema::Type::Kind::Binding) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "unresolved binding type '{}'", type->name()
            ));
        }

        if (type->Is("none")) {
            return llvm::Type::getVoidTy(llvm_context());
        }
        if (type->Is("bool")) {
            return llvm::Type::getInt1Ty(llvm_context());
        }
        if (type->Is("byte")) {
            return llvm::Type::getInt8Ty(llvm_context());
        }
        if (type->Is("i32")) {
            return llvm::Type::getInt32Ty(llvm_context());
        }
        if (type->Is("i64")) {
            return llvm::Type::getInt64Ty(llvm_context());
        }
        if (type->Is("f32")) {
            return llvm::Type::getFloatTy(llvm_context());
        }
        if (type->Is("f64")) {
            return llvm::Type::getDoubleTy(llvm_context());
        }
        if (type->Is("char")) {
            return llvm::Type::getInt32Ty(llvm_context());
        }
        if (type->Is("string") || type->Is("array"))  {
            return llvm::StructType::get(llvm_context(), {
                    llvm::PointerType::get(llvm_context(), 0),      // data
                    llvm::Type::getInt64Ty(llvm_context())          // len
                }
            );
        }
        if (type->Is("arrayview") || type->Is("stringview")) {
            return llvm::StructType::get(llvm_context(), {
                    llvm::PointerType::get(llvm_context(), 0),      // org
                    llvm::Type::getInt64Ty(llvm_context()),         // offset
                    llvm::Type::getInt64Ty(llvm_context())          // len
                }
            );
        }
        if (type->Is("mem") || type->Is("memview")) {
            return llvm::StructType::get(llvm_context(), {
                    llvm::PointerType::get(llvm_context(), 0),      // data
                    llvm::Type::getInt64Ty(llvm_context())          // cap or len
                }
            );
        }
        if (type->Is("range")) {
            auto parametric_type = (sema::ParametricType*)type;
            auto elem_type       = LlvmType(parametric_type->params_type()[0]);
            return llvm::StructType::get(llvm_context(),
                { elem_type, elem_type, elem_type, llvm_builder().getInt1Ty() }
            );
        }
        if (auto struct_type = dynamic_cast<sema::StructType*>(type)) {
            return StructTypeGet(struct_type);
        }
        if (auto tuple_type = dynamic_cast<sema::TupleType*>(type)) {
            return TupleTypeGet(tuple_type);
        }
        if (dynamic_cast<sema::EnumType*>(type)) {
            return llvm::Type::getInt32Ty(llvm_context());
        }

        throw LogErr(LogStage::Xcompiler, std::format(
            "undefined type '{}'", type->name()
        ));
    }

    llvm::StructType* IRGen::StructTypeGet(sema::StructType* type) {
        auto it = struct_types_.find(type);
        if (it != struct_types_.end()) return it->second;

        auto llvm_type = llvm::StructType::create(llvm_context(), type->name());
        struct_types_[type] = llvm_type;

        std::vector<llvm::Type*> fields = {};
        for (auto& field : type->fields()) {
            fields.emplace_back(LlvmType(field.type_));
        }
        llvm_type->setBody(fields);
        return llvm_type;
    }

    llvm::StructType* IRGen::TupleTypeGet(sema::TupleType* type) {
        auto it = tuple_types_.find(type);
        if (it != tuple_types_.end()) return it->second;

        auto llvm_type = llvm::StructType::create(llvm_context(), type->name());
        tuple_types_[type] = llvm_type;

        std::vector<llvm::Type*> elems = {};
        for (auto* elem : type->elems()) {
            elems.emplace_back(LlvmType(elem));
        }
        llvm_type->setBody(elems);
        return llvm_type;
    }

    // IR

    llvm::AllocaInst* IRGen::SlotCreate(llvm::Type* type, const std::string& name) {
        llvm::IRBuilder<> builder_alloc(
            &state_.fn_->getEntryBlock(), state_.fn_->getEntryBlock().begin()
        );
        return builder_alloc.CreateAlloca(type, nullptr, name);
    }

    llvm::BasicBlock* IRGen::BlockCreate(const std::string& name, llvm::Function* fn) {
        return llvm::BasicBlock::Create(llvm_context(), name, fn);
    }

    void              IRGen::BlockTermCreate(llvm::BasicBlock* term) {
        if (!HasBlockTerm()) llvm_builder().CreateBr(term);
    }

    void              IRGen::BlockTermCreate(std::function<void()> callback) {
        if (!HasBlockTerm()) callback();
    }

    bool              IRGen::HasBlockTerm() {
        // Program is a top-level node and has no BasicBlock
        auto block = llvm_builder().GetInsertBlock();
        return block && block->getTerminator() != nullptr;
    }

    void              IRGen::ReleaseEmit(size_t target_depth) {
        for (size_t depth = state_.release_var_scopes_.size(); depth > target_depth; depth--) {

            // Variables
            {
                auto& scope = state_.release_var_scopes_[depth - 1];
                for (auto scope_it = scope.rbegin(); scope_it != scope.rend(); ++scope_it) {
                    TypeImplTable::Lookup(scope_it->type)->MethodCall(*this, sema::type_protocol::kRelease, {
                        Arg(scope_it->slot, sema::TypeTable::ReferenceTypeGet(scope_it->type))
                    });
                }
            }

            // Values
            {
                auto& scope = state_.release_val_scopes_[depth - 1];
                for (auto scope_it = scope.rbegin(); scope_it != scope.rend(); ++scope_it) {
                    TypeImplTable::Lookup(scope_it->type)->MethodCall(*this, sema::type_protocol::kRelease, {
                        Arg(scope_it->slot, sema::TypeTable::ReferenceTypeGet(scope_it->type))
                    });
                }
            }
        }
    }

    llvm::Value*      IRGen::StructTypeValCreate(llvm::Type* type, llvm::ArrayRef<llvm::Value*> fields) {
        auto value = (llvm::Value*)llvm::PoisonValue::get(type);
        int  idx   = 0;
        for (auto field : fields) {
            value = llvm_builder().CreateInsertValue(value, field, idx++);
        }
        return value;
    }

    // Module Constant

    llvm::Constant*   IRGen::ModuleConstantValueGet(const DeclExpr* node) {

        // Cache
        if (auto it = module_constant_values_.find(node); it != module_constant_values_.end()) {
            return it->second;
        }

        // Cyclic Definition
        if (!module_constant_visiting_.insert(node).second) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "cyclic definition of module constant '{}'", node->id_
            ), node->loc_);
        }

        // Eval
        llvm::Constant* value = nullptr;
        try {
            value = ModuleConstantEval(*node->value_, node->resolved_type_);
        }
        catch (...) {
            module_constant_visiting_.erase(node);
            throw;
        }

        module_constant_visiting_.erase(node);
        module_constant_values_[node] = value;
        return value;
    }

    llvm::Constant*   IRGen::ModuleConstantCast(llvm::Constant* value, sema::Type* from, sema::Type* to) {
        if (from == to) return value;

        const auto& f = from->name();
        const auto& t = to->name();

        // Number

        if (f  == "i32" && t == "i64") {
            auto* ci = llvm::cast<llvm::ConstantInt>(value);
            return llvm::ConstantInt::get(
                llvm::Type::getInt64Ty(llvm_context()),
                ci->getValue().sext(64)
            );
        }
        if (f  == "i64" && t == "i32") {
            auto* ci = llvm::cast<llvm::ConstantInt>(value);
            return llvm::ConstantInt::get(
                llvm::Type::getInt32Ty(llvm_context()),
                ci->getValue().trunc(32)
            );
        }
        if ((f == "i32" || f == "i64") && t == "f32") {
            auto* ci = llvm::cast<llvm::ConstantInt>(value);
            return llvm::ConstantFP::get(
                llvm::Type::getFloatTy(llvm_context()),
                (double)(ci->getSExtValue())
            );
        }
        if ((f == "i32" || f == "i64") && t == "f64") {
            auto* ci = llvm::cast<llvm::ConstantInt>(value);
            return llvm::ConstantFP::get(
                llvm::Type::getDoubleTy(llvm_context()),
                (double)(ci->getSExtValue())
            );
        }
        if (f  == "f32" && t == "f64") {
            auto* fp = llvm::cast<llvm::ConstantFP>(value);
            return llvm::ConstantFP::get(
                llvm::Type::getDoubleTy(llvm_context()),
                fp->getValueAPF().convertToDouble()
            );
        }
        if (f  == "f64" && t == "f32") {
            auto* fp = llvm::cast<llvm::ConstantFP>(value);
            return llvm::ConstantFP::get(
                llvm::Type::getFloatTy(llvm_context()),
                fp->getValueAPF().convertToFloat()
            );
        }
        if ((f == "f32" || f == "f64") && t == "i32") {
            auto* fp = llvm::cast<llvm::ConstantFP>(value);

            llvm::APSInt result(32, false);
            bool         is_exact = false;
            fp->getValueAPF().convertToInteger(
                result, llvm::APFloat::rmTowardZero, &is_exact
            );

            return llvm::ConstantInt::get(
                llvm::Type::getInt32Ty(llvm_context()), result
            );
        }
        if ((f == "f32" || f == "f64") && t == "i64") {
            auto* fp = llvm::cast<llvm::ConstantFP>(value);

            llvm::APSInt result(64, false);
            bool         is_exact = false;
            fp->getValueAPF().convertToInteger(
                result, llvm::APFloat::rmTowardZero, &is_exact
            );

            return llvm::ConstantInt::get(
                llvm::Type::getInt64Ty(llvm_context()), result
            );
        }

        // Enum

        if (dynamic_cast<sema::EnumType*>(from)) {
            auto* ci = llvm::cast<llvm::ConstantInt>(value);
            if (t == "i32") {
                return llvm::ConstantInt::get(
                    llvm::Type::getInt32Ty(llvm_context()),
                    ci->getValue().zextOrTrunc(32)
                );
            }
            if (t == "i64") {
                return llvm::ConstantInt::get(
                    llvm::Type::getInt64Ty(llvm_context()),
                    ci->getValue().zext(64)
                );
            }
        }

        throw LogErr(LogStage::Xcompiler, std::format(
            "module constant type '{}' is not castable to '{}'", f, t
        ));
    }

    llvm::Constant*   IRGen::ModuleConstantEval(Expr& node, sema::Type* expected) {
        using enum OperType;

        if (auto* numconst   = dynamic_cast<NumConst*>(&node)) {
            return ModuleConstantCast(
                (llvm::Constant*)Process(*numconst),
                numconst->resolved_type_,
                expected
            );
        }
        if (auto* boolconst  = dynamic_cast<BoolConst*>(&node)) {
            return ModuleConstantCast(
                (llvm::Constant*)Process(*boolconst),
                boolconst->resolved_type_,
                expected
            );
        }
        if (auto* charconst  = dynamic_cast<CharConst*>(&node)) {
            return ModuleConstantCast(
                (llvm::Constant*)Process(*charconst),
                charconst->resolved_type_,
                expected
            );
        }
        
        if (auto* fncallexpr = dynamic_cast<FnCallExpr*>(&node); fncallexpr && fncallexpr->cast_type_) {
            auto& arg  = *fncallexpr->args_->exprs_[0];
            auto* from = arg.resolved_type_->ReferenceUnwrap();
            auto* result = ModuleConstantCast(
                ModuleConstantEval(arg, from),
                from,
                fncallexpr->cast_type_
            );

            return ModuleConstantCast(result, fncallexpr->cast_type_, expected);
        }
        if (auto* idexpr     = dynamic_cast<IdExpr*>(&node)) {
            if (!idexpr->module_const_decl_) {
                throw LogErr(LogStage::Xcompiler, std::format(
                    "identifier '{}' is not a module constant", idexpr->name_
                ), idexpr->loc_);
            }
            return ModuleConstantCast(
                ModuleConstantValueGet(idexpr->module_const_decl_),
                idexpr->module_const_decl_->resolved_type_,
                expected
            );
        }
        if (auto* pathexpr   = dynamic_cast<PathExpr*>(&node)) {
            if (auto* decl    = pathexpr->ModuleConstDeclGet()) {
                return ModuleConstantCast(
                    ModuleConstantValueGet(decl),
                    decl->resolved_type_,
                    expected
                );
            }
            if (auto* variant = pathexpr->EnumVariantGet()) {
                return ModuleConstantCast(
                    llvm::ConstantInt::get(LlvmType(pathexpr->resolved_type_), variant->index_),
                    pathexpr->resolved_type_,
                    expected
                );
            }

            throw LogErr(LogStage::Xcompiler,
                "path is not a module constant or enum variant", pathexpr->loc_);
        }

        // Operation

        auto* op = dynamic_cast<OperExpr*>(&node);
        if (!op) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "expression '{}' is not a module constant expression",
                node.TypeName()
            ), node.loc_);
        }

        // └─ Unary

        if (op->oper_type_ == Neg) {
            auto* type   = op->lexpr_->resolved_type_->ReferenceUnwrap();
            auto* value  = ModuleConstantEval(*op->lexpr_, type);
            auto* result = value->getType()->isFloatingPointTy()
                ? llvm::ConstantFoldUnaryInstruction(llvm::Instruction::FNeg, value)
                : llvm::ConstantExpr::getNeg(value);
            if (!result) {
                throw LogErr(LogStage::Xcompiler, "invalid module constant expression", op->loc_);
            }
            return ModuleConstantCast(result, op->resolved_type_, expected);
        }

        // └─ Binary

        auto* ltype    = op->lexpr_->resolved_type_->ReferenceUnwrap();
        auto* rtype    = op->rexpr_->resolved_type_->ReferenceUnwrap();
        auto* com_type = sema::TypeTable::CommonTypeGet({ ltype, rtype });
        if (!com_type) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "type '{}' is incompatible with '{}'",
                ltype->name(), rtype->name()
            ), op->loc_);
        }

        auto* lhs = ModuleConstantEval(*op->lexpr_, com_type);
        auto* rhs = ModuleConstantEval(*op->rexpr_, com_type);
        auto  is_float = lhs->getType()->isFloatingPointTy();

        llvm::Constant* result = nullptr;
        switch (op->oper_type_) {
            case Plus:
                result = llvm::ConstantFoldBinaryInstruction(
                    is_float ? llvm::Instruction::FAdd : llvm::Instruction::Add,
                    lhs, rhs
                );
                break;
            case Minus:
                result = llvm::ConstantFoldBinaryInstruction(
                    is_float ? llvm::Instruction::FSub : llvm::Instruction::Sub,
                    lhs, rhs
                );
                break;
            case Star:
                result = llvm::ConstantFoldBinaryInstruction(
                    is_float ? llvm::Instruction::FMul : llvm::Instruction::Mul,
                    lhs, rhs
                );
                break;
            case Slash:
                result = llvm::ConstantFoldBinaryInstruction(
                    is_float ? llvm::Instruction::FDiv : llvm::Instruction::SDiv,
                    lhs, rhs
                );
                break;
            case ModT:
                result = llvm::ConstantFoldBinaryInstruction(
                    is_float ? llvm::Instruction::FRem : llvm::Instruction::SRem,
                    lhs, rhs
                );
                break;
            case Eq:
                result = llvm::ConstantFoldCompareInstruction(
                    is_float ? llvm::CmpInst::FCMP_OEQ : llvm::CmpInst::ICMP_EQ,
                    lhs, rhs
                );
                break;
            case Neq:
                result = llvm::ConstantFoldCompareInstruction(
                    is_float ? llvm::CmpInst::FCMP_ONE : llvm::CmpInst::ICMP_NE,
                    lhs, rhs
                );
                break;
            default:
                throw LogErr(LogStage::Xcompiler, std::format(
                    "unsupported operator '{}' in module constant expression",
                    OperTypeName(op->oper_type_)
                ), op->loc_);
        }

        if (!result) {
            throw LogErr(LogStage::Xcompiler,
                "invalid module constant expression", op->loc_);
        }

        return ModuleConstantCast(result, op->resolved_type_, expected);
    }

    // Expr

    llvm::Value*      IRGen::IdAddrGet(IdExpr& node) {
        auto var = slot_scope_.Lookup(node.name_, node.loc_);

        // Reference Type
        if (node.resolved_type_->kind() == sema::Type::Kind::Reference) {
            var = llvm_builder().CreateLoad(
                llvm::PointerType::get(llvm_context(), 0), var,
                std::format(".{}.ref", node.name_)
            );
        }

        return var;
    }

    llvm::Value*      IRGen::ExprValGet(Expr& node) {
        auto val = Process(node);

        // Reference Type
        // Non-IdExpr
        if (val &&
            node.resolved_type_ &&
            node.resolved_type_->kind() == sema::Type::Kind::Reference &&
            !dynamic_cast<IdExpr*>(&node))
        {
            return llvm_builder().CreateLoad(
                LlvmType(node.resolved_type_->ReferenceUnwrap()), val
            );
        }
        return val;
    }

    llvm::Value*      IRGen::ValBorrow(llvm::Value* val, sema::Type* type) {
        auto slot = SlotCreate(LlvmType(type), ".val.slot");
        llvm_builder().CreateStore(val, slot);
        return slot;
    }

    llvm::Value*      IRGen::ValOwn(llvm::Value* val, sema::Type* type) {

        // Nothing to own
        if (!val || !type) return val;
        if (val->getType()->isVoidTy() || type->Is("none")) return val;

        // Reference Type
        if (type->kind() == sema::Type::Kind::Reference) return val;

        // No block scope to release the value in
        if (state_.release_val_scopes_.empty()) return val;

        auto slot = ValBorrow(val, type);
        state_.release_val_scopes_.back().emplace_back(slot, type);
        return val;
    }

    llvm::Value*      IRGen::ValCopy(Expr& node) {
        auto* type = node.resolved_type_->ReferenceUnwrap();

        // = a, IdExpr
        if (auto* idexpr = dynamic_cast<IdExpr*>(&node)) {
            // Module Constant
            if (idexpr->module_const_decl_) {
                return ModuleConstantValueGet(idexpr->module_const_decl_);
            }

            return TypeImplTable::Lookup(type)->MethodCall(*this, sema::type_protocol::kCopy, {
                Arg(IdAddrGet(*idexpr), sema::TypeTable::ReferenceTypeGet(type))
            });
        }

        // = s[0], Address
        if (node.resolved_type_->kind() == sema::Type::Kind::Reference) {
            return TypeImplTable::Lookup(type)->MethodCall(*this, sema::type_protocol::kCopy, {
                Arg(Process(node), sema::TypeTable::ReferenceTypeGet(type))
            });
        }

        // = 1 + 2, Value
        // The value is owned by its producer, so borrow its address for copy
        auto addr = ValBorrow(ExprValGet(node), type);
        return TypeImplTable::Lookup(type)->MethodCall(*this, sema::type_protocol::kCopy, {
            Arg(addr, sema::TypeTable::ReferenceTypeGet(type))
        });
    }

    Arg               IRGen::ArgRefMake(llvm::Value* val, sema::Type* type) {
        // Reference Type
        if (type->kind() == sema::Type::Kind::Reference) {
            return Arg(val, type);
        }
        return Arg(ValBorrow(val, type), sema::TypeTable::ReferenceTypeGet(type));
    }

    llvm::Value*      IRGen::ArgValGet(const Arg& arg) {
        if (arg.type()->kind() == sema::Type::Kind::Reference) {
            auto reference_type = (sema::ReferenceType*)arg.type();
            return llvm_builder().CreateLoad(
                LlvmType(reference_type->referred_type()),
                arg.val()
            );
        }
        return arg.val();
    }

    llvm::Value*      IRGen::ArgAddrGet(const Arg& arg) {
        if (arg.type()->kind() == sema::Type::Kind::Reference) return arg.val();
        return ValBorrow(arg.val(), arg.type());
    }
}
