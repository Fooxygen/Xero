
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <format>

#include "xcompiler/defs/type.hpp"
#include "xcompiler/ir/gen.hpp"
#include "xcompiler/builtin.hpp"

#include "common/log.hpp"

namespace xcompiler {

    // TypeImpl

    void         TypeImpl::MethodAdd(std::string_view name, NativeFnImpl::Impl impl, const sema::FnOverload& overload) {
        auto def_basic       = (sema::BasicType*)def_;
        auto method          = def_basic->method_table().Lookup(name);
        auto method_overload = method->OverloadLookup(overload);

        if (!methods_.try_emplace(method_overload, std::make_unique<NativeFnImpl>(impl)).second) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "redefinition implementation of method {} for type '{}', overload is {}",
                name, def_basic->name(), overload.ParamsPrint()
            ));
        }
    }
    
    void         TypeImpl::MethodAdd(std::string_view name, LangFnImpl::Impl impl, const sema::FnOverload& overload) {
        auto def_basic       = (sema::BasicType*)def_;
        auto method          = def_basic->method_table().Lookup(name);
        auto method_overload = method->OverloadLookup(overload);

        if (!methods_.try_emplace(method_overload, std::make_unique<LangFnImpl>(impl)).second) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "redefinition implementation of method {} for type '{}', overload is {}",
                name, def_basic->name(), overload.ParamsPrint()
            ));
        }
    }

    FnImpl*      TypeImpl::MethodLookup(const sema::FnOverload* overload, std::optional<Loc> loc) {
        auto method_impl = MethodLookupTry(overload);
        if (!method_impl) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "undefined implementation of method {} for type '{}', overload it attempts to obtain is {}",
                overload->name(), def_->name(), overload->ParamsPrint()
            ), loc);
        }
        return method_impl;
    }

    FnImpl*      TypeImpl::MethodLookupTry(const sema::FnOverload* overload) {
        auto method_impl = methods_.find(overload->template_overload());
        return method_impl == methods_.end() ? nullptr : method_impl->second.get();
    }

    llvm::Value* TypeImpl::MethodCall(
        IRGen& gen, std::string_view name, const std::vector<Arg>& args,
        std::optional<Loc> loc
    ) {
        auto method = sema::TypeTable::MethodLookup(args[0].type(), name, loc);

        // Args
        std::vector<sema::Type*> args_type = {};
        for (size_t i = 1; i < args.size(); i++) {      // elem[0] is caller
            args_type.emplace_back(args[i].type());
        }
        
        // Overload
        auto method_overload = method->OverloadLookup(args[0].type(), args_type, loc);
        auto method_impl     = MethodLookup(method_overload, loc);

        // Call
        if (auto native = dynamic_cast<NativeFnImpl*>(method_impl)) {
            return native->impl()(gen, args);
        }
        if (auto lang   = dynamic_cast<LangFnImpl*>(method_impl)) {
            std::vector<llvm::Value*> vals = {};
            for (auto& arg : args) {
                vals.emplace_back(arg.val());
            }
            return gen.llvm_builder().CreateCall(lang->impl(), vals);
        }

        throw LogErr(LogStage::Xcompiler, std::format(
            "undefined implementation of method '{}' for type '{}'",
            name, def_->name()
        ), loc);
    }

    void         TypeImpl::ConstructorAdd(std::string_view name, NativeFnImpl::Impl impl, const sema::FnOverload& overload) {
        auto* basic                = (sema::BasicType*)def_;
        auto* constructor          = basic->constructor_table().Lookup(name);
        auto* constructor_overload = constructor->OverloadLookup(overload);

        FnImplTable::Add(name, constructor_overload, std::make_unique<NativeFnImpl>(impl));
    }

    void         TypeImpl::ConstructorAdd(std::string_view name, LangFnImpl::Impl impl, const sema::FnOverload& overload) {
        auto* basic                = (sema::BasicType*)def_;
        auto* constructor          = basic->constructor_table().Lookup(name);
        auto* constructor_overload = constructor->OverloadLookup(overload);

        FnImplTable::Add(name, constructor_overload, std::make_unique<LangFnImpl>(impl));
    }


    // TypeImplTable

    void         TypeImplTable::Init() {
        Init_bool();
        Init_byte();
        Init_i32();
        Init_i64();
        Init_f32();
        Init_f64();
        Init_char();
        Init_string();
        Init_stringview();
        Init_array();
        Init_arrayview();
        Init_range();
        Init_mem();
        Init_memview();
    }

    TypeImpl*    TypeImplTable::Set(TypeImpl&& type_impl) {
        auto def  = type_impl.def();
        auto impl = table_.emplace(
            def, std::make_unique<TypeImpl>(std::move(type_impl))
        ).first->second.get();
        return impl;
    }
    
    TypeImpl*    TypeImplTable::Lookup(sema::Type* type, std::optional<Loc> loc) {
        auto it = table_.find(type->BasicTypeGet());
        if (it == table_.end()) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "undefined implementation of type '{}'", type->name()
            ), loc);
        }
        return it->second.get();
    }

    llvm::Value* TypeImplTable::Cast(
        IRGen& gen, llvm::Value* val,
        sema::Type* from, sema::Type* to,
        std::optional<Loc> loc
    ) {
        if (from == to) return val;

        // Fail to cast parameterizable Basic Type to Parametric Type
        // Return val
        // e.g. array -> array[=i32=]
        if (from->kind() == sema::Type::Kind::Basic &&
            to->kind()   == sema::Type::Kind::Parametric &&
            to->BasicTypeGet() == from)
        {
            return val;
        }

        auto  from_basic = (sema::BasicType*)from->BasicTypeGet();
        const sema::FnOverload* method_overload = nullptr;

        if (from->kind() == sema::Type::Kind::Parametric) {
            auto* from_parametric = static_cast<sema::ParametricType*>(from);
            for (auto* casts : { &from_basic->casts(), &from_basic->casts_lossy() }) {
                for (auto& [cast_type, overload] : *casts) {
                    auto resolved = sema::TypeTable::BindingTypeReplace(cast_type, from_basic, from_parametric->params_type());
                    if (resolved == to) {
                        method_overload = overload;
                        break;
                    }
                }
                if (method_overload) break;
            }
        }
        else {
            auto* casts = &from_basic->casts();
            auto  it    = casts->find(to);

            if (it == casts->end()) {
                casts = &from_basic->casts_lossy();
                it    = casts->find(to);
            }

            if (it != casts->end()) method_overload = it->second;
        }

        if (!method_overload) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "type '{}' is not castable to '{}'",
                from->name(), to->name()
            ), loc);
        }

        auto from_impl   = TypeImplTable::Lookup(from_basic, loc);
        auto method_impl = from_impl->MethodLookup(method_overload, loc);
        auto caller      = gen.ArgRefMake(val, from);

        if (auto native = dynamic_cast<NativeFnImpl*>(method_impl)) {
            return native->impl()(gen, { caller });
        }
        if (auto lang   = dynamic_cast<LangFnImpl*>(method_impl)) {
            return gen.llvm_builder().CreateCall(lang->impl(), { caller.val() });
        }

        std::unreachable();
    }
}
