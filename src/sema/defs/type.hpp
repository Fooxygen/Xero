
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <set>
#include <map>
#include <unordered_map>
#include <utility>
#include <algorithm>
#include <iterator>

#include "common/log.hpp"
#include "common/defs/scope.hpp"
#include "sema/defs/fn.hpp"

namespace sema {

    class Type {
    public:
        enum class Kind {
            Basic,          // array
            Parametric,     // array[=T=]
            Reference,      // array&
            Binding         // T
        };
    
    private:
        std::string name_       = "";
        Kind        kind_ = Kind::Basic;

        std::unordered_map<Type*, const FnOverload*> casts_;            // lossless cast
        std::unordered_map<Type*, const FnOverload*> casts_lossy_;      // lossy cast

    public:
        Type(std::string name, Kind kind)
        :   name_(name), kind_(kind) {}
        
        virtual ~Type() = default;

        const std::string& name() const { return name_; }
        Kind               kind() const { return kind_; }

        std::unordered_map<Type*, const FnOverload*>& casts()       { return casts_; }
        std::unordered_map<Type*, const FnOverload*>& casts_lossy() { return casts_lossy_; }

    public:
        bool IsNone();
        bool Is(std::string_view name);

        virtual Type* BasicTypeGet() = 0;
        void          BasicTypeCheck(std::optional<Loc> loc = std::nullopt) const;

        virtual Type* ReferenceUnwrap() = 0;
    };

    class StructField {
    public:
        std::string name_  = "";
        Type*       type_  = nullptr;
        size_t      index_ = 0;
    };

    class EnumVariant {
    public:
        std::string name_  = "";
        size_t      index_ = 0;
    };

    class BindingType    : public Type {
    public:
        BindingType(const std::string& name)
        :   Type(name, Kind::Binding) {}

        Type* BasicTypeGet()    override { return this; }
        Type* ReferenceUnwrap() override { return this; }
    };

    class BasicType      : public Type {
    private:
        std::vector<std::unique_ptr<BindingType>> params_binding_ = {};    // type parameters, e.g. T of array[=T=]
        FnScope method_table_;
        FnScope constructor_table_;

    public:
        BasicType(std::string name, std::initializer_list<std::string> params_binding_name = {})
        :   Type(name, Kind::Basic)
        {
            for (auto& name : params_binding_name) {
                params_binding_.emplace_back(std::make_unique<BindingType>(name));
            }

            method_table_.OwnerSet(this);
            constructor_table_.ConstructorOwnerSet(this);
        }

        std::vector<std::unique_ptr<BindingType>>&       params_binding()       { return params_binding_; }
        const std::vector<std::unique_ptr<BindingType>>& params_binding() const { return params_binding_; }
        FnScope& method_table()      { return method_table_; }
        FnScope& constructor_table() { return constructor_table_; }
    
    public:
        Type* BasicTypeGet()    override { return this; }
        Type* ReferenceUnwrap() override { return this; }
    };

    class StructType     : public BasicType {
    private:
        std::vector<StructField>                fields_        = {};
        std::unordered_map<std::string, size_t> field_indices_ = {};

    public:
        StructType(std::string name)
        :   BasicType(std::move(name)) {}

        std::vector<StructField>&                fields()        { return fields_; }
        std::unordered_map<std::string, size_t>& field_indices() { return field_indices_; }
    };

    class EnumType       : public BasicType {
    private:
        std::vector<EnumVariant>                variants_        = {};
        std::unordered_map<std::string, size_t> variant_indices_ = {};

    public:
        EnumType(std::string name)
        :   BasicType(std::move(name)) {}

        std::vector<EnumVariant>&                variants()        { return variants_; }
        const std::vector<EnumVariant>&          variants()  const { return variants_; }
        std::unordered_map<std::string, size_t>& variant_indices() { return variant_indices_; }
    };

    class TupleType      : public BasicType {
    private:
        std::vector<Type*> elems_ = {};

    public:
        TupleType(std::string name, const std::vector<Type*>& elems)
        :   BasicType(std::move(name)),
            elems_(elems)
        {}

        std::vector<Type*>&       elems()       { return elems_; }
        const std::vector<Type*>& elems() const { return elems_; }
    };

    class ParametricType : public Type {
    private:
        Type*              basic_       = nullptr;
        std::vector<Type*> params_type_ = {};
        FnScope            method_table_;

    public:
        ParametricType(std::string name, Type* basic_type, const std::vector<Type*>& params_type)
        :   Type(name, Kind::Parametric),
            basic_(basic_type),
            params_type_(params_type)
        {
            method_table_.OwnerSet(this);
        }

        Type*                     basic()       const { return basic_; }
        std::vector<Type*>&       params_type()       { return params_type_; }
        const std::vector<Type*>& params_type() const { return params_type_; }
        FnScope&                  method_table()      { return method_table_; }

    public:
        static std::string ParamsPrint(Type* basic_type, const std::vector<Type*>& params_type);

        Type* BasicTypeGet()    override { return basic_; }
        Type* ReferenceUnwrap() override { return this; }
    };

    class ReferenceType  : public Type {
    private:
        Type* referred_type_  = nullptr;

    public:
        ReferenceType(std::string name, Type* referred_type)
        :   Type(name, Kind::Reference),
            referred_type_(referred_type)
        {}

        Type* referred_type() const { return referred_type_; }

    public:
        Type* BasicTypeGet()    override { return referred_type_->BasicTypeGet(); }
        Type* ReferenceUnwrap() override { return referred_type_; }
    };

    class TypeScope {
    private:
        Namespace<Type*> scope_;

    public:
        void  Enter(const Path& path) { scope_.Enter(path); }

        bool  Declare(const std::string& name, Type* type) {
            auto declared = scope_.Declare(name, type);
            return declared.second;
        }

        Type* Lookup(const Path& path, std::optional<Loc> loc = std::nullopt);
        Type* LookupTry(const Path& path) {
            auto type = scope_.LookupTry(path);
            return type ? *type : nullptr;
        }

        Type* Resolve(
            const Path& path,
            const std::unordered_map<std::string, Path>& aliases,
            std::optional<Loc> loc = std::nullopt
        );
        Type* ResolveTry(const Path& path_resolved);
    };

    class TypeTable {
    private:
        static inline std::map<std::string, std::unique_ptr<Type>, std::less<>> table_;
        static inline std::map<std::set<Type*>, Type*>                          commons_cache_;
        static inline std::map<std::vector<Type*>, TupleType*>                  tuple_cache_;

    public:
        static inline BasicType* none_       = nullptr;
        static inline BasicType* bool_       = nullptr;
        static inline BasicType* byte_       = nullptr;
        static inline BasicType* i32_        = nullptr;
        static inline BasicType* i64_        = nullptr;
        static inline BasicType* f32_        = nullptr;
        static inline BasicType* f64_        = nullptr;
        static inline BasicType* char_       = nullptr;
        static inline BasicType* string_     = nullptr;
        static inline BasicType* stringview_ = nullptr;
        static inline BasicType* array_      = nullptr;
        static inline BasicType* arrayview_  = nullptr;
        static inline BasicType* range_      = nullptr;
        static inline BasicType* mem_        = nullptr;
        static inline BasicType* memview_    = nullptr;

    public:
        static std::map<std::vector<Type*>, TupleType*>& tuple_cache() { return tuple_cache_; }

    private:
        template <typename T, typename... Args>
        static T* TypeSet(std::string name, std::optional<Loc> loc, Args&&... args) {
            if (table_.contains(name)) {
                throw LogErr(LogStage::Sema, std::format(
                    "redefinition of type '{}'", name
                ), loc);
            }

            auto  type     = std::make_unique<T>(name, std::forward<Args>(args)...);
            auto* type_raw = type.get();
            table_.emplace(std::move(name), std::move(type));
            return type_raw;
        }

    public:
        static void             Init();

        static BasicType*       BasicTypeSet(std::string name, std::initializer_list<std::string> params_binding_name = {}, std::optional<Loc> loc = std::nullopt);
        static StructType*      StructTypeSet(std::string name, std::optional<Loc> loc = std::nullopt);
        static EnumType*        EnumTypeSet(std::string name, std::optional<Loc> loc = std::nullopt);
        
        static Type*            ParametricTypeGet(Type* type, const std::vector<Type*>& params_type, std::optional<Loc> loc = std::nullopt);
        static Type*            ReferenceTypeGet(Type* type);
        static TupleType*       TupleTypeGet(const std::vector<Type*>& elems, std::optional<Loc> loc = std::nullopt);

        static Type*            Lookup(std::string_view name, std::optional<Loc> loc = std::nullopt);
        static Type*            LookupTry(std::string_view name);

        static bool             IsContainBindingType(Type* type);
        static bool             IsContainBindingType(const FnOverload& overload);
        static Type*            BindingTypeReplace(Type* type, BasicType* owner, const std::vector<Type*>& params_replace);
        
        static Fn*              MethodLookup(Type* type, std::string_view name, std::optional<Loc> loc = std::nullopt);
        static Fn*              MethodLookupTry(Type* type, std::string_view name);
        static FnOverload       MethodOverloadInstantiate(const FnOverload& overload, BasicType* owner, const std::vector<Type*>& params_replace);

        static std::optional<const FnOverload*>
                                ConstructorLookup(Type* type, const std::vector<Type*>& args_type, std::optional<Loc> loc = std::nullopt);

        static void             CastRecompute();
        static Type*            CommonTypeGet(std::set<Type*> ts);
    };
}
