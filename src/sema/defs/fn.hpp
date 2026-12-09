
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <memory>
#include <vector>
#include <string>
#include <string_view>
#include <optional>
#include <unordered_map>

#include "common/log.hpp"
#include "common/utils/format.hpp"
#include "common/defs/path.hpp"
#include "common/defs/scope.hpp"

namespace sema {
    class Type;
    
    enum   FnModifier : int {
        None      = 0,
        Cast      = 1 << 0,
        CastLossy = 1 << 1,
    };

    inline FnModifier operator | (FnModifier a, FnModifier b) {
        return FnModifier((int)a | (int)b);
    }
    inline FnModifier operator & (FnModifier a, FnModifier b) {
        return FnModifier((int)a & (int)b);
    }
    inline FnModifier operator |=(FnModifier& a, FnModifier b) {
        a = a | b;
        return a;
    }
    inline FnModifier operator &=(FnModifier& a, FnModifier b) {
        a = a & b;
        return a;
    }

    class  FnOverload {
    public:
        class LevelSequence {
        public:
            enum Level : int {
                CastAfterDeref = 0,
                Cast           = 1,
                Deref          = 2,
                EqBase         = 3,
                Unconstrained  = 4,
                Exact          = 4
            };

        private:
            std::vector<Level> sequence_ = {};

        public:
            void Add(Level level) {
                sequence_.emplace_back(level);
            }

            bool operator >(const LevelSequence& other) const {
                bool is_better_strictly = false;

                for (size_t i = 0; i < sequence_.size(); i++) {
                    // All params are superior to or equal to those of other
                    if (sequence_[i] < other.sequence_[i]) return false;

                    // At least one param is superior to the other
                    if (sequence_[i] > other.sequence_[i]) is_better_strictly = true;
                }

                return is_better_strictly;
            }
        };

        class LevelCandidate {
        private:
            const FnOverload* overload_ = nullptr;
            LevelSequence     level_sequence_;

        public:
            LevelCandidate(const FnOverload* overload) : overload_(overload) {}

        public:
            const FnOverload*    overload()       const { return overload_; }
            LevelSequence&       level_sequence()       { return level_sequence_; }
            const LevelSequence& level_sequence() const { return level_sequence_; }
        };

    private:
        Type*                return_type_       = nullptr;
        Type*                caller_type_       = nullptr;
        std::vector<Type*>   params_type_fix_   = {};
        std::optional<Type*> params_type_var_   = std::nullopt;
        FnModifier           modifier_          = FnModifier::None;
        std::string          name_              = "";
        const FnOverload*    template_overload_ = nullptr;

    public:
        FnOverload(
            Type*                     return_type,
            const std::vector<Type*>& params_type_fix = {},
            std::optional<Type*>      params_type_var = std::nullopt,
            FnModifier                modifier        = FnModifier{},
            const std::string&        name            = ""
        )
        :   return_type_(return_type),
            params_type_fix_(params_type_fix),
            params_type_var_(params_type_var),
            modifier_(modifier),
            name_(name)
        {}

        Type*                       return_type()       const { return return_type_; }
        Type*                       caller_type()       const { return caller_type_; }
        const std::vector<Type*>&   params_type_fix()   const { return params_type_fix_; }
        const std::optional<Type*>& params_type_var()   const { return params_type_var_; }
        const FnModifier&           modifier()          const { return modifier_; }
        const std::string&          name()              const { return name_; }
        const FnOverload*           template_overload() const { return template_overload_ ? template_overload_ : this; }

    public:
        void NameSet(std::string_view name) { name_.assign(name); }

        // Print

        static std::string ParamsPrint(
            const std::vector<Type*>& params_type_fix,
            std::optional<Type*>      params_type_var = std::nullopt
        );
        std::string        ParamsPrint() const;

        // Overload

        bool IsOverloadEqual(const FnOverload& overload);
        std::optional<FnOverload::LevelCandidate>
             OverloadCandidateGet(const std::vector<Type*>& args_type);

    public:
        bool IsCallerMatch(Type* type) const;
        void CallerSet(Type* type) { caller_type_ = type; }

        // Overload

        void TemplateOverloadSet(const FnOverload* overload) { template_overload_ = overload; }
    };

    class  Fn {
    private:
        std::string name_ = "";
        std::vector<std::unique_ptr<FnOverload>> overloads_;

    public:
        Fn(const std::string& name) : name_(name) {}

        std::vector<std::unique_ptr<FnOverload>>& overloads() { return overloads_; }

    public:
        // Lookup
        // nullopt: empty
        // nullptr: ambiguity

        const FnOverload*                   OverloadLookup(const FnOverload& overload, std::optional<Loc> loc = std::nullopt) const;
        const FnOverload*                   OverloadLookup(const std::vector<Type*>& args_type, std::optional<Loc> loc = std::nullopt);
        const FnOverload*                   OverloadLookup(Type* caller_type, const std::vector<Type*>& args_type, std::optional<Loc> loc = std::nullopt);
        const FnOverload*                   OverloadLookupTry(const FnOverload& overload) const;
        std::optional<const FnOverload*>    OverloadLookupTry(const std::vector<Type*>& args_type, Type* caller_type = nullptr);

        const FnOverload*                   OverloadAdd(std::string_view name, const FnOverload& overload);
    };

    class  FnScope {
    private:
        Namespace<Fn> scope_;
        Type*         owner_             = nullptr;    // owner should be recorded when used in type table
        Type*         constructor_owner_ = nullptr;    // expected return type of constructors

    public:
        std::unordered_map<std::string, Fn>& table() { return scope_.table(); }

    public:
        void Enter(const Path& path) { scope_.Enter(path); }
        void EnterRoot()             { scope_.EnterRoot(); }

        // Call fn, only callee

        Fn*  Lookup(std::string_view name, std::optional<Loc> loc = std::nullopt) {
            auto fn = LookupTry(name);
            if (!fn) {
                throw LogErr(LogStage::Sema, std::format(
                    "undefined function '{}'", name
                ), loc);
            }
            return fn;
        }
        Fn*  LookupTry(std::string_view name) {
            return scope_.LookupTry(std::string(name));
        }
        
        // Call a::b::fn, path + callee

        Fn*  Lookup(const Path& path, std::optional<Loc> loc = std::nullopt) {
            auto fn = LookupTry(path);
            if (!fn) {
                throw LogErr(LogStage::Sema, std::format(
                    "undefined function '{}'", path.Print()
                ), loc);
            }
            return fn;
        }
        Fn*  LookupTry(const Path& path) {
            return scope_.LookupTry(path);
        }

        const FnOverload* Add(std::string_view name, const FnOverload& overload, std::optional<Loc> loc = std::nullopt);

        void OwnerSet(Type* type)             { owner_             = type; }
        void ConstructorOwnerSet(Type* type)  { constructor_owner_ = type; }
    };
}
