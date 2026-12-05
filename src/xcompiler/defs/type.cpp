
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

    void         TypeImpl::MethodAdd(const std::string& name, NativeFnImpl::Impl impl, const sema::FnSign& sign) {
        auto def_basic   = (sema::BasicType*)def_;
        auto method      = def_basic->method_table().Lookup(name);
        auto method_sign = method->SignLookup(sign);

        auto it = methods_.find(method_sign);
        if (it != methods_.end()) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "redefinition implementation of method {} for type '{}', signature is {}",
                name, def_basic->name(), sign.ParamsPrint()
            ));
        }
        methods_[method_sign] = std::make_unique<NativeFnImpl>(impl);
    }
    
    void         TypeImpl::MethodAdd(const std::string& name, LangFnImpl::Impl impl, const sema::FnSign& sign) {
        auto def_basic   = (sema::BasicType*)def_;
        auto method      = def_basic->method_table().Lookup(name);
        auto method_sign = method->SignLookup(sign);

        auto it = methods_.find(method_sign);
        if (it != methods_.end()) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "redefinition implementation of method {} for type '{}', signature is {}",
                name, def_basic->name(), sign.ParamsPrint()
            ));
        }
        methods_[method_sign] = std::make_unique<LangFnImpl>(impl);
    }

    FnImpl*      TypeImpl::MethodLookup(const sema::FnSign* sign, std::optional<Loc> loc) {
        auto fnimpl = MethodLookupTry(sign);
        if (!fnimpl) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "undefined implementation of method {} for type '{}', signature it attempts to obtain is {}",
                sign->name(), def_->name(), sign->ParamsPrint()
            ), loc);
        }
        return fnimpl;
    }

    FnImpl*      TypeImpl::MethodLookupTry(const sema::FnSign* sign) {
        auto it = methods_.find(sign->template_sign());
        return it == methods_.end() ? nullptr : it->second.get();
    }

    llvm::Value* TypeImpl::MethodCall(
        IRGen& gen, const std::string& name, const std::vector<Arg>& args,
        std::optional<Loc> loc
    ) {
        auto  method = sema::TypeTable::MethodLookup(args[0].type(), name, loc);

        std::vector<sema::Type*> args_type = {};
        for (size_t i = 1; i < args.size(); i++) {      // elem[0] is caller
            args_type.emplace_back(args[i].type());
        }
        
        auto  method_sign = method->SignLookup(args[0].type(), args_type, loc);
        auto  method_impl = MethodLookup(method_sign, loc);

        if (auto native = dynamic_cast<NativeFnImpl*>(method_impl)) {
            return native->impl()(gen, args);
        }
        if (auto lang = dynamic_cast<LangFnImpl*>(method_impl)) {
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

    // TypeImplTable

    void         TypeImplTable::Init() {
        Init_bool();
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
    }

    llvm::Value* TypeImplTable::Cast(
        IRGen& gen, llvm::Value* val,
        sema::Type* from, sema::Type* to,
        std::optional<Loc> loc
    ) {
        if (from == to) return val;

        // Fail to cast parameterizable basic type to parametric type
        // Return val
        // e.g. array -> array[=i32=]
        if (from->type_using() == sema::Type::Using::Basic &&
            to->type_using()   == sema::Type::Using::Parametric &&
            to->BasicTypeGet() == from)
        {
            return val;
        }

        auto from_basic = (sema::BasicType*)from->BasicTypeGet();
        const sema::FnSign* method_sign = nullptr;

        if (from->type_using() == sema::Type::Using::Parametric) {
            auto* from_parametric = static_cast<sema::ParametricType*>(from);
            for (auto* casts : { &from_basic->casts(), &from_basic->casts_lossy() }) {
                for (auto& [cast_type, sign] : *casts) {
                    auto resolved = sema::TypeTable::BindingTypeReplace(cast_type, from_basic, from_parametric->params());
                    if (resolved == to) {
                        method_sign = sign;
                        break;
                    }
                }
                if (method_sign) break;
            }
        }
        else {
            auto* casts = &from_basic->casts();
            auto  it    = casts->find(to);

            if (it == casts->end()) {
                casts = &from_basic->casts_lossy();
                it    = casts->find(to);
            }

            if (it != casts->end()) method_sign = it->second;
        }

        if (!method_sign) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "cannot cast type from '{}' to '{}'", from->name(), to->name()
            ), loc);
        }

        auto from_impl   = TypeImplTable::Lookup(from_basic, loc);
        auto method_impl = from_impl->MethodLookup(method_sign, loc);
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
