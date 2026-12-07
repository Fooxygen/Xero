
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <memory>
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

        // FnOverload: Registered in Sema Stage, Linked to the unique implementation
        std::unordered_map<const sema::FnOverload*, std::unique_ptr<FnImpl>> methods_;

    public:
        TypeImpl(sema::Type* def)
        :   def_(def), name_(def->name()) {}

        sema::Type*        def()  const { return def_; }
        const std::string& name() const { return name_; }

    public:
        void    MethodAdd(const std::string& name, NativeFnImpl::Impl impl, const sema::FnOverload& overload);
        void    MethodAdd(const std::string& name, LangFnImpl::Impl   impl, const sema::FnOverload& overload);
        
        FnImpl* MethodLookup(const sema::FnOverload* overload, std::optional<Loc> loc = std::nullopt);
        FnImpl* MethodLookupTry(const sema::FnOverload* overload);
    
        llvm::Value* MethodCall(
            IRGen& gen, const std::string& name, const std::vector<Arg>& args,
            std::optional<Loc> loc = std::nullopt
        );

        void    ConstructorAdd(const std::string& name, NativeFnImpl::Impl impl, const sema::FnOverload& overload);
        void    ConstructorAdd(const std::string& name, LangFnImpl::Impl   impl, const sema::FnOverload& overload);
    };

    class TypeImplTable {
    private:
        static inline std::unordered_map<sema::Type*, std::unique_ptr<TypeImpl>> table_;

    private:
        // Init

        static void Init_bool();
        static void Init_i32();
        static void Init_i64();
        static void Init_f32();
        static void Init_f64();
        static void Init_char();
        static void Init_string();
        static void Init_array();
        static void Init_arrayview();
        static void Init_stringview();
        static void Init_range();

    public:
        // Init

        static void Init_struct(sema::StructType* type);
        static void Init_enum(sema::EnumType* type);
        static void Init();

        // Other

        static TypeImpl*    Set(TypeImpl&& type_impl) {
            auto def  = type_impl.def();
            auto impl = table_.emplace(
                def, std::make_unique<TypeImpl>(std::move(type_impl))
            ).first->second.get();
            return impl;
        }
        static TypeImpl*    Lookup(sema::Type* type, std::optional<Loc> loc = std::nullopt) {
            auto it = table_.find(type->BasicTypeGet());
            if (it == table_.end()) {
                throw LogErr(LogStage::Xcompiler, std::format(
                    "undefined implementation of type '{}'", type->name()
                ), loc);
            }
            return it->second.get();
        }
    
        static llvm::Value* Cast(
            IRGen& gen, llvm::Value* val,
            sema::Type* from, sema::Type* to,
            std::optional<Loc> loc = std::nullopt
        );
    };
}
