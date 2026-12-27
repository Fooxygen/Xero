
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/defs/const.hpp"
#include "sema/defs/type.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/builtin.hpp"
#include "xcompiler/ir/gen.hpp"

namespace xcompiler {

    void TypeImplTable::Init_range() {
        using ARGS          = const std::vector<Arg>&;

        auto* const none_   = sema::TypeTable::none_;
        auto* const range_  = sema::TypeTable::range_;

        auto  impl          = TypeImplTable::Set(TypeImpl(range_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,     [](IRGen& gen, ARGS& args) {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(range_));
        impl->MethodAdd(sema::type_protocol::kRelease,  [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // Other

        impl->MethodAdd(sema::type_protocol::kPrint,    [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();

            auto  range_val      = gen.ArgValGet(args[0]);
            auto  range_type     = (sema::ParametricType*)args[0].ReferenceUnwrap();
            auto  iter_type      = range_type->params_type()[0];
            auto  iter_type_impl = TypeImplTable::Lookup(iter_type);
            auto  left_val       = builder.CreateExtractValue(range_val, 0);
            auto  right_val      = builder.CreateExtractValue(range_val, 1);
            auto  step_val       = builder.CreateExtractValue(range_val, 2);
            auto  is_closed_val  = builder.CreateExtractValue(range_val, 3);

            builder.CreateCall(LibC_printf(gen), { builder.CreateGlobalString("[", ".range.lb") });
            iter_type_impl->MethodCall(gen, sema::type_protocol::kPrint, { gen.ArgRefMake(left_val, iter_type) });
            builder.CreateCall(LibC_printf(gen), { builder.CreateGlobalString(" : ", ".range.sep") });
            iter_type_impl->MethodCall(gen, sema::type_protocol::kPrint, { gen.ArgRefMake(step_val, iter_type) });
            builder.CreateCall(LibC_printf(gen), { builder.CreateGlobalString(" : ", ".range.sep") });
            iter_type_impl->MethodCall(gen, sema::type_protocol::kPrint, { gen.ArgRefMake(right_val, iter_type) });
            
            // Right Boundary
            auto rb = builder.CreateGlobalString("]", ".rb");   // RBrace
            auto rp = builder.CreateGlobalString(")", ".rp");   // RParen
            builder.CreateCall(LibC_printf(gen), {
                builder.CreateGlobalString("%s", ".fmt.str"),
                builder.CreateSelect(is_closed_val, rb, rp)
            });

            return nullptr;
        }, sema::FnOverload(none_));
    }
}
