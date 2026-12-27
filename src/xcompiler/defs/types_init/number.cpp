
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/defs/const.hpp"
#include "sema/defs/type.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/builtin.hpp"
#include "xcompiler/ir/gen.hpp"

namespace xcompiler {

    // Utility

    namespace {
        llvm::Value* Modf(IRGen& gen, const std::vector<Arg>& args) {
            auto& builder = gen.llvm_builder();
            auto  lval    = gen.ArgValGet(args[0]);
            auto  rval    = gen.ArgValGet(args[1]);

            // f32, f64
            if (lval->getType()->isFloatingPointTy()) {
                auto zero = llvm::ConstantFP::get(lval->getType(), 0.0);
                auto modt = builder.CreateFRem(lval, rval);
                auto is_modt_neq_zero = builder.CreateFCmpUNE(modt, zero);
                auto is_sign_diff     = builder.CreateXor(
                    builder.CreateFCmpOLT(modt, zero), builder.CreateFCmpOLT(rval, zero)
                );
                auto has_revise = builder.CreateAnd(is_modt_neq_zero, is_sign_diff);
                return builder.CreateFAdd(modt, builder.CreateSelect(has_revise, rval, zero));
            }
            
            // i32, i64
            else {
                auto zero = llvm::ConstantInt::get(lval->getType(), 0);
                auto modt = builder.CreateSRem(lval, rval);
                auto is_modt_neq_zero = builder.CreateICmpNE(modt, zero);
                auto is_sign_diff     = builder.CreateXor(
                    builder.CreateICmpSLT(modt, zero), builder.CreateICmpSLT(rval, zero)
                );
                auto has_revise = builder.CreateAnd(is_modt_neq_zero, is_sign_diff);
                return builder.CreateAdd(modt, builder.CreateSelect(has_revise, rval, zero));
            }
        }
    }

    // byte

    void TypeImplTable::Init_byte() {
        using ARGS          = const std::vector<Arg>&;

        auto* const none_   = sema::TypeTable::none_;
        auto* const bool_   = sema::TypeTable::bool_;
        auto* const byte_   = sema::TypeTable::byte_;
        auto* const i32_    = sema::TypeTable::i32_;
        auto* const i64_    = sema::TypeTable::i64_;
        auto* const f32_    = sema::TypeTable::f32_;
        auto* const f64_    = sema::TypeTable::f64_;
        auto* const char_   = sema::TypeTable::char_;

        auto  impl          = TypeImplTable::Set(TypeImpl(byte_));

        // @make

        impl->ConstructorAdd(sema::type_protocol::kMake,    [byte_](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
            return llvm::Constant::getNullValue(gen.LlvmType(byte_));
        }, sema::FnOverload(byte_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,         [](IRGen& gen, ARGS& args) {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(byte_));
        impl->MethodAdd(sema::type_protocol::kRelease,      [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // @cast

        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateZExt(gen.ArgValGet(args[0]), gen.llvm_builder().getInt32Ty());
        }, sema::FnOverload(i32_, {}, std::nullopt, sema::FnModifier::Cast));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateZExt(gen.ArgValGet(args[0]), gen.llvm_builder().getInt64Ty());
        }, sema::FnOverload(i64_, {}, std::nullopt, sema::FnModifier::Cast));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateUIToFP(gen.ArgValGet(args[0]), gen.llvm_builder().getFloatTy());
        }, sema::FnOverload(f32_, {}, std::nullopt, sema::FnModifier::Cast));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateUIToFP(gen.ArgValGet(args[0]), gen.llvm_builder().getDoubleTy());
        }, sema::FnOverload(f64_, {}, std::nullopt, sema::FnModifier::Cast));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateZExt(gen.ArgValGet(args[0]), gen.llvm_builder().getInt32Ty());
        }, sema::FnOverload(char_, {}, std::nullopt, sema::FnModifier::CastLossy));

        // Other

        impl->MethodAdd(sema::type_protocol::kPrint,        [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  str_fmt = builder.CreateGlobalString("%u", ".fmt.byte");
            auto  val     = builder.CreateZExt(gen.ArgValGet(args[0]), builder.getInt32Ty());
            builder.CreateCall(LibC_printf(gen), { str_fmt, val });
            return nullptr;
        }, sema::FnOverload(none_));
        
        impl->MethodAdd(sema::type_protocol::kPlus,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateAdd(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(byte_,  { byte_ }));
        impl->MethodAdd(sema::type_protocol::kMinus,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSub(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(byte_,  { byte_ }));
        impl->MethodAdd(sema::type_protocol::kStar,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateMul(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(byte_,  { byte_ }));
        impl->MethodAdd(sema::type_protocol::kSlash,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateUDiv(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(byte_,  { byte_ }));
        impl->MethodAdd(sema::type_protocol::kModt,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateURem(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(byte_,  { byte_ }));
        impl->MethodAdd(sema::type_protocol::kModf,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateURem(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(byte_,  { byte_ }));
        
        impl->MethodAdd(sema::type_protocol::kGt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpUGT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { byte_ }));
        impl->MethodAdd(sema::type_protocol::kLt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpULT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { byte_ }));
        impl->MethodAdd(sema::type_protocol::kGe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpUGE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { byte_ }));
        impl->MethodAdd(sema::type_protocol::kLe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpULE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { byte_ }));
        impl->MethodAdd(sema::type_protocol::kEq,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpEQ(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { byte_ }));
        impl->MethodAdd(sema::type_protocol::kNeq,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpNE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { byte_ }));
    }

    // i32

    void TypeImplTable::Init_i32() {
        using ARGS          = const std::vector<Arg>&;

        auto* const none_   = sema::TypeTable::none_;
        auto* const bool_   = sema::TypeTable::bool_;
        auto* const byte_   = sema::TypeTable::byte_;
        auto* const i32_    = sema::TypeTable::i32_;
        auto* const i64_    = sema::TypeTable::i64_;
        auto* const f32_    = sema::TypeTable::f32_;
        auto* const f64_    = sema::TypeTable::f64_;

        auto  impl          = TypeImplTable::Set(TypeImpl(i32_));

        // @make

        impl->ConstructorAdd(sema::type_protocol::kMake,    [i32_](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
            return llvm::Constant::getNullValue(gen.LlvmType(i32_));
        }, sema::FnOverload(i32_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,         [](IRGen& gen, ARGS& args) {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(i32_));
        impl->MethodAdd(sema::type_protocol::kRelease,      [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // @cast

        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateTrunc(gen.ArgValGet(args[0]), gen.llvm_builder().getInt8Ty());
        }, sema::FnOverload(byte_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSExt(gen.ArgValGet(args[0]), gen.llvm_builder().getInt64Ty());
        }, sema::FnOverload(i64_, {}, std::nullopt, sema::FnModifier::Cast));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSIToFP(gen.ArgValGet(args[0]), gen.llvm_builder().getFloatTy());
        }, sema::FnOverload(f32_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSIToFP(gen.ArgValGet(args[0]), gen.llvm_builder().getDoubleTy());
        }, sema::FnOverload(f64_, {}, std::nullopt, sema::FnModifier::Cast));

        // Other

        impl->MethodAdd(sema::type_protocol::kPrint,        [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  str_fmt = builder.CreateGlobalString("%d", ".fmt.i32");
            builder.CreateCall(LibC_printf(gen), { str_fmt, gen.ArgValGet(args[0]) });
            return nullptr;
        }, sema::FnOverload(none_));
        
        impl->MethodAdd(sema::type_protocol::kPlus,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateAdd(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i32_,  { i32_ }));
        impl->MethodAdd(sema::type_protocol::kMinus,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSub(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i32_,  { i32_ }));
        impl->MethodAdd(sema::type_protocol::kStar,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateMul(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i32_,  { i32_ }));
        impl->MethodAdd(sema::type_protocol::kSlash,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSDiv(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i32_,  { i32_ }));
        impl->MethodAdd(sema::type_protocol::kNeg,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateNeg(gen.ArgValGet(args[0]));
        }, sema::FnOverload(i32_));
        impl->MethodAdd(sema::type_protocol::kModt,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSRem(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i32_,  { i32_ }));
        impl->MethodAdd(sema::type_protocol::kModf,         [](IRGen& gen, ARGS& args) {
            return Modf(gen, args);
        }, sema::FnOverload(i32_,  { i32_ }));
        
        impl->MethodAdd(sema::type_protocol::kGt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSGT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i32_ }));
        impl->MethodAdd(sema::type_protocol::kLt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSLT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i32_ }));
        impl->MethodAdd(sema::type_protocol::kGe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSGE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i32_ }));
        impl->MethodAdd(sema::type_protocol::kLe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSLE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i32_ }));
        impl->MethodAdd(sema::type_protocol::kEq,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpEQ(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i32_ }));
        impl->MethodAdd(sema::type_protocol::kNeq,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpNE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i32_ }));
    }

    // i64

    void TypeImplTable::Init_i64() {
        using ARGS          = const std::vector<Arg>&;

        auto* const none_   = sema::TypeTable::none_;
        auto* const bool_   = sema::TypeTable::bool_;
        auto* const byte_   = sema::TypeTable::byte_;
        auto* const i32_    = sema::TypeTable::i32_;
        auto* const i64_    = sema::TypeTable::i64_;
        auto* const f32_    = sema::TypeTable::f32_;
        auto* const f64_    = sema::TypeTable::f64_;

        auto  impl          = TypeImplTable::Set(TypeImpl(i64_));

        // @make

        impl->ConstructorAdd(sema::type_protocol::kMake,    [i64_](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
            return llvm::Constant::getNullValue(gen.LlvmType(i64_));
        }, sema::FnOverload(i64_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,         [](IRGen& gen, ARGS& args) {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(i64_));
        impl->MethodAdd(sema::type_protocol::kRelease,      [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // @cast

        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateTrunc(gen.ArgValGet(args[0]), gen.llvm_builder().getInt8Ty());
        }, sema::FnOverload(byte_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateTrunc(gen.ArgValGet(args[0]), gen.llvm_builder().getInt32Ty());
        }, sema::FnOverload(i32_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSIToFP(gen.ArgValGet(args[0]), gen.llvm_builder().getFloatTy());
        }, sema::FnOverload(f32_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSIToFP(gen.ArgValGet(args[0]), gen.llvm_builder().getDoubleTy());
        }, sema::FnOverload(f64_, {}, std::nullopt, sema::FnModifier::CastLossy));

        // Other

        impl->MethodAdd(sema::type_protocol::kPrint,        [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  str_fmt = builder.CreateGlobalString("%lld", ".fmt.i64");
            builder.CreateCall(LibC_printf(gen), { str_fmt, gen.ArgValGet(args[0]) });
            return nullptr;
        }, sema::FnOverload(none_));
        
        impl->MethodAdd(sema::type_protocol::kPlus,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateAdd(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i64_,  { i64_ }));
        impl->MethodAdd(sema::type_protocol::kMinus,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSub(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i64_,  { i64_ }));
        impl->MethodAdd(sema::type_protocol::kStar,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateMul(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i64_,  { i64_ }));
        impl->MethodAdd(sema::type_protocol::kSlash,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSDiv(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i64_,  { i64_ }));
        impl->MethodAdd(sema::type_protocol::kNeg,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateNeg(gen.ArgValGet(args[0]));
        }, sema::FnOverload(i64_));
        impl->MethodAdd(sema::type_protocol::kModt,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateSRem(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(i64_,  { i64_ }));
        impl->MethodAdd(sema::type_protocol::kModf,         [](IRGen& gen, ARGS& args) {
            return Modf(gen, args);
        }, sema::FnOverload(i64_,  { i64_ }));
        
        impl->MethodAdd(sema::type_protocol::kGt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSGT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i64_ }));
        impl->MethodAdd(sema::type_protocol::kLt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSLT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i64_ }));
        impl->MethodAdd(sema::type_protocol::kGe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSGE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i64_ }));
        impl->MethodAdd(sema::type_protocol::kLe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpSLE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i64_ }));
        impl->MethodAdd(sema::type_protocol::kEq,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpEQ(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i64_ }));
        impl->MethodAdd(sema::type_protocol::kNeq,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpNE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { i64_ }));
    }

    // f32

    void TypeImplTable::Init_f32() {
        using ARGS          = const std::vector<Arg>&;

        auto* const none_   = sema::TypeTable::none_;
        auto* const bool_   = sema::TypeTable::bool_;
        auto* const byte_   = sema::TypeTable::byte_;
        auto* const i32_    = sema::TypeTable::i32_;
        auto* const i64_    = sema::TypeTable::i64_;
        auto* const f32_    = sema::TypeTable::f32_;
        auto* const f64_    = sema::TypeTable::f64_;

        auto  impl          = TypeImplTable::Set(TypeImpl(f32_));

        // @make

        impl->ConstructorAdd(sema::type_protocol::kMake,    [f32_](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
            return llvm::Constant::getNullValue(gen.LlvmType(f32_));
        }, sema::FnOverload(f32_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,         [](IRGen& gen, ARGS& args) {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(f32_));
        impl->MethodAdd(sema::type_protocol::kRelease,      [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // @cast

        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPToUI(gen.ArgValGet(args[0]), gen.llvm_builder().getInt8Ty());
        }, sema::FnOverload(byte_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPToSI(gen.ArgValGet(args[0]), gen.llvm_builder().getInt32Ty());
        }, sema::FnOverload(i32_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPToSI(gen.ArgValGet(args[0]), gen.llvm_builder().getInt64Ty());
        }, sema::FnOverload(i64_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPExt(gen.ArgValGet(args[0]), gen.llvm_builder().getDoubleTy());
        }, sema::FnOverload(f64_, {}, std::nullopt, sema::FnModifier::Cast));

        // Other

        impl->MethodAdd(sema::type_protocol::kPrint,        [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  str_fmt = builder.CreateGlobalString("%f", ".fmt.f32");
            builder.CreateCall(LibC_printf(gen), {
                str_fmt,
                builder.CreateFPExt(gen.ArgValGet(args[0]), builder.getDoubleTy())
            });
            return nullptr;
        }, sema::FnOverload(none_));
    
        impl->MethodAdd(sema::type_protocol::kPlus,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFAdd(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f32_,  { f32_ }));
        impl->MethodAdd(sema::type_protocol::kMinus,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFSub(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f32_,  { f32_ }));
        impl->MethodAdd(sema::type_protocol::kStar,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFMul(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f32_,  { f32_ }));
        impl->MethodAdd(sema::type_protocol::kSlash,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFDiv(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f32_,  { f32_ }));
        impl->MethodAdd(sema::type_protocol::kNeg,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFNeg(gen.ArgValGet(args[0]));
        }, sema::FnOverload(f32_));
        impl->MethodAdd(sema::type_protocol::kModt,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFRem(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f32_,  { f32_ }));
        impl->MethodAdd(sema::type_protocol::kModf,         [](IRGen& gen, ARGS& args) {
            return Modf(gen, args);
        }, sema::FnOverload(f32_,  { f32_ }));
        
        impl->MethodAdd(sema::type_protocol::kGt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOGT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f32_ }));
        impl->MethodAdd(sema::type_protocol::kLt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOLT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f32_ }));
        impl->MethodAdd(sema::type_protocol::kGe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOGE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f32_ }));
        impl->MethodAdd(sema::type_protocol::kLe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOLE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f32_ }));
        impl->MethodAdd(sema::type_protocol::kEq,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOEQ(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f32_ }));
        impl->MethodAdd(sema::type_protocol::kNeq,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpUNE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f32_ }));
    }

    // f64

    void TypeImplTable::Init_f64() {
        using ARGS          = const std::vector<Arg>&;

        auto* const none_   = sema::TypeTable::none_;
        auto* const bool_   = sema::TypeTable::bool_;
        auto* const byte_   = sema::TypeTable::byte_;
        auto* const i32_    = sema::TypeTable::i32_;
        auto* const i64_    = sema::TypeTable::i64_;
        auto* const f32_    = sema::TypeTable::f32_;
        auto* const f64_    = sema::TypeTable::f64_;

        auto  impl          = TypeImplTable::Set(TypeImpl(f64_));

        // make

        impl->ConstructorAdd(sema::type_protocol::kMake,    [f64_](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
            return llvm::Constant::getNullValue(gen.LlvmType(f64_));
        }, sema::FnOverload(f64_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,         [](IRGen& gen, ARGS& args) {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(f64_));
        impl->MethodAdd(sema::type_protocol::kRelease,      [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // @cast

        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPToUI(gen.ArgValGet(args[0]), gen.llvm_builder().getInt8Ty());
        }, sema::FnOverload(byte_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPTrunc(gen.ArgValGet(args[0]), gen.llvm_builder().getFloatTy());
        }, sema::FnOverload(f32_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPToSI(gen.ArgValGet(args[0]), gen.llvm_builder().getInt32Ty());
        }, sema::FnOverload(i32_, {}, std::nullopt, sema::FnModifier::CastLossy));
        impl->MethodAdd(sema::type_protocol::kCast,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFPToSI(gen.ArgValGet(args[0]), gen.llvm_builder().getInt64Ty());
        }, sema::FnOverload(i64_, {}, std::nullopt, sema::FnModifier::CastLossy));

        // Other

        impl->MethodAdd(sema::type_protocol::kPrint,        [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  str_fmt = builder.CreateGlobalString("%f", ".fmt.f64");
            builder.CreateCall(LibC_printf(gen), { str_fmt, gen.ArgValGet(args[0]) });
            return nullptr;
        }, sema::FnOverload(none_));

        impl->MethodAdd(sema::type_protocol::kPlus,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFAdd(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f64_,  { f64_ }));
        impl->MethodAdd(sema::type_protocol::kMinus,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFSub(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f64_,  { f64_ }));
        impl->MethodAdd(sema::type_protocol::kStar,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFMul(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f64_,  { f64_ }));
        impl->MethodAdd(sema::type_protocol::kSlash,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFDiv(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f64_,  { f64_ }));
        impl->MethodAdd(sema::type_protocol::kNeg,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFNeg(gen.ArgValGet(args[0]));
        }, sema::FnOverload(f64_));
        impl->MethodAdd(sema::type_protocol::kModt,         [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFRem(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(f64_,  { f64_ }));
        impl->MethodAdd(sema::type_protocol::kModf,         [](IRGen& gen, ARGS& args) {
            return Modf(gen, args);
        }, sema::FnOverload(f64_,  { f64_ }));
        
        impl->MethodAdd(sema::type_protocol::kGt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOGT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f64_ }));
        impl->MethodAdd(sema::type_protocol::kLt,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOLT(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f64_ }));
        impl->MethodAdd(sema::type_protocol::kGe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOGE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f64_ }));
        impl->MethodAdd(sema::type_protocol::kLe,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOLE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f64_ }));
        impl->MethodAdd(sema::type_protocol::kEq,           [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpOEQ(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f64_ }));
        impl->MethodAdd(sema::type_protocol::kNeq,          [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateFCmpUNE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { f64_ }));
    }
}
