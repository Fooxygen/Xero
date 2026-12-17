
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <memory>
#include <string_view>
#include <vector>
#include <unordered_map>

#include "llvm/IR/Value.h"

#include "sema/defs/fn.hpp"
#include "sema/defs/type.hpp"
#include "xcompiler/defs/fn.hpp"

namespace xcompiler {
    class IRGen;

    class TypeImpl {
    private:
        sema::Type* def_  = nullptr;
        std::string name_ = "";

        std::unordered_map<const sema::FnOverload*, std::unique_ptr<FnImpl>> methods_;

    public:
        TypeImpl(sema::Type* def)
        :   def_(def), name_(def->name()) {}

        sema::Type*        def()  const { return def_; }
        const std::string& name() const { return name_; }

    public:
        void            MethodAdd(std::string_view name, NativeFnImpl::Impl impl, const sema::FnOverload& overload);
        void            MethodAdd(std::string_view name, LangFnImpl::Impl   impl, const sema::FnOverload& overload);
        
        FnImpl*         MethodLookup(const sema::FnOverload* overload, std::optional<Loc> loc = std::nullopt);
        FnImpl*         MethodLookupTry(const sema::FnOverload* overload);
    
        llvm::Value*    MethodCall(
            IRGen& gen, std::string_view name, const std::vector<Arg>& args,
            std::optional<Loc> loc = std::nullopt
        );

        void            ConstructorAdd(std::string_view name, NativeFnImpl::Impl impl, const sema::FnOverload& overload);
        void            ConstructorAdd(std::string_view name, LangFnImpl::Impl   impl, const sema::FnOverload& overload);
    };

    class TypeImplTable {
    private:
        static inline std::unordered_map<sema::Type*, std::unique_ptr<TypeImpl>> table_;

    public:
        static void Init_bool();
        static void Init_byte();
        static void Init_i32();
        static void Init_i64();
        static void Init_f32();
        static void Init_f64();
        static void Init_char();
        static void Init_string();
        static void Init_stringview();
        static void Init_array();
        static void Init_arrayview();
        static void Init_range();
        static void Init_mem();
        static void Init_memview();
        static void Init_struct(sema::StructType* type);
        static void Init_enum(sema::EnumType* type);
        static void Init_tuple(sema::TupleType* type);
        static void Init();

        static TypeImpl*    Set(TypeImpl&& type_impl);
        static TypeImpl*    Lookup(sema::Type* type, std::optional<Loc> loc = std::nullopt);
    
        static llvm::Value* Cast(
            IRGen& gen, llvm::Value* val,
            sema::Type* from, sema::Type* to,
            std::optional<Loc> loc = std::nullopt
        );
    };
}
