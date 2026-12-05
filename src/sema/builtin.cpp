
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "sema/analyzer/analyzer.hpp"

namespace sema {

    // Built-in Function

    void Analyzer::BuiltinFnRegister() {
        
        auto none_ = TypeTable::Lookup("none");
        auto f32_  = TypeTable::Lookup("f32");
        auto f64_  = TypeTable::Lookup("f64");

        // IO
        {
            fn_scope_.Add("print",   FnOverload(none_, {}, nullptr));
            fn_scope_.Add("println", FnOverload(none_, {}, nullptr));
        }

        // Math
        {
            fn_scope_.Add("__abs",   FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__abs",   FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__min",   FnOverload(f32_, { f32_, f32_ }));
            fn_scope_.Add("__min",   FnOverload(f64_, { f64_, f64_ }));

            fn_scope_.Add("__max",   FnOverload(f32_, { f32_, f32_ }));
            fn_scope_.Add("__max",   FnOverload(f64_, { f64_, f64_ }));

            fn_scope_.Add("__trunc", FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__trunc", FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__floor", FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__floor", FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__ceil",  FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__ceil",  FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__round", FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__round", FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__sqrt",  FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__sqrt",  FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__pow",   FnOverload(f32_, { f32_, f32_ }));
            fn_scope_.Add("__pow",   FnOverload(f64_, { f64_, f64_ }));

            fn_scope_.Add("__exp",   FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__exp",   FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__ln",    FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__ln",    FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__log2",  FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__log2",  FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__log10", FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__log10", FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__sin",   FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__sin",   FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__cos",   FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__cos",   FnOverload(f64_, { f64_ }));

            fn_scope_.Add("__tan",   FnOverload(f32_, { f32_ }));
            fn_scope_.Add("__tan",   FnOverload(f64_, { f64_ }));
        }
    }
}
