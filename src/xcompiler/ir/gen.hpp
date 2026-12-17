
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Constants.h"

#include "common/defs/ast.hpp"
#include "sema/defs/type.hpp"
#include "xcompiler/defs/var.hpp"

namespace xcompiler {

    class IRGen {
    private:
        class  LlvmCore {
        public:
            llvm::LLVMContext             context_;
            std::unique_ptr<llvm::Module> module_;
            llvm::IRBuilder<>             builder_;

            LlvmCore(std::string_view module_name)
            :   context_(),
                module_(std::make_unique<llvm::Module>(module_name, context_)),
                builder_(context_)
            {}
        };

        struct State {
            // Function

            llvm::Function* fn_               = nullptr;
            sema::Type*     fn_return_type_   = nullptr;

            // Loop Structure
            struct LoopNextBlock {
                llvm::BasicBlock* continue_            = nullptr;
                llvm::BasicBlock* break_               = nullptr;
                size_t            release_scope_depth_ = 0;
            };
            
            std::vector<LoopNextBlock> loop_nextblocks_ = {};

            // Release
            struct ReleaseSlot {
                llvm::Value* slot = nullptr;
                sema::Type*  type = nullptr;
            };

            std::vector<std::vector<ReleaseSlot>> release_var_scopes_ = {};
            std::vector<std::vector<ReleaseSlot>> release_val_scopes_ = {};
        };
    
    private:
        LlvmCore    llvmcore_;
        State       state_;
        SlotScope   slot_scope_;
        LlvmFnTable llvm_fn_table_;

        // Module
        std::string module_name_full_ = "";

        // Struct

        std::unordered_map<sema::StructType*, llvm::StructType*> struct_types_ = {};
        std::unordered_map<sema::TupleType*, llvm::StructType*>  tuple_types_  = {};

        // Module Constant

        std::unordered_map<const DeclExpr*, llvm::Constant*> module_constant_values_   = {};
        std::unordered_set<const DeclExpr*>                  module_constant_visiting_ = {};

    private:
        // Declare
        void Declare(FnExpr& node);
        void Declare(StructDeclExpr& node);
        void Declare(EnumDeclExpr& node);

        void Declare(Program& node);

        // Process

        llvm::Value* Process(BlockExpr& node, const std::function<void()>& on_scope_ready = nullptr);
        llvm::Value* Process(DeclExpr& node);
        llvm::Value* Process(IdExpr& node);
        llvm::Value* Process(RefExpr& node);
        llvm::Value* Process(OperExpr& node);
        llvm::Value* Process(RangeExpr& node);
        llvm::Value* Process(ArrayLitExpr& node);
        llvm::Value* Process(FnExpr& node);
        llvm::Value* Process(FnCallExpr& node);
        llvm::Value* Process(MethodCallExpr& node);
        llvm::Value* Process(StructDeclExpr& node);
        llvm::Value* Process(StructLitExpr& node);
        llvm::Value* Process(FieldAccessExpr& node);
        llvm::Value* Process(EnumDeclExpr& node);
        llvm::Value* Process(TupleLitExpr& node);
        llvm::Value* Process(PathExpr& node);

        llvm::Value* Process(NumConst& node);
        llvm::Value* Process(BoolConst& node);
        llvm::Value* Process(CharConst& node);
        llvm::Value* Process(StringConst& node);

        llvm::Value* Process(ExprStmt& node);
        llvm::Value* Process(AssignStmt& node);
        llvm::Value* Process(CondStmt& node);
        llvm::Value* Process(MatchStmt& node);
        llvm::Value* Process(LoopSignalStmt& node);
        llvm::Value* Process(ReturnSignalStmt& node);
        llvm::Value* Process(ForStmt& node);
        llvm::Value* Process(WhileStmt& node);

        llvm::Value* Process(Program& node);

    public:
        IRGen(std::string_view module_name)
        :   llvmcore_(module_name) {}

        llvm::LLVMContext& llvm_context() { return llvmcore_.context_; }
        llvm::Module*      llvm_module()  { return llvmcore_.module_.get(); }
        llvm::IRBuilder<>& llvm_builder() { return llvmcore_.builder_; }

    public:
        // Utility

        // └─ Type

        llvm::Type*       LlvmType(sema::Type* type);
        llvm::StructType* StructTypeGet(sema::StructType* type);
        llvm::StructType* TupleTypeGet(sema::TupleType* type);

        // └─ IR

        llvm::AllocaInst* SlotCreate(llvm::Type* type, const std::string& name);
        llvm::BasicBlock* BlockCreate(const std::string& name, llvm::Function* fn);     // create basic block
        void              BlockTermCreate(llvm::BasicBlock* term);
        void              BlockTermCreate(std::function<void()> callback);
        bool              HasBlockTerm();
        void              ReleaseEmit(size_t target_depth);
        llvm::Value*      StructTypeValCreate(llvm::Type* type, llvm::ArrayRef<llvm::Value*> fields);

        // └─ Module Constant

        llvm::Constant*   ModuleConstantValueGet(const DeclExpr* node);
        llvm::Constant*   ModuleConstantEval(Expr& node, sema::Type* expected);
        llvm::Constant*   ModuleConstantCast(llvm::Constant* value, sema::Type* from, sema::Type* to);

        // └─ Expr

        llvm::Value*      IdAddrGet(IdExpr& node);                                      // get address from idexpr
        llvm::Value*      ExprValGet(Expr& node);                                       // get value from expr

        llvm::Value*      ValCopy(Expr& node);                                          // get copied value from expr
        llvm::Value*      ValBorrow(llvm::Value* val, sema::Type* type);                // allocate slot for value, borrow it
        llvm::Value*      ValOwn(llvm::Value* val, sema::Type* type);                   // allocate slot for value, own it and register
        
        Arg               ArgRefMake(llvm::Value* val, sema::Type* type);               // wrap value as ref arg
        llvm::Value*      ArgValGet(const Arg& arg);                                    // get value from arg
        llvm::Value*      ArgAddrGet(const Arg& arg);                                   // get address from arg

        // Module

        void ModuleSet(const std::string& name_full) { module_name_full_ = name_full; }

        // Declare

        void Declare(AstNode& node) {
            switch (node.type_) {
                case AstNode::Type::FnExpr:         Declare((FnExpr&)node);         return;
                case AstNode::Type::StructDeclExpr: Declare((StructDeclExpr&)node); return;
                case AstNode::Type::EnumDeclExpr:   Declare((EnumDeclExpr&)node);   return;

                case AstNode::Type::Program:        Declare((Program&)node);        return;

                default: return;
            }
        }

        // Process

        llvm::Value* Process(AstNode& node) {
            switch (node.type_) {
                case AstNode::Type::BlockExpr:          return Process((BlockExpr&)node);
                case AstNode::Type::DeclExpr:           return Process((DeclExpr&)node);
                case AstNode::Type::IdExpr:             return Process((IdExpr&)node);
                case AstNode::Type::RefExpr:            return Process((RefExpr&)node);
                case AstNode::Type::OperExpr:           return Process((OperExpr&)node);
                case AstNode::Type::RangeExpr:          return Process((RangeExpr&)node);
                case AstNode::Type::ArrayLitExpr:       return Process((ArrayLitExpr&)node);
                case AstNode::Type::FnExpr:             return Process((FnExpr&)node);
                case AstNode::Type::FnCallExpr:         return Process((FnCallExpr&)node);
                case AstNode::Type::MethodCallExpr:     return Process((MethodCallExpr&)node);
                case AstNode::Type::StructDeclExpr:     return Process((StructDeclExpr&)node);
                case AstNode::Type::StructLitExpr:      return Process((StructLitExpr&)node);
                case AstNode::Type::FieldAccessExpr:    return Process((FieldAccessExpr&)node);
                case AstNode::Type::EnumDeclExpr:       return Process((EnumDeclExpr&)node);
                case AstNode::Type::TupleLitExpr:       return Process((TupleLitExpr&)node);
                case AstNode::Type::PathExpr:           return Process((PathExpr&)node);
                
                case AstNode::Type::NumConst:           return Process((NumConst&)node);
                case AstNode::Type::BoolConst:          return Process((BoolConst&)node);
                case AstNode::Type::CharConst:          return Process((CharConst&)node);
                case AstNode::Type::StringConst:        return Process((StringConst&)node);
                
                case AstNode::Type::ExprStmt:           return Process((ExprStmt&)node);
                case AstNode::Type::AssignStmt:         return Process((AssignStmt&)node);
                case AstNode::Type::CondStmt:           return Process((CondStmt&)node);
                case AstNode::Type::MatchStmt:          return Process((MatchStmt&)node);
                case AstNode::Type::LoopSignalStmt:     return Process((LoopSignalStmt&)node);
                case AstNode::Type::ReturnSignalStmt:   return Process((ReturnSignalStmt&)node);
                case AstNode::Type::ForStmt:            return Process((ForStmt&)node);
                case AstNode::Type::WhileStmt:          return Process((WhileStmt&)node);

                case AstNode::Type::Program:            return Process((Program&)node);

                default: return nullptr;
            }
        }
    };
}
