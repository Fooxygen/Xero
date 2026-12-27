
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <vector>

#include "common/utils/format.hpp"
#include "sema/defs/const.hpp"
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
        if (kind_ != Kind::Basic) {
            throw LogErr(LogStage::Sema, std::format(
                "invalid basic type '{}'", name_
            ), loc);
        }
    }

    // ParametricType

    std::string ParametricType::ParamsPrint(Type* basic_type, const std::vector<Type*>& params_type) {
        basic_type->BasicTypeCheck();
        return basic_type->name() + format::JoinWithBoundary(params_type, [](Type* type) {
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

    Type* TypeScope::Resolve(const Path& path, const std::unordered_map<std::string, Path>& aliases, std::optional<Loc> loc) {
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

    BasicType*      TypeTable::BasicTypeSet(std::string name, std::initializer_list<std::string> params_binding_name, std::optional<Loc> loc) {
        return TypeSet<BasicType>(std::move(name), loc, params_binding_name);
    }

    StructType*     TypeTable::StructTypeSet(std::string name, std::optional<Loc> loc) {
        return TypeSet<StructType>(std::move(name), loc);
    }

    EnumType*       TypeTable::EnumTypeSet(std::string name, std::optional<Loc> loc) {
        return TypeSet<EnumType>(std::move(name), loc);
    }

    Type*           TypeTable::ParametricTypeGet(Type* type, const std::vector<Type*>& params_type, std::optional<Loc> loc) {
        type->BasicTypeCheck(loc);
        if (params_type.empty()) return Lookup(type->name(), loc);

        // Basic Type
        auto basic_type = (BasicType*)type;
        if (basic_type->params_binding().size() != params_type.size()) {
            throw LogErr(LogStage::Sema, std::format(
                "type '{}' expects {} type parameters, got {}",
                basic_type->name(), basic_type->params_binding().size(), params_type.size()
            ), loc);
        }
        
        // Parametric Type
        auto name = ParametricType::ParamsPrint(basic_type, params_type);
        auto [it, is_inserted] = table_.try_emplace(
            name,
            std::make_unique<ParametricType>(name, basic_type, params_type)
        );
        if (!is_inserted) return it->second.get();
        auto* parametric_type = (ParametricType*)it->second.get();

        // Method Overload Instantiate
        for (auto& [method_name, method] : basic_type->method_table().table()) {
            for (auto& overload : method.overloads()) {
                if (!IsContainBindingType(*overload)) continue;
                parametric_type->method_table().Add(
                    method_name,
                    MethodOverloadInstantiate(*overload, basic_type, params_type)
                );
            }
        }
        CastRecompute();
        
        return parametric_type;
    }

    Type*           TypeTable::ReferenceTypeGet(Type* type) {
        if (type->kind() == Type::Kind::Reference) return type;

        auto name = type->name() + '&';
        auto [it, is_inserted] = table_.try_emplace(
            name,
            std::make_unique<ReferenceType>(name, type)
        );
        return it->second.get();
    }

    TupleType*      TypeTable::TupleTypeGet(const std::vector<Type*>& elems, std::optional<Loc> loc) {
        if (elems.size() < 2) {
            throw LogErr(LogStage::Sema, "tuple type must have at least two elements", loc);
        }

        // Cache
        auto cache_it = tuple_cache_.find(elems);
        if (cache_it != tuple_cache_.end()) return cache_it->second;

        // Name
        std::string name = ".(";
        for (size_t i = 0; i < elems.size(); i++) {
            if (i > 0) name += ", ";
            name += elems[i]->name();
        }
        name += ")";

        // Get
        auto [it, is_inserted] = table_.try_emplace(
            name,
            std::make_unique<TupleType>(name, elems)
        );
        auto* tuple_type = (TupleType*)it->second.get();

        // Method
        if (is_inserted) {
            tuple_type->method_table().Add(type_protocol::kCopy,    FnOverload(tuple_type));
            tuple_type->method_table().Add(type_protocol::kRelease, FnOverload(TypeTable::none_));
            tuple_type->method_table().Add(type_protocol::kPrint,   FnOverload(TypeTable::none_));
        }

        tuple_cache_.emplace(elems, tuple_type);
        return tuple_type;
    }

    Type*           TypeTable::Lookup(std::string_view name, std::optional<Loc> loc) {
        auto type = LookupTry(name);
        if (!type) {
            throw LogErr(LogStage::Sema, std::format(
                "undefined type '{}'", name
            ), loc);
        }
        return type;
    }

    Type*           TypeTable::LookupTry(std::string_view name) {
        auto it = table_.find(name);
        return it == table_.end() ? nullptr : it->second.get();
    }

    bool            TypeTable::IsContainBindingType(Type* type) {

        // T
        if (type->kind() == Type::Kind::Binding) return true;

        // T&
        if (type->kind() == Type::Kind::Reference) {
            auto* ref = static_cast<ReferenceType*>(type);
            return IsContainBindingType(ref->referred_type());
        }

        // (T, U)
        if (auto* tuple_type = dynamic_cast<TupleType*>(type)) {
            for (auto* elem : tuple_type->elems()) {
                if (IsContainBindingType(elem)) return true;
            }
        }

        // array[=T, T=]
        if (type->kind() == Type::Kind::Parametric) {
            auto* parametric_type = static_cast<ParametricType*>(type);
            for (auto param_type : parametric_type->params_type()) {
                if (IsContainBindingType(param_type)) return true;
            }
        }
        return false;
    }

    bool            TypeTable::IsContainBindingType(const FnOverload& overload) {
        // Return Type
        if (overload.return_type() && IsContainBindingType(overload.return_type())) return true;

        // Fixed Params Type
        for (auto param_type : overload.params_type_fix()) {
            if (param_type && IsContainBindingType(param_type)) return true;
        }

        // Variadic Params Type
        if (overload.params_type_var() && *overload.params_type_var()) {
            if (IsContainBindingType(*overload.params_type_var())) return true;
        }

        return false;
    }

    Type*           TypeTable::BindingTypeReplace(Type* type, BasicType* owner, const std::vector<Type*>& params_replace) {
        
        // T
        if (type->kind() == Type::Kind::Binding) {
            auto* binding_type   = static_cast<BindingType*>(type);
            auto& params_binding = owner->params_binding();
            for (size_t i = 0; i < params_binding.size(); i++) {
                if (params_binding[i].get() == binding_type) return params_replace[i];
            }
            return binding_type;
        }

        // T&
        if (type->kind() == Type::Kind::Reference) {
            auto* reference_type = static_cast<ReferenceType*>(type);
            return ReferenceTypeGet(BindingTypeReplace(
                reference_type->referred_type(), owner, params_replace
            ));
        }

        // (T, U)
        if (auto* tuple_type = dynamic_cast<TupleType*>(type)) {
            std::vector<Type*> elems = {};
            for (auto* elem : tuple_type->elems()) {
                elems.emplace_back(BindingTypeReplace(elem, owner, params_replace));
            }
            return TupleTypeGet(elems);
        }

        // array[=T, T=]
        if (type->kind() == Type::Kind::Parametric) {
            auto* parametric_type = static_cast<ParametricType*>(type);
            std::vector<Type*> params_type = {};
            for (auto param_type : parametric_type->params_type()) {
                params_type.emplace_back(BindingTypeReplace(param_type, owner, params_replace));
            }
            return ParametricTypeGet(parametric_type->basic(), params_type);
        }
        
        return type;
    }

    Fn*             TypeTable::MethodLookup(Type* type, std::string_view name, std::optional<Loc> loc) {
        auto method = MethodLookupTry(type, name);
        if (!method) {
            throw LogErr(LogStage::Sema, std::format(
                "undefined method '{}'", name
            ), loc);
        }
        return method;
    }

    Fn*             TypeTable::MethodLookupTry(Type* type, std::string_view name) {
        auto type_unwrap = type->ReferenceUnwrap();
        if (type_unwrap->kind() == Type::Kind::Parametric) {
            auto* parametric_type = static_cast<ParametricType*>(type_unwrap);
            if (auto fn = parametric_type->method_table().LookupTry(name)) return fn;
        }
        return ((BasicType*)type_unwrap->BasicTypeGet())->method_table().LookupTry(name);
    }

    std::optional<const FnOverload*>
                    TypeTable::ConstructorLookup(Type* type, const std::vector<Type*>& args_type, std::optional<Loc> loc)
    {
        if (type->kind() == Type::Kind::Reference) return std::nullopt;
        auto* type_unwrap = type->ReferenceUnwrap();
        auto* type_basic = (BasicType*)type_unwrap->BasicTypeGet();

        if (auto* fn = type_basic->constructor_table().LookupTry(type_protocol::kMake)) {
            auto overload = fn->OverloadLookupTry(args_type);
            if (overload) {
                if (!*overload) {
                    throw LogErr(LogStage::Sema, std::format(
                        "ambiguous constructor for type '{}'", type_basic->name()
                    ), loc);
                }
                return *overload;
            }
        }

        return std::nullopt;
    }

    FnOverload      TypeTable::MethodOverloadInstantiate(const FnOverload& overload, BasicType* owner, const std::vector<Type*>& params_replace) {
        std::vector<Type*> params_type_fix = {};
        for (auto param_type : overload.params_type_fix())
            params_type_fix.emplace_back(param_type ? BindingTypeReplace(param_type, owner, params_replace) : nullptr);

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

    void            TypeTable::CastRecompute() {

        // Clear
        for (auto& [type_name, type] : table_) {
            type->casts().clear();
            type->casts_lossy().clear();
        }

        // Recompute
        for (auto& [type_name, type] : table_) {
            FnScope* method_table = nullptr;
            switch (type->kind()) {
                case Type::Kind::Basic:
                    method_table = &static_cast<BasicType*>(type.get())->method_table();
                    break;
                case Type::Kind::Parametric:
                    method_table = &static_cast<ParametricType*>(type.get())->method_table();
                    break;
                default:
                    continue;
            }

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
