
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
        struct MemInfo {
            llvm::Type*  llvm_type_ = nullptr;
            llvm::Value* data_      = nullptr;
            llvm::Value* len_       = nullptr;
        };

        MemInfo MemLoad(IRGen& gen, const Arg& arg) {
            auto  val  = gen.ArgValGet(arg);
            auto  data = gen.llvm_builder().CreateExtractValue(val, 0);
            auto  len  = gen.llvm_builder().CreateExtractValue(val, 1);
            return { val->getType(), data, len };
        }

        MemInfo MemSlice(
            IRGen& gen, llvm::Type* llvm_type,
            llvm::Value* data, llvm::Value* l, llvm::Value* r
        ) {
            auto& builder = gen.llvm_builder();
            auto  ptr     = builder.CreateInBoundsGEP(builder.getInt8Ty(), data, { l });
            auto  len     = builder.CreateSub(r, l);
            return { llvm_type, ptr, len };
        }
    }

    // mem

    void TypeImplTable::Init_mem() {
        using ARGS              = const std::vector<Arg>&;

        auto* const none_       = sema::TypeTable::none_;
        auto* const i64_        = sema::TypeTable::i64_;
        auto* const mem_        = sema::TypeTable::mem_;
        auto* const memview_    = sema::TypeTable::memview_;

        auto  impl              = TypeImplTable::Set(TypeImpl(mem_));

        // @make

        impl->ConstructorAdd(sema::type_protocol::kMake,    [mem_](IRGen& gen, const std::vector<Arg>&) -> llvm::Value* {
            auto& builder   = gen.llvm_builder();
            auto  null_data = llvm::ConstantPointerNull::get(
                llvm::PointerType::get(gen.llvm_context(), 0)
            );
            return gen.StructTypeValCreate(
                gen.LlvmType(mem_), { null_data, builder.getInt64(0) }
            );
        }, sema::FnOverload(mem_));

        impl->ConstructorAdd(sema::type_protocol::kMake,    [mem_](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  size    = gen.ArgValGet(args[0]);
            auto  data    = builder.CreateCall(LibC_malloc(gen), { size });
            return gen.StructTypeValCreate(
                gen.LlvmType(mem_), { data, size }
            );
        }, sema::FnOverload(mem_, { i64_ }));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,         [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  mem     = MemLoad(gen, args[0]);
            auto  data    = builder.CreateCall(LibC_malloc(gen), { mem.len_ });
            builder.CreateCall(LibC_memmove(gen), { data, mem.data_, mem.len_ });
            return gen.StructTypeValCreate(mem.llvm_type_, { data, mem.len_ });
        }, sema::FnOverload(mem_));
        impl->MethodAdd(sema::type_protocol::kRelease,      [](IRGen& gen, ARGS& args) -> llvm::Value* {
            gen.llvm_builder().CreateCall(LibC_free(gen), { MemLoad(gen, args[0]).data_ });
            return nullptr;
        }, sema::FnOverload(none_));

        // Other

        impl->MethodAdd(sema::type_protocol::kPick,         [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  mem     = MemLoad(gen, args[0]);
            return builder.CreateInBoundsGEP(
                builder.getInt8Ty(), mem.data_, { gen.ArgValGet(args[1]) }
            );
        }, sema::FnOverload(sema::TypeTable::ReferenceTypeGet(sema::TypeTable::byte_), { i64_ }));
        impl->MethodAdd("alloc",                            [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  size    = gen.ArgValGet(args[1]);
            auto  data    = builder.CreateCall(LibC_malloc(gen), { size });

            builder.CreateCall(LibC_free(gen), { MemLoad(gen, args[0]).data_ });
            builder.CreateStore(
                gen.StructTypeValCreate(
                    gen.LlvmType(sema::TypeTable::mem_), { data, size }
                ),
                args[0].val()
            );
            return nullptr;
        }, sema::FnOverload(none_, { i64_ }));
        impl->MethodAdd("capacity",                         [](IRGen& gen, ARGS& args) -> llvm::Value* {
            return MemLoad(gen, args[0]).len_;
        }, sema::FnOverload(i64_));
        impl->MethodAdd("slice",                            [memview_](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto mem   = MemLoad(gen, args[0]);
            auto slice = MemSlice(
                gen, gen.LlvmType(memview_), mem.data_,
                gen.ArgValGet(args[1]), gen.ArgValGet(args[2])
            );
            return gen.StructTypeValCreate(
                gen.LlvmType(memview_), { slice.data_, slice.len_ }
            );
        }, sema::FnOverload(memview_, { i64_, i64_ }));
        impl->MethodAdd("view",                             [memview_](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto mem = MemLoad(gen, args[0]);
            return gen.StructTypeValCreate(
                gen.LlvmType(memview_), { mem.data_, mem.len_ }
            );
        }, sema::FnOverload(memview_));
    }

    // memview

    void TypeImplTable::Init_memview() {
        using ARGS              = const std::vector<Arg>&;

        auto* const none_       = sema::TypeTable::none_;
        auto* const i64_        = sema::TypeTable::i64_;
        auto* const memview_    = sema::TypeTable::memview_;

        auto  impl              = TypeImplTable::Set(TypeImpl(memview_));

        // @copy and @release

        impl->MethodAdd(sema::type_protocol::kCopy,     [](IRGen& gen, ARGS& args) -> llvm::Value* {
            return gen.ArgValGet(args[0]);
        }, sema::FnOverload(memview_));
        impl->MethodAdd(sema::type_protocol::kRelease,  [](IRGen&, ARGS&) -> llvm::Value* {
            return nullptr;
        }, sema::FnOverload(none_));

        // Other

        impl->MethodAdd(sema::type_protocol::kPick,     [](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto& builder = gen.llvm_builder();
            auto  view    = MemLoad(gen, args[0]);
            return builder.CreateInBoundsGEP(
                builder.getInt8Ty(), view.data_, { gen.ArgValGet(args[1]) }
            );
        }, sema::FnOverload(sema::TypeTable::ReferenceTypeGet(sema::TypeTable::byte_), { i64_ }));
        impl->MethodAdd("len",                          [](IRGen& gen, ARGS& args) -> llvm::Value* {
            return MemLoad(gen, args[0]).len_;
        }, sema::FnOverload(i64_));
        impl->MethodAdd("slice",                        [memview_](IRGen& gen, ARGS& args) -> llvm::Value* {
            auto view  = MemLoad(gen, args[0]);
            auto slice = MemSlice(
                gen, gen.LlvmType(memview_), view.data_,
                gen.ArgValGet(args[1]), gen.ArgValGet(args[2])
            );
            return gen.StructTypeValCreate(
                gen.LlvmType(memview_), { slice.data_, slice.len_ }
            );
        }, sema::FnOverload(memview_, { i64_, i64_ }));
    }
}
