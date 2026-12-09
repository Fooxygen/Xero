
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <optional>

#include "sema/defs/const.hpp"
#include "llvm/IR/Function.h"
#include "llvm/IR/Intrinsics.h"

#include "sema/defs/fn.hpp"
#include "sema/defs/type.hpp"
#include "xcompiler/builtin.hpp"
#include "xcompiler/defs/type.hpp"
#include "xcompiler/ir/gen.hpp"

namespace xcompiler {
    
    // LibC

    llvm::Function* LibCLookup(IRGen& gen, const std::string& name, llvm::FunctionType* fn_type) {
        auto module = gen.llvm_module();
        if (auto fn = module->getFunction(name)) return fn;

        return llvm::Function::Create(fn_type, llvm::Function::ExternalLinkage, name, module);
    }
    
    llvm::Function* LibC_printf(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
        return LibCLookup(gen, "printf", llvm::FunctionType::get(
            llvm::Type::getInt32Ty(*context),
            { llvm::PointerType::getUnqual(*context) },
            true    // variable parameters
        ));
    }

    llvm::Function* LibC_malloc(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
        return LibCLookup(gen, "malloc", llvm::FunctionType::get(
            llvm::PointerType::getUnqual(*context),
            { llvm::Type::getInt64Ty(*context) },
            false
        ));
    }

    llvm::Function* LibC_realloc(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
        return LibCLookup(gen, "realloc", llvm::FunctionType::get(
            llvm::PointerType::getUnqual(*context),
            {
                llvm::PointerType::getUnqual(*context),     // ptr
                llvm::Type::getInt64Ty(*context)            // size
            },
            false
        ));
    }

    llvm::Function* LibC_free(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
        return LibCLookup(gen, "free", llvm::FunctionType::get(
            llvm::Type::getVoidTy(*context),
            { llvm::PointerType::getUnqual(*context) },
            false
        ));
    }

    llvm::Function* LibC_memmove(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
        return LibCLookup(gen, "memmove", llvm::FunctionType::get(
            llvm::PointerType::getUnqual(*context),
            { llvm::PointerType::getUnqual(*context),   // dst
            llvm::PointerType::getUnqual(*context),     // src
            llvm::Type::getInt64Ty(*context) },         // cnt
            false
        ));
    }

    llvm::Function* LibC_read(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
#ifdef _WIN32
        auto name = "_read";
#else
        auto name = "read";
#endif
        return LibCLookup(gen, name, llvm::FunctionType::get(
            llvm::Type::getInt32Ty(*context),
            {
                llvm::Type::getInt32Ty(*context),           // fd
                llvm::PointerType::getUnqual(*context),     // dst
                llvm::Type::getInt64Ty(*context)            // size
            },
            false
        ));
    }

    llvm::Function* LibC_write(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
#ifdef _WIN32
        auto name = "_write";
#else
        auto name = "write";
#endif
        return LibCLookup(gen, name, llvm::FunctionType::get(
            llvm::Type::getInt32Ty(*context),
            {
                llvm::Type::getInt32Ty(*context),           // fd
                llvm::PointerType::getUnqual(*context),     // src
                llvm::Type::getInt64Ty(*context)            // size
            },
            false
        ));
    }

    llvm::Function* LibC_exit(IRGen& gen) {
        auto context = &gen.llvm_module()->getContext();
        return LibCLookup(gen, "exit", llvm::FunctionType::get(
            llvm::Type::getVoidTy(*context),
            { llvm::Type::getInt32Ty(*context) },
            false
        ));
    }

    // Built-in Function

    void BuiltinFnRegister(sema::FnScope& fn_scope) {
        auto* const none_ = sema::TypeTable::none_;

        auto Register = [&](sema::FnOverload overload, NativeFnImpl::Impl impl) {
            auto lookup = fn_scope.Lookup(overload.name())->OverloadLookup(overload);
            FnImplTable::Add(overload.name(), lookup, std::make_unique<NativeFnImpl>(impl));
        };

        // Print
        {
            auto Impl_print_one = [](IRGen& gen, const Arg& arg) {
                auto caller          = gen.ArgRefMake(arg.val(), arg.type());  // x -> &x, &x -> &x
                auto type            = arg.type();
                auto method          = ((sema::BasicType*)type->BasicTypeGet())->method_table().Lookup(sema::type_protocol::Print);
                auto method_overload = method->OverloadLookup(caller.type(), {});
                auto method_impl     = TypeImplTable::Lookup(type)->MethodLookup(method_overload);

                if (auto native = dynamic_cast<NativeFnImpl*>(method_impl)) {
                    native->impl()(gen, { caller });
                }
                else if (auto lang = dynamic_cast<LangFnImpl*>(method_impl)) {
                    gen.llvm_builder().CreateCall(lang->impl(), { caller.val() });
                }
                else {
                    throw LogErr(LogStage::Xcompiler, std::format(
                        "undefined implementation of method '@print' for type '{}'",
                        type->name()
                    ));
                }
            };
            auto Impl_print     = [Impl_print_one](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                auto& builder = gen.llvm_builder();
                for (size_t i = 0; i < args.size(); i++) {
                    if (i != 0) builder.CreateCall(LibC_printf(gen), {
                        builder.CreateGlobalString(" ", ".delim")
                    });
                    Impl_print_one(gen, args[i]);
                }

                return nullptr;
            };
            auto Impl_println   = [Impl_print](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                auto& builder = gen.llvm_builder();
                Impl_print(gen, args);

                // Line Break
                builder.CreateCall(LibC_printf(gen), {
                    builder.CreateGlobalString("\n", ".nl")
                });

                return nullptr;
            };

            Register(sema::FnOverload(none_, {}, nullptr, {}, "print"),   Impl_print);
            Register(sema::FnOverload(none_, {}, nullptr, {}, "println"), Impl_println);
        }

        // IO
        {
            auto* const i32_     = sema::TypeTable::i32_;
            auto* const i64_     = sema::TypeTable::i64_;
            auto* const memview_ = sema::TypeTable::memview_;

            auto Impl_read  = [](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                auto& builder = gen.llvm_builder();
                auto  view    = gen.ArgValGet(args[1]);
                auto  data    = builder.CreateExtractValue(view, 0);
                auto  len     = builder.CreateExtractValue(view, 1);
                auto  n       = builder.CreateCall(LibC_read(gen), {
                    gen.ArgValGet(args[0]), data, len
                });
                return builder.CreateSExt(n, builder.getInt64Ty());
            };
            auto Impl_write = [](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                auto& builder = gen.llvm_builder();
                auto  view    = gen.ArgValGet(args[1]);
                auto  data    = builder.CreateExtractValue(view, 0);
                auto  len     = builder.CreateExtractValue(view, 1);
                auto  n       = builder.CreateCall(LibC_write(gen), {
                    gen.ArgValGet(args[0]), data, len
                });
                return builder.CreateSExt(n, builder.getInt64Ty());
            };
            auto Impl_exit  = [](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                gen.llvm_builder().CreateCall(LibC_exit(gen), {
                    gen.ArgValGet(args[0])
                });
                return nullptr;
            };

            Register(sema::FnOverload(i64_,  { i32_, memview_ }, std::nullopt, {}, "__read"),  Impl_read);
            Register(sema::FnOverload(i64_,  { i32_, memview_ }, std::nullopt, {}, "__write"), Impl_write);
            Register(sema::FnOverload(none_, { i32_ },           std::nullopt, {}, "__exit"),  Impl_exit);
        }

        // Math
        {
            auto* const f32_ = sema::TypeTable::f32_;
            auto* const f64_ = sema::TypeTable::f64_;

            auto Impl_intrinsic_unary = [](llvm::Intrinsic::ID intrinsic) -> NativeFnImpl::Impl {
                return [intrinsic](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                    auto type = gen.LlvmType(args[0].type());
                    auto fn   = llvm::Intrinsic::getOrInsertDeclaration(
                        gen.llvm_module(), intrinsic, { type }
                    );
                    return gen.llvm_builder().CreateCall(fn, {
                        gen.ArgValGet(args[0])
                    });
                };
            };

            auto Impl_libm_unary = [](const std::string& name) -> NativeFnImpl::Impl {
                return [name](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                    auto type   = gen.LlvmType(args[0].type());
                    auto fntype = llvm::FunctionType::get(type, { type }, false);
                    auto fn     = LibCLookup(gen, name, fntype);
                    return gen.llvm_builder().CreateCall(fn, {
                        gen.ArgValGet(args[0])
                    });
                };
            };

            auto Impl_libm_binary = [](const std::string& name) -> NativeFnImpl::Impl {
                return [name](IRGen& gen, const std::vector<Arg>& args) -> llvm::Value* {
                    auto type   = gen.LlvmType(args[0].type());
                    auto fntype = llvm::FunctionType::get(type, { type, type }, false);
                    auto fn     = LibCLookup(gen, name, fntype);
                    return gen.llvm_builder().CreateCall(fn, {
                        gen.ArgValGet(args[0]),
                        gen.ArgValGet(args[1])
                    });
                };
            };

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__abs"),     Impl_intrinsic_unary(llvm::Intrinsic::fabs));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__abs"),     Impl_intrinsic_unary(llvm::Intrinsic::fabs));

            Register(sema::FnOverload(f32_, { f32_, f32_ }, std::nullopt, {}, "__min"),     Impl_libm_binary("fminf"));
            Register(sema::FnOverload(f64_, { f64_, f64_ }, std::nullopt, {}, "__min"),     Impl_libm_binary("fmin"));

            Register(sema::FnOverload(f32_, { f32_, f32_ }, std::nullopt, {}, "__max"),     Impl_libm_binary("fmaxf"));
            Register(sema::FnOverload(f64_, { f64_, f64_ }, std::nullopt, {}, "__max"),     Impl_libm_binary("fmax"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__trunc"),   Impl_intrinsic_unary(llvm::Intrinsic::trunc));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__trunc"),   Impl_intrinsic_unary(llvm::Intrinsic::trunc));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__floor"),   Impl_intrinsic_unary(llvm::Intrinsic::floor));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__floor"),   Impl_intrinsic_unary(llvm::Intrinsic::floor));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__ceil"),    Impl_intrinsic_unary(llvm::Intrinsic::ceil));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__ceil"),    Impl_intrinsic_unary(llvm::Intrinsic::ceil));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__round"),   Impl_intrinsic_unary(llvm::Intrinsic::round));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__round"),   Impl_intrinsic_unary(llvm::Intrinsic::round));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__sqrt"),    Impl_intrinsic_unary(llvm::Intrinsic::sqrt));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__sqrt"),    Impl_intrinsic_unary(llvm::Intrinsic::sqrt));

            Register(sema::FnOverload(f32_, { f32_, f32_ }, std::nullopt, {}, "__pow"),     Impl_libm_binary("powf"));
            Register(sema::FnOverload(f64_, { f64_, f64_ }, std::nullopt, {}, "__pow"),     Impl_libm_binary("pow"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__exp"),     Impl_libm_unary("expf"));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__exp"),     Impl_libm_unary("exp"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__ln"),      Impl_libm_unary("logf"));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__ln"),      Impl_libm_unary("log"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__log2"),    Impl_libm_unary("log2f"));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__log2"),    Impl_libm_unary("log2"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__log10"),   Impl_libm_unary("log10f"));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__log10"),   Impl_libm_unary("log10"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__sin"),     Impl_libm_unary("sinf"));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__sin"),     Impl_libm_unary("sin"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__cos"),     Impl_libm_unary("cosf"));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__cos"),     Impl_libm_unary("cos"));

            Register(sema::FnOverload(f32_, { f32_ },       std::nullopt, {}, "__tan"),     Impl_libm_unary("tanf"));
            Register(sema::FnOverload(f64_, { f64_ },       std::nullopt, {}, "__tan"),     Impl_libm_unary("tan"));
        }
    }
}
