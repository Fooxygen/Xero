
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/defs/type.hpp"

namespace sema {

    // FnOverload

    std::string FnOverload::ParamsPrint(const std::vector<Type*>& params_type_fix, std::optional<Type*> params_type_var) {
        std::string res = "";

        // Fixed Params
        for (size_t i = 0; i < params_type_fix.size(); i++) {
            if (i != 0) res += ", ";
            res += params_type_fix[i] ? params_type_fix[i]->name() : "any";
        }

        // Variable Params
        if (!params_type_fix.empty() && params_type_var) res += ", ";
        if (params_type_var) {
            res += *params_type_var ? (*params_type_var)->name() : "any";
            res += "...";
        }

        return res.empty() ? "()" : '(' + res + ')';
    }

    std::string FnOverload::ParamsPrint() const {
        return ParamsPrint(params_type_fix_, params_type_var_);
    }

    bool        FnOverload::IsOverloadEqual(const FnOverload& method_overload) {
        // Return Type
        if (method_overload.return_type_ != return_type_) return false;

        // Params Fixed Type
        if (method_overload.params_type_fix_.size() != params_type_fix_.size()) return false;
        for (size_t i = 0; i < params_type_fix_.size(); i++) {
            if (method_overload.params_type_fix_[i] != params_type_fix_[i]) return false;
        }

        // Params Variable Type
        if (method_overload.params_type_var_ != params_type_var_) return false;

        // Modifier
        if (method_overload.modifier_ != modifier_) return false;

        return true;
    }

    std::optional<FnOverload::LevelCandidate>
                FnOverload::OverloadCandidateGet(const std::vector<Type*>& args_type)
    {
        LevelCandidate candidate(this);

        auto LevelSequenceUpdate = [](sema::Type* param_type, sema::Type* arg, LevelCandidate& candidate) -> bool {
            // Unconstrained: any type
            if (!param_type) {
                candidate.level_sequence().Add(LevelSequence::Level::Unconstrained);
            }

            else {
                // Reference Param
                if (param_type->kind() == Type::Kind::Reference) {
                    // Exact: i32& -> i32&
                    if (arg != param_type) return false;
                    candidate.level_sequence().Add(LevelSequence::Level::Exact);
                }
                
                // Non-Reference Param
                else {
                    auto arg_unwrap = arg->ReferenceUnwrap();

                    // Exact: i32 -> i32
                    if (arg == param_type) {
                        candidate.level_sequence().Add(LevelSequence::Exact);
                    }

                    // Deref: i32& -> i32
                    else if (arg_unwrap == param_type) {
                        candidate.level_sequence().Add(LevelSequence::Deref);
                    }

                    // EqBase: range[=i32=] -> range
                    else if (arg_unwrap->Is(param_type->name())) {
                        candidate.level_sequence().Add(LevelSequence::EqBase);
                    }

                    // Cast
                    else if (arg_unwrap->casts().contains(param_type)) {
                        // Cast After Deref: i32& -> f64
                        if (arg->kind() == Type::Kind::Reference) {
                            candidate.level_sequence().Add(LevelSequence::CastAfterDeref);
                        }

                        // Cast: i32 -> f64
                        else {
                            candidate.level_sequence().Add(LevelSequence::Cast);
                        }
                    }

                    else return false;
                }
            }

            return true;
        };

        // Fixed Params
        if (args_type.size() < params_type_fix_.size()) return {};
        for (size_t i = 0; i < params_type_fix_.size(); i++) {
            auto param_type = params_type_fix_[i];
            auto arg_type   = args_type[i];
            if (!LevelSequenceUpdate(param_type, arg_type, candidate)) return std::nullopt;
        }

        // Variable Params
        if (!params_type_var_ && args_type.size() > params_type_fix_.size()) return std::nullopt;
        for (size_t i = params_type_fix_.size(); i < args_type.size(); i++) {
            auto param_type = *params_type_var_;
            auto arg_type   = args_type[i];
            if (!LevelSequenceUpdate(param_type, arg_type, candidate)) return std::nullopt;
        }

        return candidate;
    }

    bool        FnOverload::IsCallerMatch(Type* type) const {
        if (!caller_type_ || !type) return false;
        return caller_type_->BasicTypeGet() == type->BasicTypeGet();
    }

    // Fn

    const FnOverload* Fn::OverloadLookup(const FnOverload& overload, std::optional<Loc> loc) const {
        auto lookup = OverloadLookupTry(overload);
        if (!lookup) {
            throw LogErr(LogStage::Sema, std::format(
                "undefined overload {} of function '{}'",
                overload.ParamsPrint(), name_
            ), loc);
        }
        return lookup;
    }
    
    const FnOverload* Fn::OverloadLookup(const std::vector<Type*>& args_type, std::optional<Loc> loc) {
        if (auto lookup = OverloadLookupTry(args_type)) {
            if (*lookup) return *lookup;
            else {
                throw LogErr(LogStage::Sema, std::format(
                    "ambiguous overload {} of function '{}'",
                    FnOverload(nullptr, args_type).ParamsPrint(), name_
                ), loc);
            }
        }

        throw LogErr(LogStage::Sema, std::format(
            "undefined overload {} of function '{}'",
            FnOverload(nullptr, args_type).ParamsPrint(), name_
        ), loc);
    }
    
    const FnOverload* Fn::OverloadLookup(Type* caller_type, const std::vector<Type*>& args_type, std::optional<Loc> loc) {
        if (auto lookup = OverloadLookupTry(args_type, caller_type)) {
            if (*lookup) return *lookup;
            else {
                throw LogErr(LogStage::Sema, std::format(
                    "ambiguous overload {} of method '{}'",
                    FnOverload(nullptr, args_type).ParamsPrint(), name_
                ), loc);
            }
        }

        throw LogErr(LogStage::Sema, std::format(
            "undefined overload {} of method '{}'",
            FnOverload(nullptr, args_type).ParamsPrint(), name_
        ), loc);
    }

    const FnOverload* Fn::OverloadLookupTry(const FnOverload& overload) const {
        for (auto& o : overloads_) {
            if (o->IsOverloadEqual(overload)) return o.get();
        }
        return nullptr;
    }

    std::optional<const FnOverload*>
                      Fn::OverloadLookupTry(const std::vector<Type*>& args_type, Type* caller_type)
    {
        std::vector<FnOverload::LevelCandidate> candidates = {};
        for (auto& o : overloads_) {
            if (caller_type && !o->IsCallerMatch(caller_type)) continue;
            if (auto candidate = o->OverloadCandidateGet(args_type)) {
                candidates.emplace_back(std::move(*candidate));
            }
        }
        if (candidates.empty())     return std::nullopt;
        if (candidates.size() == 1) return candidates[0].overload();

        // Best
        for (size_t i = 0; i < candidates.size(); i++) {
            bool is_best = true;
            for (size_t j = 0; j < candidates.size(); j++) {
                if (i == j) continue;
                if (!(candidates[i].level_sequence() > candidates[j].level_sequence())) {
                    is_best = false;
                    break;
                }
            }
            if (is_best) return candidates[i].overload();
        }

        return nullptr;
    }

    const FnOverload* Fn::OverloadAdd(std::string_view name, const FnOverload& overload) {
        if (auto lookup = OverloadLookupTry(overload)) return lookup;

        auto add = overloads_.emplace_back(std::make_unique<FnOverload>(overload)).get();
        add->NameSet(name);
        return add;
    }

    // FnScope

    const FnOverload* FnScope::Add(std::string_view name, const FnOverload& overload, std::optional<Loc> loc) {
        std::string name_owned(name);
        auto&       fn           = *scope_.GetOrCreate(name_owned, Fn(name_owned));
        auto        overload_add = overload;

        if (constructor_owner_ && overload_add.return_type() != constructor_owner_) {
            throw LogErr(LogStage::Sema, std::format(
                "constructor of '{}' must return '{}'",
                constructor_owner_->name(), constructor_owner_->name()
            ), loc);
        }

        if (owner_) overload_add.CallerSet(owner_);
        return fn.OverloadAdd(name_owned, overload_add);
    }
}
