
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include "llvm/IR/Function.h"

#include "common/defs/ast.hpp"
#include "xcompiler/defs/fn.hpp"

namespace xcompiler {
    
    // FnImplTable

    void    FnImplTable::Add(const std::string& name, const sema::FnOverload* overload, std::unique_ptr<FnImpl>&& impl) {
        if (!table_.try_emplace(overload, std::move(impl)).second) {
            throw LogErr(LogStage::Xcompiler, std::format(
                "redefinition implementation of function '{}', overload is {}",
                name, overload->ParamsPrint()
            ));
        }
    }

    FnImpl* FnImplTable::LookupTry(const sema::FnOverload* overload) {
        auto it = table_.find(overload);
        return it == table_.end() ? nullptr : it->second.get();
    }

    FnImpl* FnImplTable::Lookup(const sema::FnOverload* overload) {
        auto impl_lookup = LookupTry(overload);
        if (!impl_lookup) throw LogErr(LogStage::Xcompiler, std::format(
            "undefined implementation of function '{}', overload it attempts to obtain is {}",
            overload->name(), overload->ParamsPrint()
        ));
        return impl_lookup;
    }

    // LlvmFnTable

    void            LlvmFnTable::Add(const FnExpr* node, llvm::Function* fn) {
        table_[node] = fn;
    }

    llvm::Function* LlvmFnTable::Lookup(const FnExpr* node) {
        return table_.at(node);
    }
}
