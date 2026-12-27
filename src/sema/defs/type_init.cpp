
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
            bool_->constructor_table().Add(type_protocol::kMake,        FnOverload(bool_));
            i32_->constructor_table().Add(type_protocol::kMake,         FnOverload(i32_));
            i64_->constructor_table().Add(type_protocol::kMake,         FnOverload(i64_));
            f32_->constructor_table().Add(type_protocol::kMake,         FnOverload(f32_));
            f64_->constructor_table().Add(type_protocol::kMake,         FnOverload(f64_));
            byte_->constructor_table().Add(type_protocol::kMake,        FnOverload(byte_));
            char_->constructor_table().Add(type_protocol::kMake,        FnOverload(char_));
            string_->constructor_table().Add(type_protocol::kMake,      FnOverload(string_));
            stringview_->constructor_table().Add(type_protocol::kMake,  FnOverload(stringview_));
            array_->constructor_table().Add(type_protocol::kMake,       FnOverload(array_));
            arrayview_->constructor_table().Add(type_protocol::kMake,   FnOverload(arrayview_));
            mem_->constructor_table().Add(type_protocol::kMake,         FnOverload(mem_));
            mem_->constructor_table().Add(type_protocol::kMake,         FnOverload(mem_, { i64_ }));
        }

        // @cast
        {
            byte_->method_table().Add(type_protocol::kCast,         FnOverload(i32_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::kCast,         FnOverload(i64_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::kCast,         FnOverload(f32_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::kCast,         FnOverload(f64_,    {}, std::nullopt, FnModifier::Cast));
            byte_->method_table().Add(type_protocol::kCast,         FnOverload(char_,   {}, std::nullopt, FnModifier::CastLossy));

            i32_->method_table().Add(type_protocol::kCast,          FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            i32_->method_table().Add(type_protocol::kCast,          FnOverload(i64_,    {}, std::nullopt, FnModifier::Cast));
            i32_->method_table().Add(type_protocol::kCast,          FnOverload(f32_,    {}, std::nullopt, FnModifier::CastLossy));
            i32_->method_table().Add(type_protocol::kCast,          FnOverload(f64_,    {}, std::nullopt, FnModifier::Cast));
            
            i64_->method_table().Add(type_protocol::kCast,          FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add(type_protocol::kCast,          FnOverload(i32_,    {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add(type_protocol::kCast,          FnOverload(f32_,    {}, std::nullopt, FnModifier::CastLossy));
            i64_->method_table().Add(type_protocol::kCast,          FnOverload(f64_,    {}, std::nullopt, FnModifier::CastLossy));
            
            f32_->method_table().Add(type_protocol::kCast,          FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add(type_protocol::kCast,          FnOverload(i32_,    {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add(type_protocol::kCast,          FnOverload(i64_,    {}, std::nullopt, FnModifier::CastLossy));
            f32_->method_table().Add(type_protocol::kCast,          FnOverload(f64_,    {}, std::nullopt, FnModifier::Cast));
            
            f64_->method_table().Add(type_protocol::kCast,          FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add(type_protocol::kCast,          FnOverload(f32_,    {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add(type_protocol::kCast,          FnOverload(i32_,    {}, std::nullopt, FnModifier::CastLossy));
            f64_->method_table().Add(type_protocol::kCast,          FnOverload(i64_,    {}, std::nullopt, FnModifier::CastLossy));
            
            char_->method_table().Add(type_protocol::kCast,         FnOverload(byte_,   {}, std::nullopt, FnModifier::CastLossy));
            char_->method_table().Add(type_protocol::kCast,         FnOverload(string_, {}, std::nullopt, FnModifier::Cast));
            
            stringview_->method_table().Add(type_protocol::kCast,   FnOverload(string_, {}, std::nullopt, FnModifier::Cast));
            
            arrayview_->method_table().Add(type_protocol::kCast,    FnOverload(
                ParametricTypeGet(array_, { arrayview_->params_binding()[0].get() }), {}, std::nullopt, FnModifier::Cast
            ));

            TypeTable::CastRecompute();
        }

        // @copy
        {
            bool_->method_table().Add(type_protocol::kCopy,         FnOverload(bool_));
            byte_->method_table().Add(type_protocol::kCopy,         FnOverload(byte_));
            i32_->method_table().Add(type_protocol::kCopy,          FnOverload(i32_));
            i64_->method_table().Add(type_protocol::kCopy,          FnOverload(i64_));
            f32_->method_table().Add(type_protocol::kCopy,          FnOverload(f32_));
            f64_->method_table().Add(type_protocol::kCopy,          FnOverload(f64_));
            char_->method_table().Add(type_protocol::kCopy,         FnOverload(char_));
            string_->method_table().Add(type_protocol::kCopy,       FnOverload(string_));
            stringview_->method_table().Add(type_protocol::kCopy,   FnOverload(stringview_));
            array_->method_table().Add(type_protocol::kCopy,        FnOverload(ParametricTypeGet(array_, { array_->params_binding()[0].get() })));
            arrayview_->method_table().Add(type_protocol::kCopy,    FnOverload(arrayview_));
            range_->method_table().Add(type_protocol::kCopy,        FnOverload(range_));
            mem_->method_table().Add(type_protocol::kCopy,          FnOverload(mem_));
            memview_->method_table().Add(type_protocol::kCopy,      FnOverload(memview_));
        }

        // @release
        {
            for (auto* type : {
                bool_, byte_, i32_, i64_, f32_, f64_,
                char_, string_, stringview_, array_, arrayview_, range_,
                mem_, memview_
            }) {
                type->method_table().Add(type_protocol::kRelease, FnOverload(none_));
            }
        }

        // @assign
        {
            stringview_->method_table().Add(type_protocol::kAssign, FnOverload(none_, { char_ }));
            stringview_->method_table().Add(type_protocol::kAssign, FnOverload(none_, { stringview_ }));
            stringview_->method_table().Add(type_protocol::kAssign, FnOverload(none_, { string_ }));
            arrayview_->method_table().Add(type_protocol::kAssign,  FnOverload(none_, { ParametricTypeGet(array_,     { arrayview_->params_binding()[0].get() }) }));
            arrayview_->method_table().Add(type_protocol::kAssign,  FnOverload(none_, { ParametricTypeGet(arrayview_, { arrayview_->params_binding()[0].get() }) }));
            arrayview_->method_table().Add(type_protocol::kAssign,  FnOverload(none_, { arrayview_->params_binding()[0].get() }));
        }

        // Other
        {
            // bool
            {
                bool_->method_table().Add(type_protocol::kPrint,    FnOverload(none_));
                bool_->method_table().Add(type_protocol::kEq,       FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::kNeq,      FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::kAnd,      FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::kOr,       FnOverload(bool_, { bool_ }));
                bool_->method_table().Add(type_protocol::kNot,      FnOverload(bool_));
            }

            // byte
            {
                byte_->method_table().Add(type_protocol::kPrint,    FnOverload(none_));
                byte_->method_table().Add(type_protocol::kPlus,     FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kMinus,    FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kStar,     FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kSlash,    FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kModt,     FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kModf,     FnOverload(byte_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kGt,       FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kLt,       FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kGe,       FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kLe,       FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kEq,       FnOverload(bool_,  { byte_ }));
                byte_->method_table().Add(type_protocol::kNeq,      FnOverload(bool_,  { byte_ }));
            }

            // i32
            {
                i32_->method_table().Add(type_protocol::kPrint,     FnOverload(none_));
                i32_->method_table().Add(type_protocol::kPlus,      FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::kMinus,     FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::kStar,      FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::kSlash,     FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::kNeg,       FnOverload(i32_));
                i32_->method_table().Add(type_protocol::kModt,      FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::kModf,      FnOverload(i32_,  { i32_ }));
                i32_->method_table().Add(type_protocol::kGt,        FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::kLt,        FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::kGe,        FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::kLe,        FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::kEq,        FnOverload(bool_, { i32_ }));
                i32_->method_table().Add(type_protocol::kNeq,       FnOverload(bool_, { i32_ }));
            }

            // i64
            {
                i64_->method_table().Add(type_protocol::kPrint,     FnOverload(none_));
                i64_->method_table().Add(type_protocol::kPlus,      FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::kMinus,     FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::kStar,      FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::kSlash,     FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::kNeg,       FnOverload(i64_));
                i64_->method_table().Add(type_protocol::kModt,      FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::kModf,      FnOverload(i64_,  { i64_ }));
                i64_->method_table().Add(type_protocol::kGt,        FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::kLt,        FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::kGe,        FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::kLe,        FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::kEq,        FnOverload(bool_, { i64_ }));
                i64_->method_table().Add(type_protocol::kNeq,       FnOverload(bool_, { i64_ }));
            }

            // f32
            {
                f32_->method_table().Add(type_protocol::kPrint,     FnOverload(none_));
                f32_->method_table().Add(type_protocol::kPlus,      FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::kMinus,     FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::kStar,      FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::kSlash,     FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::kNeg,       FnOverload(f32_));
                f32_->method_table().Add(type_protocol::kModt,      FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::kModf,      FnOverload(f32_,  { f32_ }));
                f32_->method_table().Add(type_protocol::kGt,        FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::kLt,        FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::kGe,        FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::kLe,        FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::kEq,        FnOverload(bool_, { f32_ }));
                f32_->method_table().Add(type_protocol::kNeq,       FnOverload(bool_, { f32_ }));
            }

            // f64
            {
                f64_->method_table().Add(type_protocol::kPrint,     FnOverload(none_));
                f64_->method_table().Add(type_protocol::kPlus,      FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::kMinus,     FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::kStar,      FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::kSlash,     FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::kNeg,       FnOverload(f64_));
                f64_->method_table().Add(type_protocol::kModt,      FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::kModf,      FnOverload(f64_,  { f64_ }));
                f64_->method_table().Add(type_protocol::kGt,        FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::kLt,        FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::kGe,        FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::kLe,        FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::kEq,        FnOverload(bool_, { f64_ }));
                f64_->method_table().Add(type_protocol::kNeq,       FnOverload(bool_, { f64_ }));
            }

            // char
            {
                char_->method_table().Add(type_protocol::kPrint,    FnOverload(none_));
                char_->method_table().Add(type_protocol::kGt,       FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::kLt,       FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::kGe,       FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::kLe,       FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::kEq,       FnOverload(bool_, { char_ }));
                char_->method_table().Add(type_protocol::kNeq,      FnOverload(bool_, { char_ }));
            }

            // string
            {
                string_->method_table().Add(type_protocol::kPrint,  FnOverload(none_));
                string_->method_table().Add(type_protocol::kPick,   FnOverload(ReferenceTypeGet(char_), { i64_ }));
                string_->method_table().Add(type_protocol::kPick,   FnOverload(stringview_, { range_ }));
                string_->method_table().Add(type_protocol::kPlus,   FnOverload(string_, { string_ }));
                string_->method_table().Add(type_protocol::kPlus,   FnOverload(string_, { char_ }));
                string_->method_table().Add(type_protocol::kNeg,    FnOverload(string_));
                string_->method_table().Add(type_protocol::kGt,     FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::kLt,     FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::kGe,     FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::kLe,     FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::kEq,     FnOverload(bool_, { string_ }));
                string_->method_table().Add(type_protocol::kNeq,    FnOverload(bool_, { string_ }));
               
                string_->method_table().Add("len",   FnOverload(i64_));
                string_->method_table().Add("clear", FnOverload(none_));
            }

            // stringview
            {
                stringview_->method_table().Add(type_protocol::kPrint,  FnOverload(none_));
                stringview_->method_table().Add(type_protocol::kPick,   FnOverload(ReferenceTypeGet(char_), { i64_ }));
                stringview_->method_table().Add(type_protocol::kPick,   FnOverload(stringview_, { range_ }));
                stringview_->method_table().Add(type_protocol::kNeg,    FnOverload(string_));
                stringview_->method_table().Add(type_protocol::kGt,     FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::kLt,     FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::kGe,     FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::kLe,     FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::kEq,     FnOverload(bool_, { stringview_ }));
                stringview_->method_table().Add(type_protocol::kNeq,    FnOverload(bool_, { stringview_ }));
                
                stringview_->method_table().Add("len", FnOverload(i64_));
            }

            // array
            {
                auto T = array_->params_binding()[0].get();

                array_->method_table().Add(type_protocol::kPrint,   FnOverload(none_));
                array_->method_table().Add(type_protocol::kPick,    FnOverload(ReferenceTypeGet(T), { i64_ }));
                array_->method_table().Add(type_protocol::kPick,    FnOverload(ParametricTypeGet(arrayview_, { T }), { range_ }));
                array_->method_table().Add(type_protocol::kNeg,     FnOverload(ParametricTypeGet(array_, { T })));
                array_->method_table().Add(type_protocol::kPlus,    FnOverload(ParametricTypeGet(array_, { T }), { ParametricTypeGet(array_, { T }) }));
                
                array_->method_table().Add("len",        FnOverload(i64_));
                array_->method_table().Add("clear",      FnOverload(none_));
                array_->method_table().Add("insert",     FnOverload(none_, { i64_, T }));
                array_->method_table().Add("remove",     FnOverload(none_, { i64_ }));
                array_->method_table().Add("push_front", FnOverload(none_, { T }));
                array_->method_table().Add("pop_front",  FnOverload(none_));
                array_->method_table().Add("push_back",  FnOverload(none_, { T }));
                array_->method_table().Add("pop_back",   FnOverload(none_));
            }

            // arrayview
            {
                auto T = arrayview_->params_binding()[0].get();

                arrayview_->method_table().Add(type_protocol::kPrint,   FnOverload(none_));
                arrayview_->method_table().Add(type_protocol::kPick,    FnOverload(ReferenceTypeGet(T), { i64_ }));
                arrayview_->method_table().Add(type_protocol::kPick,    FnOverload(ParametricTypeGet(arrayview_, { T }), { range_ }));
                arrayview_->method_table().Add(type_protocol::kNeg,     FnOverload(ParametricTypeGet(array_, { T })));
                
                arrayview_->method_table().Add("len", FnOverload(i64_));
            }

            // range
            {
                range_->method_table().Add(type_protocol::kPrint, FnOverload(none_));
            }

            // mem
            {
                mem_->method_table().Add(type_protocol::kPick, FnOverload(ReferenceTypeGet(byte_), { i64_ }));

                mem_->method_table().Add("alloc",    FnOverload(none_, { i64_ }));
                mem_->method_table().Add("capacity", FnOverload(i64_));
                mem_->method_table().Add("slice",    FnOverload(memview_, { i64_, i64_ }));
                mem_->method_table().Add("view",     FnOverload(memview_));
            }

            // memview
            {
                memview_->method_table().Add(type_protocol::kPick, FnOverload(ReferenceTypeGet(byte_), { i64_ }));

                memview_->method_table().Add("len",   FnOverload(i64_));
                memview_->method_table().Add("slice", FnOverload(memview_, { i64_, i64_ }));
            }
        }
    }
}
