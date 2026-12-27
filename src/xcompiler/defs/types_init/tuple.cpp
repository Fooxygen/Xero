
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "llvm/IR/Constants.h"

#include "sema/defs/const.hpp"
#include "sema/defs/type.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/builtin.hpp"
#include "xcompiler/ir/gen.hpp"

namespace xcompiler {

    void TypeImplTable::Init_tuple(sema::TupleType* type) {
        using ARGS        = const std::vector<Arg>&;

        auto* const none_ = sema::TypeTable::none_;

        auto  impl        = TypeImplTable::Set(TypeImpl(type));

        // @copy and @release
        impl->MethodAdd(sema::type_protocol::kCopy,     [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder   = gen.llvm_builder();
            auto* type      = (sema::TupleType*)args[0].type()->ReferenceUnwrap();
            auto  llvm_type = gen.TupleTypeGet(type);
            auto  addr      = gen.ArgAddrGet(args[0]);
            auto  value     = (llvm::Value*)llvm::PoisonValue::get(llvm_type);

            auto& elems = type->elems();
            for (size_t i = 0; i < elems.size(); i++) {
                auto* elem_type = elems[i];
                auto  elem_addr = builder.CreateStructGEP(llvm_type, addr, i);

                // Reference Type
                if (elem_type->kind() == sema::Type::Kind::Reference) {
                    value = builder.CreateInsertValue(
                        value,
                        builder.CreateLoad(gen.LlvmType(elem_type), elem_addr),
                        i
                    );
                }

                // Non-Reference Type
                else {
                    auto elem_val = TypeImplTable::Lookup(elem_type)->MethodCall(gen, sema::type_protocol::kCopy, {
                        Arg(elem_addr, sema::TypeTable::ReferenceTypeGet(elem_type))
                    });
                    value = builder.CreateInsertValue(value, elem_val, i);
                }
            }

            return value;
        }, sema::FnOverload(type));
        impl->MethodAdd(sema::type_protocol::kRelease,  [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder   = gen.llvm_builder();
            auto* type      = (sema::TupleType*)args[0].type()->ReferenceUnwrap();
            auto  llvm_type = gen.TupleTypeGet(type);
            auto  addr      = gen.ArgAddrGet(args[0]);

            auto& elems = type->elems();
            for (int64_t i = (int64_t)elems.size() - 1; i >= 0; i--) {
                auto* elem_type = elems[(size_t)i];

                // Reference Type
                if (elem_type->kind() == sema::Type::Kind::Reference) continue;

                // Non-Reference Type
                else {
                    auto elem_addr = builder.CreateStructGEP(llvm_type, addr, (uint32_t)i);
                    TypeImplTable::Lookup(elem_type)->MethodCall(gen, sema::type_protocol::kRelease, {
                        Arg(elem_addr, sema::TypeTable::ReferenceTypeGet(elem_type))
                    });
                }
            }

            return nullptr;
        }, sema::FnOverload(none_));

        // @print
        impl->MethodAdd(sema::type_protocol::kPrint,    [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder   = gen.llvm_builder();
            auto* type      = (sema::TupleType*)args[0].type()->ReferenceUnwrap();
            auto  llvm_type = gen.TupleTypeGet(type);
            auto  addr      = gen.ArgAddrGet(args[0]);

            builder.CreateCall(LibC_printf(gen), {
                builder.CreateGlobalString(".{ ", ".tuple.lp")
            });

            auto& elems = type->elems();
            for (size_t i = 0; i < elems.size(); i++) {
                if (i > 0) {
                    builder.CreateCall(LibC_printf(gen), {
                        builder.CreateGlobalString(", ", ".tuple.sep")
                    });
                }

                auto* elem_type = elems[i];
                auto  elem_addr = builder.CreateStructGEP(llvm_type, addr, i);

                // Reference Type
                if (elem_type->kind() == sema::Type::Kind::Reference) {
                    auto* unreferred_type = elem_type->ReferenceUnwrap();
                    auto  elem_val        = builder.CreateLoad(gen.LlvmType(elem_type), elem_addr);
                    TypeImplTable::Lookup(unreferred_type)->MethodCall(gen, sema::type_protocol::kPrint, {
                        Arg(elem_val, sema::TypeTable::ReferenceTypeGet(unreferred_type))
                    });
                }

                // Non-Reference Type
                else {
                    TypeImplTable::Lookup(elem_type)->MethodCall(gen, sema::type_protocol::kPrint, {
                        Arg(elem_addr, sema::TypeTable::ReferenceTypeGet(elem_type))
                    });
                }
            }

            builder.CreateCall(LibC_printf(gen), {
                builder.CreateGlobalString(" }", ".tuple.rp")
            });

            return nullptr;
        }, sema::FnOverload(none_));
    }
}
