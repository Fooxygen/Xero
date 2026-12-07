
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/defs/type.hpp"

namespace sema {

    // TypeTable

    void  TypeTable::Init() {

        auto none_          = TypeTable::Set(BasicType("none"));
        auto bool_          = TypeTable::Set(BasicType("bool"));
        auto i32_           = TypeTable::Set(BasicType("i32"));
        auto i64_           = TypeTable::Set(BasicType("i64"));
        auto f32_           = TypeTable::Set(BasicType("f32"));
        auto f64_           = TypeTable::Set(BasicType("f64"));
        auto char_          = TypeTable::Set(BasicType("char"));
        auto string_        = TypeTable::Set(BasicType("string"));
        auto stringview_    = TypeTable::Set(BasicType("stringview"));
        auto array_         = TypeTable::Set(BasicType("array", 1));
        {
            array_->params_binding().emplace_back(new BindingType("array.T"));
        }
        auto arrayview_     = TypeTable::Set(BasicType("arrayview", 1));
        {
            arrayview_->params_binding().emplace_back(new BindingType("arrayview.T"));
        }
        auto range_         = TypeTable::Set(BasicType("range", 1));

        // @make
        {
            bool_->constructor_table().Add("@make",         FnOverload(bool_));
            i32_->constructor_table().Add("@make",          FnOverload(i32_));
            i64_->constructor_table().Add("@make",          FnOverload(i64_));
            f32_->constructor_table().Add("@make",          FnOverload(f32_));
            f64_->constructor_table().Add("@make",          FnOverload(f64_));
            char_->constructor_table().Add("@make",         FnOverload(char_));
            string_->constructor_table().Add("@make",       FnOverload(string_));
            stringview_->constructor_table().Add("@make",   FnOverload(stringview_));
            array_->constructor_table().Add("@make",        FnOverload(array_));
            arrayview_->constructor_table().Add("@make",    FnOverload(arrayview_));
        }

        // @cast
        {
            i32_->method_table().Add("@cast",           FnOverload(i64_, {}, std::nullopt, FnModifier::Cast));
            i32_->method_table().Add("@cast",           FnOverload(f32_, {}, std::nullopt, FnModifier::CastLossy));
            i32_->method_table().Add("@cast",           FnOverload(f64_, {}, std::nullopt, FnModifier::Cast));
            
            i64_->method_table().Add("@cast",           FnOverload(i32_, {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add("@cast",           FnOverload(f32_, {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add("@cast",           FnOverload(f64_, {}, std::nullopt, FnModifier::CastLossy));
            
            f32_->method_table().Add("@cast",           FnOverload(i32_, {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add("@cast",           FnOverload(i64_, {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add("@cast",           FnOverload(f64_, {}, std::nullopt, FnModifier::Cast));
            
            f64_->method_table().Add("@cast",           FnOverload(f32_, {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add("@cast",           FnOverload(i32_, {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add("@cast",           FnOverload(i64_, {}, std::nullopt, FnModifier::CastLossy));
            
            char_->method_table().Add("@cast",          FnOverload(string_, {}, std::nullopt, FnModifier::Cast));
            
            stringview_->method_table().Add("@cast",    FnOverload(string_, {}, std::nullopt, FnModifier::Cast));
            
            arrayview_->method_table().Add("@cast",     FnOverload(
                ParametricTypeGet(array_, { arrayview_->params_binding()[0] }), {}, std::nullopt, FnModifier::Cast
            ));

            TypeTable::CastRecompute();
        }

        // @copy
        {
            bool_->method_table().Add("@copy",          FnOverload(bool_));
            i32_->method_table().Add("@copy",           FnOverload(i32_));
            i64_->method_table().Add("@copy",           FnOverload(i64_));
            f32_->method_table().Add("@copy",           FnOverload(f32_));
            f64_->method_table().Add("@copy",           FnOverload(f64_));
            char_->method_table().Add("@copy",          FnOverload(char_));
            string_->method_table().Add("@copy",        FnOverload(string_));
            stringview_->method_table().Add("@copy",    FnOverload(stringview_));
            array_->method_table().Add("@copy",         FnOverload(ParametricTypeGet(array_, { array_->params_binding()[0] })));
            arrayview_->method_table().Add("@copy",     FnOverload(arrayview_));
            range_->method_table().Add("@copy",         FnOverload(range_));
        }

        // @release
        {
            bool_->method_table().Add("@release",       FnOverload(none_));
            i32_->method_table().Add("@release",        FnOverload(none_));
            i64_->method_table().Add("@release",        FnOverload(none_));
            f32_->method_table().Add("@release",        FnOverload(none_));
            f64_->method_table().Add("@release",        FnOverload(none_));
            char_->method_table().Add("@release",       FnOverload(none_));
            string_->method_table().Add("@release",     FnOverload(none_));
            stringview_->method_table().Add("@release", FnOverload(none_));
            array_->method_table().Add("@release",      FnOverload(none_));
            arrayview_->method_table().Add("@release",  FnOverload(none_));
            range_->method_table().Add("@release",      FnOverload(none_));
        }

        // @assign
        {
            stringview_->method_table().Add("@assign",  FnOverload(none_, { char_ }));
            stringview_->method_table().Add("@assign",  FnOverload(none_, { stringview_ }));
            stringview_->method_table().Add("@assign",  FnOverload(none_, { string_ }));
            arrayview_->method_table().Add("@assign",   FnOverload(none_, { ParametricTypeGet(array_,     { arrayview_->params_binding()[0] }) }));
            arrayview_->method_table().Add("@assign",   FnOverload(none_, { ParametricTypeGet(arrayview_, { arrayview_->params_binding()[0] }) }));
            arrayview_->method_table().Add("@assign",   FnOverload(none_, { arrayview_->params_binding()[0] }));
        }

        // Other
        {
            // bool
            {
                bool_->method_table().Add("@print", FnOverload(none_));
                bool_->method_table().Add("@eq",    FnOverload(bool_, { bool_ }));
                bool_->method_table().Add("@neq",   FnOverload(bool_, { bool_ }));
                bool_->method_table().Add("@and",   FnOverload(bool_, { bool_ }));
                bool_->method_table().Add("@or",    FnOverload(bool_, { bool_ }));
                bool_->method_table().Add("@not",   FnOverload(bool_));
            }

            // i32
            {
                i32_->method_table().Add("@print",  FnOverload(none_));
                i32_->method_table().Add("@plus",   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add("@minus",  FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add("@star",   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add("@slash",  FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add("@neg",    FnOverload(i32_));
                i32_->method_table().Add("@modt",   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add("@modf",   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add("@gt",     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add("@lt",     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add("@ge",     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add("@le",     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add("@eq",     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add("@neq",    FnOverload(bool_, { i32_ }));
            }

            // i64
            {
                i64_->method_table().Add("@print",  FnOverload(none_));
                i64_->method_table().Add("@plus",   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add("@minus",  FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add("@star",   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add("@slash",  FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add("@neg",    FnOverload(i64_));
                i64_->method_table().Add("@modt",   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add("@modf",   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add("@gt",     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add("@lt",     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add("@ge",     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add("@le",     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add("@eq",     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add("@neq",    FnOverload(bool_, { i64_ }));
            }

            // f32
            {
                f32_->method_table().Add("@print",  FnOverload(none_));
                f32_->method_table().Add("@plus",   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add("@minus",  FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add("@star",   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add("@slash",  FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add("@neg",    FnOverload(f32_));
                f32_->method_table().Add("@modt",   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add("@modf",   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add("@gt",     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add("@lt",     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add("@ge",     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add("@le",     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add("@eq",     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add("@neq",    FnOverload(bool_, { f32_ }));
            }

            // f64
            {
                f64_->method_table().Add("@print",  FnOverload(none_));
                f64_->method_table().Add("@plus",   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add("@minus",  FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add("@star",   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add("@slash",  FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add("@neg",    FnOverload(f64_));
                f64_->method_table().Add("@modt",   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add("@modf",   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add("@gt",     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add("@lt",     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add("@ge",     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add("@le",     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add("@eq",     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add("@neq",    FnOverload(bool_, { f64_ }));
            }

            // char
            {
                char_->method_table().Add("@print", FnOverload(none_));
                char_->method_table().Add("@gt",    FnOverload(bool_, { char_ }));
                char_->method_table().Add("@lt",    FnOverload(bool_, { char_ }));
                char_->method_table().Add("@ge",    FnOverload(bool_, { char_ }));
                char_->method_table().Add("@le",    FnOverload(bool_, { char_ }));
                char_->method_table().Add("@eq",    FnOverload(bool_, { char_ }));
                char_->method_table().Add("@neq",   FnOverload(bool_, { char_ }));
            }
            
            // string
            {
                string_->method_table().Add("@print",   FnOverload(none_));
                string_->method_table().Add("@pick",    FnOverload(ReferenceTypeGet(char_), { i64_ }));
                string_->method_table().Add("@pick",    FnOverload(stringview_, { range_ }));
                string_->method_table().Add("@plus",    FnOverload(string_, { string_ }));
                string_->method_table().Add("@neg",     FnOverload(string_));
                string_->method_table().Add("@gt",      FnOverload(bool_, { string_ }));
                string_->method_table().Add("@lt",      FnOverload(bool_, { string_ }));
                string_->method_table().Add("@ge",      FnOverload(bool_, { string_ }));
                string_->method_table().Add("@le",      FnOverload(bool_, { string_ }));
                string_->method_table().Add("@eq",      FnOverload(bool_, { string_ }));
                string_->method_table().Add("@neq",     FnOverload(bool_, { string_ }));
                string_->method_table().Add("len",      FnOverload(i64_));
                string_->method_table().Add("clear",    FnOverload(none_));
            }

            // stringview
            {
                stringview_->method_table().Add("@print",   FnOverload(none_));
                stringview_->method_table().Add("@pick",    FnOverload(ReferenceTypeGet(char_), { i64_ }));
                stringview_->method_table().Add("@pick",    FnOverload(stringview_, { range_ }));
                stringview_->method_table().Add("@neg",     FnOverload(string_));
                stringview_->method_table().Add("@gt",      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add("@lt",      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add("@ge",      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add("@le",      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add("@eq",      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add("@neq",     FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add("len",      FnOverload(i64_));
            }
            
            // array
            {
                auto T = array_->params_binding()[0];

                array_->method_table().Add("@print",        FnOverload(none_));
                array_->method_table().Add("@pick",         FnOverload(ReferenceTypeGet(T), { i64_ }));
                array_->method_table().Add("@pick",         FnOverload(ParametricTypeGet(arrayview_, { T }), { range_ }));
                array_->method_table().Add("@neg",          FnOverload(ParametricTypeGet(array_, { T })));
                array_->method_table().Add("@plus",         FnOverload(ParametricTypeGet(array_, { T }), { ParametricTypeGet(array_, { T }) }));
                array_->method_table().Add("len",           FnOverload(i64_));
                array_->method_table().Add("clear",         FnOverload(none_));
                array_->method_table().Add("insert",        FnOverload(none_, { i64_, T }));
                array_->method_table().Add("remove",        FnOverload(none_, { i64_ }));
                array_->method_table().Add("push_front",    FnOverload(none_, { T }));
                array_->method_table().Add("pop_front",     FnOverload(none_));
                array_->method_table().Add("push_back",     FnOverload(none_, { T }));
                array_->method_table().Add("pop_back",      FnOverload(none_));
            }

            // arrayview
            {
                auto T = arrayview_->params_binding()[0];

                arrayview_->method_table().Add("@print",    FnOverload(none_));
                arrayview_->method_table().Add("@pick",     FnOverload(ReferenceTypeGet(T), { i64_ }));
                arrayview_->method_table().Add("@pick",     FnOverload(ParametricTypeGet(arrayview_, { T }), { range_ }));
                arrayview_->method_table().Add("@neg",      FnOverload(ParametricTypeGet(array_, { T })));
                arrayview_->method_table().Add("len",       FnOverload(i64_));
            }

            // range
            {
                range_->method_table().Add("@print", FnOverload(none_));
            }
        }
    }
}
