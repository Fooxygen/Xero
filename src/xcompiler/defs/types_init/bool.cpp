
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/defs/const.hpp"
#include "sema/defs/type.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/builtin.hpp"
#include "xcompiler/ir/gen.hpp"

namespace xcompiler {

    void TypeImplTable::Init_bool() {
        using ARGS          = const std::vector<Arg>&;

        auto* const none_   = sema::TypeTable::none_;
        auto* const bool_   = sema::TypeTable::bool_;

        auto impl           = TypeImplTable::Set(TypeImpl(bool_));

        // @make

        impl->ConstructorAdd(sema::type_protocol::Make, [bool_](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
            return llvm::Constant::getNullValue(gen.LlvmType(bool_));
        }, sema::FnOverload(bool_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::Copy,      [](IRGen& gen, ARGS& args) {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(bool_));
        impl->MethodAdd(sema::type_protocol::Release,   [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // Other

        impl->MethodAdd(sema::type_protocol::Print,     [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder    = gen.llvm_builder();
            auto  str_fmt    = builder.CreateGlobalString("%s",    ".fmt.str");
            auto  str_true   = builder.CreateGlobalString("true",  ".true");
            auto  str_false  = builder.CreateGlobalString("false", ".false");
            auto  str_output = builder.CreateSelect(gen.ArgValGet(args[0]), str_true, str_false);
            builder.CreateCall(LibC_printf(gen), { str_fmt, str_output });
            return nullptr;
        }, sema::FnOverload(none_));
        
        impl->MethodAdd(sema::type_protocol::Eq,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpEQ(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { bool_ }));
        impl->MethodAdd(sema::type_protocol::Neq,       [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateICmpNE(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { bool_ }));
        impl->MethodAdd(sema::type_protocol::And,       [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateAnd(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { bool_ }));
        impl->MethodAdd(sema::type_protocol::Or,        [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateOr(gen.ArgValGet(args[0]), gen.ArgValGet(args[1]));
        }, sema::FnOverload(bool_, { bool_ }));
        impl->MethodAdd(sema::type_protocol::Not,       [](IRGen& gen, ARGS& args) {
            return gen.llvm_builder().CreateNot(gen.ArgValGet(args[0]));
        }, sema::FnOverload(bool_));
    }
}
