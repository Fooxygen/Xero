
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <vector>

#include "common/utils/format.hpp"
#include "sema/defs/fn.hpp"
#include "sema/defs/type.hpp"

namespace sema {
    
    // Type

    bool Type::IsNone() {
        return Is("none");
    }

    bool Type::Is(std::string_view name) {
        if (this->name_ == name) return true;

        Type* basic_type = BasicTypeGet();
        return basic_type != this && basic_type->Is(name);
    }

    void Type::BasicTypeCheck(std::optional<Loc> loc) const {
        if (type_using_ != Using::Basic) {
            throw LogErr(LogStage::Sema, std::format(
                "invalid basic type '{}'", name_
            ), loc);
        }
    }

    // ParametricType

    std::string ParametricType::ParamsPrint(Type* basic_type, const std::vector<Type*>& params) {
        basic_type->BasicTypeCheck();
        return basic_type->name() + format::JoinWithBoundary(params, [](Type* type) {
            return type->name();
        }, "[=", "=]");
    }

    // TypeScope

    Type* TypeScope::Lookup(const Path& path, std::optional<Loc> loc) {
        auto type = LookupTry(path);
        if (!type) {
            throw LogErr(LogStage::Sema, std::format(
                "undefined type '{}'", path.Print()
            ), loc);
        }
        return type;
    }

    Type* TypeScope::Resolve(
        const Path& path,
        const std::unordered_map<std::string, Path>& aliases,
        std::optional<Loc> loc
    ) {
        auto path_resolved = Path::Resolve(path, aliases);

        if (auto* type = ResolveTry(path_resolved)) return type;
        throw LogErr(LogStage::Sema, std::format(
            "undefined type '{}'", path_resolved.Print()
        ), loc);
    }

    Type* TypeScope::ResolveTry(const Path& path_resolved) {
        if (auto type = LookupTry(path_resolved)) return type;
        return TypeTable::LookupTry(path_resolved.Print());
    }

    // TypeTable

    BasicType*      TypeTable::Set(const BasicType& type) {
        auto [it, is_inserted] = table_.try_emplace(
            type.name(),
            std::make_unique<BasicType>(type.name(), type.params_cnt())
        );
        if (!is_inserted) {
            throw LogErr(LogStage::Sema, std::format("redefinition of type '{}'", type.name()));
        }
        return (BasicType*)it->second.get();
    }

    ParametricType* TypeTable::Set(const ParametricType& type) {
        auto [it, is_inserted] = table_.try_emplace(
            type.name(),
            std::make_unique<ParametricType>(type.name(), type.basic(), type.params())
        );
        if (!is_inserted) {
            throw LogErr(LogStage::Sema, std::format("redefinition of type '{}'", type.name()));
        }
        return (ParametricType*)it->second.get();
    }

    ReferenceType*  TypeTable::Set(const ReferenceType& type) {
        auto [it, is_inserted] = table_.try_emplace(
            type.name(),
            std::make_unique<ReferenceType>(type.name(), type.referred())
        );
        if (!is_inserted) {
            throw LogErr(LogStage::Sema, std::format("redefinition of type '{}'", type.name()));
        }
        return (ReferenceType*)it->second.get();
    }

    Type*           TypeTable::Set(std::unique_ptr<Type> type) {
        auto name = type->name();
        auto [it, is_inserted] = table_.try_emplace(name, std::move(type));
        if (!is_inserted) {
            throw LogErr(LogStage::Sema, std::format("redefinition of type '{}'", name));
        }
        return it->second.get();
    }
    
    Type*           TypeTable::Lookup(std::string_view name, std::optional<Loc> loc) {
        auto type = LookupTry(name);
        if (!type) {
            throw LogErr(LogStage::Sema, std::format("undefined type '{}'", name), loc);
        }
        return type;
    }

    Type*           TypeTable::LookupTry(std::string_view name) {
        auto it = table_.find(name);
        return it == table_.end() ? nullptr : it->second.get();
    }

    Type*           TypeTable::ParametricTypeGet(Type* type, const std::vector<Type*>& params, std::optional<Loc> loc) {
        type->BasicTypeCheck(loc);
        if (params.empty()) return Lookup(type->name(), loc);

        auto basic_type = (BasicType*)type;
        if (basic_type->params_cnt() != params.size()) {
            throw LogErr(LogStage::Sema, std::format(
                "type '{}' expects {} type parameters, got {}",
                basic_type->name(), basic_type->params_cnt(), params.size()
            ), loc);
        }
        
        auto name = ParametricType::ParamsPrint(basic_type, params);
        auto [it, is_inserted] = table_.try_emplace(
            name,
            std::make_unique<ParametricType>(name, basic_type, params)
        );
        if (!is_inserted) return it->second.get();

        auto* parametric_type = (ParametricType*)it->second.get();

        for (auto& [method_name, method] : basic_type->method_table().table()) {
            for (auto& overload : method.overloads()) {
                if (!IsContainBindingType(*overload)) continue;
                parametric_type->method_table().Add(
                    method_name,
                    MethodOverloadInstantiate(*overload, basic_type, params)
                );
            }
        }

        CastRecompute();
        return parametric_type;
    }

    bool            TypeTable::IsContainBindingType(Type* type) {

        // T
        if (type->type_using() == Type::Using::Binding) return true;

        // T&
        if (type->type_using() == Type::Using::Reference) {
            auto* ref = static_cast<ReferenceType*>(type);
            return IsContainBindingType(ref->referred());
        }

        // array[=T, T=]
        if (type->type_using() == Type::Using::Parametric) {
            auto* par = static_cast<ParametricType*>(type);
            for (auto param : par->params()) {
                if (IsContainBindingType(param)) return true;
            }
        }
        return false;
    }

    bool            TypeTable::IsContainBindingType(const FnOverload& overload) {
        if (overload.return_type() && IsContainBindingType(overload.return_type())) return true;
        for (auto param : overload.params_type_fix()) {
            if (param && IsContainBindingType(param)) return true;
        }
        if (overload.params_type_var() && *overload.params_type_var()) {
            if (IsContainBindingType(*overload.params_type_var())) return true;
        }
        return false;
    }

    Type*           TypeTable::BindingTypeReplace(Type* type, BasicType* owner, const std::vector<Type*>& params_replace) {
        
        // T
        if (type->type_using() == Type::Using::Binding) {
            auto* binding_type   = static_cast<BindingType*>(type);
            auto& params_binding = owner->params_binding();
            for (size_t i = 0; i < params_binding.size(); i++) {
                if (params_binding[i] == binding_type) return params_replace[i];
            }
            return binding_type;
        }

        // T&
        if (type->type_using() == Type::Using::Reference) {
            auto* reference_type = static_cast<ReferenceType*>(type);
            return ReferenceTypeGet(BindingTypeReplace(
                reference_type->referred(), owner, params_replace
            ));
        }

        // array[=T, T=]
        if (type->type_using() == Type::Using::Parametric) {
            auto* parametric_type = static_cast<ParametricType*>(type);
            std::vector<Type*> params = {};
            for (auto param : parametric_type->params()) {
                params.emplace_back(BindingTypeReplace(param, owner, params_replace));
            }
            return ParametricTypeGet(parametric_type->basic(), params);
        }
        
        return type;
    }

    Fn*             TypeTable::MethodLookup(Type* type, const std::string& name, std::optional<Loc> loc) {
        auto method = MethodLookupTry(type, name);
        if (!method) {
            throw LogErr(LogStage::Sema, std::format(
                "undefined method '{}'", name
            ), loc);
        }
        return method;
    }

    Fn*             TypeTable::MethodLookupTry(Type* type, const std::string& name) {
        auto type_unwrap = type->ReferenceUnwrap();
        if (type_unwrap->type_using() == Type::Using::Parametric) {
            auto* parametric_type = static_cast<ParametricType*>(type_unwrap);
            if (auto fn = parametric_type->method_table().LookupTry(name)) return fn;
        }
        return ((BasicType*)type_unwrap->BasicTypeGet())->method_table().LookupTry(name);
    }

    std::optional<const FnOverload*>
                    TypeTable::ConstructorLookup(Type* type, const std::vector<Type*>& args_type, std::optional<Loc> loc)
    {
        if (type->type_using() == Type::Using::Reference) return std::nullopt;
        auto* type_unwrap = type->ReferenceUnwrap();
        auto* type_basic = (BasicType*)type_unwrap->BasicTypeGet();

        if (auto* fn = type_basic->constructor_table().LookupTry("@make")) {
            auto overload = fn->OverloadLookupTry(args_type);
            if (overload) {
                if (!*overload) {
                    throw LogErr(LogStage::Sema,
                        "ambiguous constructor '@make'", loc    // XXX
                    );
                }
                return *overload;
            }
        }

        return std::nullopt;
    }

    FnOverload      TypeTable::MethodOverloadInstantiate(const FnOverload& overload, BasicType* owner, const std::vector<Type*>& params_replace) {
        std::vector<Type*> params_type_fix = {};
        for (auto param : overload.params_type_fix())
            params_type_fix.emplace_back(param ? BindingTypeReplace(param, owner, params_replace) : nullptr);

        std::optional<Type*> params_type_var = std::nullopt;
        if (overload.params_type_var())
            params_type_var = *overload.params_type_var() ? BindingTypeReplace(*overload.params_type_var(), owner, params_replace) : nullptr;

        FnOverload res(
            BindingTypeReplace(overload.return_type(), owner, params_replace),
            params_type_fix, params_type_var, overload.modifier(), overload.name()
        );
        res.TemplateOverloadSet(&overload);
        return res;
    }

    Type*           TypeTable::ReferenceTypeGet(Type* type) {
        if (type->type_using() == Type::Using::Reference) return type;

        auto name = type->name() + '&';
        auto [it, is_inserted] = table_.try_emplace(
            name,
            std::make_unique<ReferenceType>(name, type)
        );
        return it->second.get();
    }

    void            TypeTable::CastRecompute() {

        // Clear
        for (auto& [type_name, type] : table_) {
            type->casts().clear();
            type->casts_lossy().clear();
        }

        // Recompute
        for (auto& [type_name, type] : table_) {
            FnScope* method_table = nullptr;
            if      (auto* basic      = dynamic_cast<BasicType*>(type.get())) {
                method_table = &basic->method_table();
            }
            else if (type->type_using() == Type::Using::Parametric) {
                auto* parametric = static_cast<ParametricType*>(type.get());
                method_table = &parametric->method_table();
            }
            if (!method_table) continue;

            for (auto& [method_name, method] : method_table->table()) {
                for (auto& overload : method.overloads()) {
                    if (!overload->return_type()) continue;

                    if (overload->modifier() & FnModifier::Cast) {
                        type->casts()[overload->return_type()] = overload.get();
                    }
                    if (overload->modifier() & FnModifier::CastLossy) {
                        type->casts_lossy()[overload->return_type()] = overload.get();
                    }
                }
            }
        }

        commons_cache_.clear();
    }

    Type*           TypeTable::CommonTypeGet(std::set<Type*> ts) {
        if (ts.size() == 1) return *ts.begin();
        
        // Search Cache
        auto it = commons_cache_.find(ts);
        if (it != commons_cache_.end()) return it->second;

        // Get Common
        auto* first = *ts.begin();

        std::vector<Type*> common = {};
        common.reserve(first->casts().size() + 1);
        common.emplace_back(first);

        for (auto& [to, overload] : first->casts()) {
            common.emplace_back(to);
        }

        common.erase(
            std::remove_if(common.begin(), common.end(),
                [&](Type* candidate) {
                    for (auto* type : ts) {
                        if (type == candidate) continue;
                        if (!type->casts().contains(candidate)) return true;
                    }
                    return false;
                }
            ),
            common.end()
        );

        // Find Minimal
        for (auto* i : common) {
            bool is_found = true;

            for (auto* j : common) {
                if (i == j) continue;
                if (j->casts().contains(i)) {
                    is_found = false;
                    break;
                }
            }

            if (is_found) {
                commons_cache_[ts] = i;
                return i;
            }
        }

        commons_cache_[ts] = nullptr;
        return nullptr;
    }
}
