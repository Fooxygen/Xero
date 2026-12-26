
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/defs/const.hpp"
#include "sema/defs/type.hpp"

namespace sema {

    // TypeTable

    void  TypeTable::Init() {
        none_       = TypeTable::BasicTypeSet("none");
        bool_       = TypeTable::BasicTypeSet("bool");
        byte_       = TypeTable::BasicTypeSet("byte");
        i32_        = TypeTable::BasicTypeSet("i32");
        i64_        = TypeTable::BasicTypeSet("i64");
        f32_        = TypeTable::BasicTypeSet("f32");
        f64_        = TypeTable::BasicTypeSet("f64");
        char_       = TypeTable::BasicTypeSet("char");
        string_     = TypeTable::BasicTypeSet("string");
        stringview_ = TypeTable::BasicTypeSet("stringview");
        array_      = TypeTable::BasicTypeSet("array",     { "array.T" });
        arrayview_  = TypeTable::BasicTypeSet("arrayview", { "arrayview.T" });
        range_      = TypeTable::BasicTypeSet("range",     { "range.T" });
        mem_        = TypeTable::BasicTypeSet("mem");
        memview_    = TypeTable::BasicTypeSet("memview");

        // @make
        {
            bool_->constructor_table().Add(type_protocol::Make,         FnOverload(bool_));
            i32_->constructor_table().Add(type_protocol::Make,          FnOverload(i32_));
            i64_->constructor_table().Add(type_protocol::Make,          FnOverload(i64_));
            f32_->constructor_table().Add(type_protocol::Make,          FnOverload(f32_));
            f64_->constructor_table().Add(type_protocol::Make,          FnOverload(f64_));
            byte_->constructor_table().Add(type_protocol::Make,         FnOverload(byte_));
            char_->constructor_table().Add(type_protocol::Make,         FnOverload(char_));
            string_->constructor_table().Add(type_protocol::Make,       FnOverload(string_));
            stringview_->constructor_table().Add(type_protocol::Make,   FnOverload(stringview_));
            array_->constructor_table().Add(type_protocol::Make,        FnOverload(array_));
            arrayview_->constructor_table().Add(type_protocol::Make,    FnOverload(arrayview_));
            mem_->constructor_table().Add(type_protocol::Make,          FnOverload(mem_));
            mem_->constructor_table().Add(type_protocol::Make,          FnOverload(mem_, { i64_ }));
        }

        // @cast
        {
            byte_->method_table().Add(type_protocol::Cast,          FnOverload(i32_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::Cast,          FnOverload(i64_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::Cast,          FnOverload(f32_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::Cast,          FnOverload(f64_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::Cast,          FnOverload(char_,   {}, std::nullopt, FnModifier::CastLossy));

            i32_->method_table().Add(type_protocol::Cast,           FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            i32_->method_table().Add(type_protocol::Cast,           FnOverload(i64_,    {}, std::nullopt, FnModifier::Cast));
            i32_->method_table().Add(type_protocol::Cast,           FnOverload(f32_,    {}, std::nullopt, FnModifier::CastLossy));
            i32_->method_table().Add(type_protocol::Cast,           FnOverload(f64_,    {}, std::nullopt, FnModifier::Cast));
            
            i64_->method_table().Add(type_protocol::Cast,           FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add(type_protocol::Cast,           FnOverload(i32_,    {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add(type_protocol::Cast,           FnOverload(f32_,    {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add(type_protocol::Cast,           FnOverload(f64_,    {}, std::nullopt, FnModifier::CastLossy));
            
            f32_->method_table().Add(type_protocol::Cast,           FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add(type_protocol::Cast,           FnOverload(i32_,    {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add(type_protocol::Cast,           FnOverload(i64_,    {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add(type_protocol::Cast,           FnOverload(f64_,    {}, std::nullopt, FnModifier::Cast));
            
            f64_->method_table().Add(type_protocol::Cast,           FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add(type_protocol::Cast,           FnOverload(f32_,    {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add(type_protocol::Cast,           FnOverload(i32_,    {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add(type_protocol::Cast,           FnOverload(i64_,    {}, std::nullopt, FnModifier::CastLossy));
            
            char_->method_table().Add(type_protocol::Cast,          FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            char_->method_table().Add(type_protocol::Cast,          FnOverload(string_, {}, std::nullopt, FnModifier::Cast));
            
            stringview_->method_table().Add(type_protocol::Cast,    FnOverload(string_, {}, std::nullopt, FnModifier::Cast));
            
            arrayview_->method_table().Add(type_protocol::Cast,     FnOverload(
                ParametricTypeGet(array_, { arrayview_->params_binding()[0].get() }), {}, std::nullopt, FnModifier::Cast
            ));

            TypeTable::CastRecompute();
        }

        // @copy
        {
            bool_->method_table().Add(type_protocol::Copy,          FnOverload(bool_));
            byte_->method_table().Add(type_protocol::Copy,          FnOverload(byte_));
            i32_->method_table().Add(type_protocol::Copy,           FnOverload(i32_));
            i64_->method_table().Add(type_protocol::Copy,           FnOverload(i64_));
            f32_->method_table().Add(type_protocol::Copy,           FnOverload(f32_));
            f64_->method_table().Add(type_protocol::Copy,           FnOverload(f64_));
            char_->method_table().Add(type_protocol::Copy,          FnOverload(char_));
            string_->method_table().Add(type_protocol::Copy,        FnOverload(string_));
            stringview_->method_table().Add(type_protocol::Copy,    FnOverload(stringview_));
            array_->method_table().Add(type_protocol::Copy,         FnOverload(ParametricTypeGet(array_, { array_->params_binding()[0].get() })));
            arrayview_->method_table().Add(type_protocol::Copy,     FnOverload(arrayview_));
            range_->method_table().Add(type_protocol::Copy,         FnOverload(range_));
            mem_->method_table().Add(type_protocol::Copy,           FnOverload(mem_));
            memview_->method_table().Add(type_protocol::Copy,       FnOverload(memview_));
        }

        // @release
        {
            bool_->method_table().Add(type_protocol::Release,       FnOverload(none_));
            byte_->method_table().Add(type_protocol::Release,       FnOverload(none_));
            i32_->method_table().Add(type_protocol::Release,        FnOverload(none_));
            i64_->method_table().Add(type_protocol::Release,        FnOverload(none_));
            f32_->method_table().Add(type_protocol::Release,        FnOverload(none_));
            f64_->method_table().Add(type_protocol::Release,        FnOverload(none_));
            char_->method_table().Add(type_protocol::Release,       FnOverload(none_));
            string_->method_table().Add(type_protocol::Release,     FnOverload(none_));
            stringview_->method_table().Add(type_protocol::Release, FnOverload(none_));
            array_->method_table().Add(type_protocol::Release,      FnOverload(none_));
            arrayview_->method_table().Add(type_protocol::Release,  FnOverload(none_));
            range_->method_table().Add(type_protocol::Release,      FnOverload(none_));
            mem_->method_table().Add(type_protocol::Release,        FnOverload(none_));
            memview_->method_table().Add(type_protocol::Release,    FnOverload(none_));
        }

        // @assign
        {
            stringview_->method_table().Add(type_protocol::Assign,  FnOverload(none_, { char_ }));
            stringview_->method_table().Add(type_protocol::Assign,  FnOverload(none_, { stringview_ }));
            stringview_->method_table().Add(type_protocol::Assign,  FnOverload(none_, { string_ }));
            arrayview_->method_table().Add(type_protocol::Assign,   FnOverload(none_, { ParametricTypeGet(array_,     { arrayview_->params_binding()[0].get() }) }));
            arrayview_->method_table().Add(type_protocol::Assign,   FnOverload(none_, { ParametricTypeGet(arrayview_, { arrayview_->params_binding()[0].get() }) }));
            arrayview_->method_table().Add(type_protocol::Assign,   FnOverload(none_, { arrayview_->params_binding()[0].get() }));
        }

        // Other
        {
            // bool
            {
                bool_->method_table().Add(type_protocol::Print, FnOverload(none_));
                bool_->method_table().Add(type_protocol::Eq,    FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::Neq,   FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::And,   FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::Or,    FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::Not,   FnOverload(bool_));
            }

            // byte
            {
                byte_->method_table().Add(type_protocol::Print, FnOverload(none_));
                byte_->method_table().Add(type_protocol::Plus,  FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Minus, FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Star,  FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Slash, FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Modt,  FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Modf,  FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Gt,    FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Lt,    FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Ge,    FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Le,    FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Eq,    FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::Neq,   FnOverload(bool_,  { byte_ }));
            }

            // i32
            {
                i32_->method_table().Add(type_protocol::Print,  FnOverload(none_));
                i32_->method_table().Add(type_protocol::Plus,   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::Minus,  FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::Star,   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::Slash,  FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::Neg,    FnOverload(i32_));
                i32_->method_table().Add(type_protocol::Modt,   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::Modf,   FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::Gt,     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::Lt,     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::Ge,     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::Le,     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::Eq,     FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::Neq,    FnOverload(bool_, { i32_ }));
            }

            // i64
            {
                i64_->method_table().Add(type_protocol::Print,  FnOverload(none_));
                i64_->method_table().Add(type_protocol::Plus,   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::Minus,  FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::Star,   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::Slash,  FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::Neg,    FnOverload(i64_));
                i64_->method_table().Add(type_protocol::Modt,   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::Modf,   FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::Gt,     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::Lt,     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::Ge,     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::Le,     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::Eq,     FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::Neq,    FnOverload(bool_, { i64_ }));
            }

            // f32
            {
                f32_->method_table().Add(type_protocol::Print,  FnOverload(none_));
                f32_->method_table().Add(type_protocol::Plus,   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::Minus,  FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::Star,   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::Slash,  FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::Neg,    FnOverload(f32_));
                f32_->method_table().Add(type_protocol::Modt,   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::Modf,   FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::Gt,     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::Lt,     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::Ge,     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::Le,     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::Eq,     FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::Neq,    FnOverload(bool_, { f32_ }));
            }

            // f64
            {
                f64_->method_table().Add(type_protocol::Print,  FnOverload(none_));
                f64_->method_table().Add(type_protocol::Plus,   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::Minus,  FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::Star,   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::Slash,  FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::Neg,    FnOverload(f64_));
                f64_->method_table().Add(type_protocol::Modt,   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::Modf,   FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::Gt,     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::Lt,     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::Ge,     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::Le,     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::Eq,     FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::Neq,    FnOverload(bool_, { f64_ }));
            }

            // char
            {
                char_->method_table().Add(type_protocol::Print, FnOverload(none_));
                char_->method_table().Add(type_protocol::Gt,    FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::Lt,    FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::Ge,    FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::Le,    FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::Eq,    FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::Neq,   FnOverload(bool_, { char_ }));
            }

            // string
            {
                string_->method_table().Add(type_protocol::Print,   FnOverload(none_));
                string_->method_table().Add(type_protocol::Pick,    FnOverload(ReferenceTypeGet(char_), { i64_ }));
                string_->method_table().Add(type_protocol::Pick,    FnOverload(stringview_, { range_ }));
                string_->method_table().Add(type_protocol::Plus,    FnOverload(string_, { string_ }));
                string_->method_table().Add(type_protocol::Plus,    FnOverload(string_, { char_ }));
                string_->method_table().Add(type_protocol::Neg,     FnOverload(string_));
                string_->method_table().Add(type_protocol::Gt,      FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::Lt,      FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::Ge,      FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::Le,      FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::Eq,      FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::Neq,     FnOverload(bool_, { string_ }));
               
                string_->method_table().Add("len",                  FnOverload(i64_));
                string_->method_table().Add("clear",                FnOverload(none_));
            }

            // stringview
            {
                stringview_->method_table().Add(type_protocol::Print,   FnOverload(none_));
                stringview_->method_table().Add(type_protocol::Pick,    FnOverload(ReferenceTypeGet(char_), { i64_ }));
                stringview_->method_table().Add(type_protocol::Pick,    FnOverload(stringview_, { range_ }));
                stringview_->method_table().Add(type_protocol::Neg,     FnOverload(string_));
                stringview_->method_table().Add(type_protocol::Gt,      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::Lt,      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::Ge,      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::Le,      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::Eq,      FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::Neq,     FnOverload(bool_, { stringview_ }));
                
                stringview_->method_table().Add("len",                  FnOverload(i64_));
            }

            // array
            {
                auto T = array_->params_binding()[0].get();

                array_->method_table().Add(type_protocol::Print,        FnOverload(none_));
                array_->method_table().Add(type_protocol::Pick,         FnOverload(ReferenceTypeGet(T), { i64_ }));
                array_->method_table().Add(type_protocol::Pick,         FnOverload(ParametricTypeGet(arrayview_, { T }), { range_ }));
                array_->method_table().Add(type_protocol::Neg,          FnOverload(ParametricTypeGet(array_, { T })));
                array_->method_table().Add(type_protocol::Plus,         FnOverload(ParametricTypeGet(array_, { T }), { ParametricTypeGet(array_, { T }) }));
                
                array_->method_table().Add("len",                       FnOverload(i64_));
                array_->method_table().Add("clear",                     FnOverload(none_));
                array_->method_table().Add("insert",                    FnOverload(none_, { i64_, T }));
                array_->method_table().Add("remove",                    FnOverload(none_, { i64_ }));
                array_->method_table().Add("push_front",                FnOverload(none_, { T }));
                array_->method_table().Add("pop_front",                 FnOverload(none_));
                array_->method_table().Add("push_back",                 FnOverload(none_, { T }));
                array_->method_table().Add("pop_back",                  FnOverload(none_));
            }

            // arrayview
            {
                auto T = arrayview_->params_binding()[0].get();

                arrayview_->method_table().Add(type_protocol::Print,    FnOverload(none_));
                arrayview_->method_table().Add(type_protocol::Pick,     FnOverload(ReferenceTypeGet(T), { i64_ }));
                arrayview_->method_table().Add(type_protocol::Pick,     FnOverload(ParametricTypeGet(arrayview_, { T }), { range_ }));
                arrayview_->method_table().Add(type_protocol::Neg,      FnOverload(ParametricTypeGet(array_, { T })));
                
                arrayview_->method_table().Add("len",                   FnOverload(i64_));
            }

            // range
            {
                range_->method_table().Add(type_protocol::Print, FnOverload(none_));
            }

            // mem
            {
                mem_->method_table().Add(type_protocol::Pick,   FnOverload(ReferenceTypeGet(byte_), { i64_ }));

                mem_->method_table().Add("alloc",               FnOverload(none_, { i64_ }));
                mem_->method_table().Add("capacity",            FnOverload(i64_));
                mem_->method_table().Add("slice",               FnOverload(memview_, { i64_, i64_ }));
                mem_->method_table().Add("view",                FnOverload(memview_));
            }

            // memview
            {
                memview_->method_table().Add(type_protocol::Pick,   FnOverload(ReferenceTypeGet(byte_), { i64_ }));

                memview_->method_table().Add("len",                 FnOverload(i64_));
                memview_->method_table().Add("slice",               FnOverload(memview_, { i64_, i64_ }));
            }
        }
    }
}
