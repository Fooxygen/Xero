
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <memory>
#include <string>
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
        enum class Using {
            Basic,          // array
            Parametric,     // array[=T=]
            Reference,      // array&
            Binding         // T
        };
    
    private:
        std::string name_       = "";
        Using       type_using_ = Using::Basic;

        std::unordered_map<Type*, const FnOverload*> casts_;            // lossless cast
        std::unordered_map<Type*, const FnOverload*> casts_lossy_;      // lossy cast

    public:
        Type(std::string name, Using type_using)
        :   name_(name), type_using_(type_using) {}
        
        virtual ~Type() = default;

        const std::string& name()       const { return name_; }
        Using              type_using() const { return type_using_; }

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
        :   Type(name, Using::Binding) {}

        Type* BasicTypeGet()    override { return this; }
        Type* ReferenceUnwrap() override { return this; }
    };

    class BasicType      : public Type {
    private:
        size_t                    params_cnt_     = 0;     // number of parameters in parametric type
        std::vector<BindingType*> params_binding_ = {};    // binding types
        FnScope                   method_table_;
        FnScope                   constructor_table_;

    public:
        BasicType(std::string name, size_t params_cnt = 0)
        :   Type(name, Using::Basic),
            params_cnt_(params_cnt)
        {
            method_table_.OwnerSet(this);
            constructor_table_.ConstructorOwnerSet(this);
        }

        size_t                     params_cnt()     const { return params_cnt_; }
        std::vector<BindingType*>& params_binding()       { return params_binding_; }
        FnScope&                   method_table()         { return method_table_; }
        FnScope&                   constructor_table()    { return constructor_table_; }
    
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

    class ParametricType : public Type {
    private:
        Type*              basic_  = nullptr;
        std::vector<Type*> params_ = {};
        FnScope            method_table_;

    public:
        ParametricType(std::string name, Type* basic_type, const std::vector<Type*>& params)
        :   Type(name, Using::Parametric),
            basic_(basic_type),
            params_(params)
        {
            method_table_.OwnerSet(this);
        }

        Type*                     basic()  const { return basic_; }
        std::vector<Type*>&       params()       { return params_; }
        const std::vector<Type*>& params() const { return params_; }
        FnScope&                  method_table() { return method_table_; }

    public:
        static std::string ParamsPrint(Type* basic_type, const std::vector<Type*>& params);

        Type* BasicTypeGet()    override { return basic_; }
        Type* ReferenceUnwrap() override { return this; }
    };

    class ReferenceType  : public Type {
    private:
        Type* referred_  = nullptr;

    public:
        ReferenceType(std::string name, Type* referred)
        :   Type(name, Using::Reference),
            referred_(referred)
        {}

        Type* referred() const { return referred_; }

    public:
        Type* BasicTypeGet()    override { return referred_->BasicTypeGet(); }
        Type* ReferenceUnwrap() override { return referred_; }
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

    public:
        static inline BasicType* none_       = nullptr;
        static inline BasicType* bool_       = nullptr;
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

    public:
        static void             Init();

        static BasicType*       Set(const BasicType& type);
        static ParametricType*  Set(const ParametricType& type);
        static ReferenceType*   Set(const ReferenceType& type);
        static Type*            Set(std::unique_ptr<Type> type);

        static Type*            Lookup(std::string_view name, std::optional<Loc> loc = std::nullopt);
        static Type*            LookupTry(std::string_view name);
        
        static Type*            ParametricTypeGet(Type* type, const std::vector<Type*>& params, std::optional<Loc> loc = std::nullopt);
        static Type*            ReferenceTypeGet(Type* type);

        static bool             IsContainBindingType(Type* type);
        static bool             IsContainBindingType(const FnOverload& overload);
        static Type*            BindingTypeReplace(Type* type, BasicType* owner, const std::vector<Type*>& params_replace);
        
        static Fn*              MethodLookup(Type* type, const std::string& name, std::optional<Loc> loc = std::nullopt);
        static Fn*              MethodLookupTry(Type* type, const std::string& name);
        static FnOverload       MethodOverloadInstantiate(const FnOverload& overload, BasicType* owner, const std::vector<Type*>& params_replace);

        static std::optional<const FnOverload*>
                                ConstructorLookup(Type* type, const std::vector<Type*>& args_type, std::optional<Loc> loc = std::nullopt);

        static void             CastRecompute();
        static Type*            CommonTypeGet(std::set<Type*> ts);
    };
}
