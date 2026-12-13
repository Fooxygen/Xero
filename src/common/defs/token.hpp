
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#pragma once

#include <iostream>
#include <string>

#include "common/terminal.hpp"
#include "common/log.hpp"
#include "common/utils/format.hpp"
#include "common/defs/loc.hpp"

class Token {
public:
    enum class Type {
        Undefined,

        // Unsemantic

        // └─ Punctuation
        Unsemantic,         //  base ------
        Colon,              //  :
        Semicolon,          //  ;
        LParen,             //  (
        RParen,             //  )
        LBrace,             //  {
        RBrace,             //  }
        LBkt,               //  [
        RBkt,               //  ]
        LEBkt,              //  [=
        REBkt,              //  =]
        Dot,                //  .
        DotDot,             //  ..
        DotDotEq,           //  ..=
        Comma,              //  ,
        Arrow,              //  ->
        FatArrow,           //  =>
        Amper,              //  &
        ColonColon,         //  ::
        ColonAssign,        //  :=

        // Semantic

        // └─ Literal
        Semantic,           //  base ------
        Id,                 //  identity
        Number,             //  integer, float
        Char,               //  char
        String,             //  string

        // └─ Arith Operator
        ArithOper,          //  base ------
        Plus,               //  +
        Minus,              //  -
        Star,               //  *
        Slash,              //  /
        ModT,               //  %
        ModF,               //  %%

        // └─ Relation Operator
        RelationOper,       //  base ------
        Gt,                 //  >
        Lt,                 //  <
        Ge,                 //  >=
        Le,                 //  <=
        Eq,                 //  ==
        Neq,                //  !=

        // └─ Logical Operator
        LogicalOper,        //  base ------
        And,                //  &&
        Or,                 //  ||
        Not,                //  !

        // └─ Assign Operator
        AssignOper,         //  base ------
        Assign,             //  =
        PlusAssign,         //  +=
        MinusAssign,        //  -=
        StarAssign,         //  *=
        SlashAssign,        //  /=
        ModTAssign,         //  %=
        ModFAssign,         //  %%=

        // └─ Keyword
        Keyword,            //  base ------
        Use,                //  use
        As,                 //  as
        True,               //  true
        False,              //  false
        If,                 //  if
        Elif,               //  else if
        Else,               //  else
        Match,              //  match
        In,                 //  in
        For,                //  for
        While,              //  while
        Break,              //  break
        Continue,           //  continue
        Return,             //  return
        Fn,                 //  fn
        Struct,             //  struct
        Enum,               //  enum
        Const,              //  const
    };

public:
    Type        type_   = Type::Undefined;
    std::string lexeme_ = "";
    Loc         loc_;

public:
    Token() {}
    Token(Type type, const std::string& lexeme, Loc loc)
    :   type_(type), lexeme_(lexeme), loc_(loc) {}

public:
    static std::string TypeName(Type type) {
        using enum Type;
        switch (type) {
            case Colon:         return "Colon";
            case Semicolon:     return "Semicolon";
            case LParen:        return "LParen";
            case RParen:        return "RParen";
            case LBrace:        return "LBrace";
            case RBrace:        return "RBrace";
            case LBkt:          return "LBkt";
            case RBkt:          return "RBkt";
            case LEBkt:         return "LEBkt";
            case REBkt:         return "REBkt";
            case Dot:           return "Dot";
            case DotDot:        return "DotDot";
            case DotDotEq:      return "DotDotEq";
            case Comma:         return "Comma";
            case Arrow:         return "Arrow";
            case FatArrow:      return "FatArrow";
            case Amper:         return "Amper";
            case ColonColon:    return "ColonColon";
            case ColonAssign:   return "ColonAssign";
            case Unsemantic:    return "Unsemantic";

            case Id:            return "Id";
            case Number:        return "Number";
            case Char:          return "Char";
            case String:        return "String";
            case Semantic:      return "Semantic";

            case Plus:          return "Plus";
            case Minus:         return "Minus";
            case Star:          return "Star";
            case Slash:         return "Slash";
            case ModT:          return "ModT";
            case ModF:          return "ModF";
            case ArithOper:     return "ArithOper";

            case Gt:            return "Gt";
            case Ge:            return "Ge";
            case Lt:            return "Lt";
            case Le:            return "Le";
            case Eq:            return "Eq";
            case Neq:           return "Neq";
            case RelationOper:  return "RelationOper";

            case Not:           return "Not";
            case And:           return "And";
            case Or:            return "Or";
            case LogicalOper:   return "LogicalOper";

            case Assign:        return "Assign";
            case PlusAssign:    return "PlusAssign";
            case MinusAssign:   return "MinusAssign";
            case StarAssign:    return "StarAssign";
            case SlashAssign:   return "SlashAssign";
            case ModTAssign:    return "ModTAssign";
            case ModFAssign:    return "ModFAssign";
            case AssignOper:    return "AssignOper";

            case Use:           return "use";
            case As:            return "as";
            case True:          return "true";
            case False:         return "false";
            case If:            return "if";
            case Elif:          return "elif";
            case Else:          return "else";
            case Match:         return "match";
            case In:            return "in";
            case For:           return "for";
            case While:         return "while";
            case Break:         return "break";
            case Continue:      return "continue";
            case Return:        return "return";
            case Fn:            return "fn";
            case Struct:        return "struct";
            case Enum:          return "enum";
            case Const:         return "const";
            case Keyword:       return "Keyword";

            case Undefined:     return "Undefined";
        }
        std::unreachable();
    }

    static Type        BaseTypeGet(Type type) {
        using enum Type;
        switch (type) {
            case Colon:
            case Semicolon:
            case LParen:
            case RParen:
            case LBrace:
            case RBrace:
            case LBkt:
            case RBkt:
            case LEBkt:
            case REBkt:
            case Dot:
            case DotDot:
            case DotDotEq:
            case Comma:
            case Arrow:
            case FatArrow:
            case Amper:
            case ColonColon:
            case ColonAssign:
                return Unsemantic;

            case Id:
            case Number:
            case Char:
            case String:
                return Semantic;

            case Plus:
            case Minus:
            case Star:
            case Slash:
            case ModT:
            case ModF:
                return ArithOper;

            case Gt:
            case Ge:
            case Lt:
            case Le:
            case Eq:
            case Neq:
                return RelationOper;

            case Not:
            case And:
            case Or:
                return LogicalOper;

            case Assign:
            case PlusAssign:
            case MinusAssign:
            case StarAssign:
            case SlashAssign:
            case ModTAssign:
            case ModFAssign:
                return AssignOper;

            case Use:
            case As:
            case True:
            case False:
            case If:
            case Elif:
            case Else:
            case Match:
            case In:
            case For:
            case While:
            case Break:
            case Continue:
            case Return:
            case Fn:
            case Struct:
            case Enum:
            case Const:
                return Keyword;

            case Unsemantic:
            case Semantic:
            case ArithOper:
            case RelationOper:
            case LogicalOper:
            case AssignOper:
            case Keyword:
            case Undefined:
                return Undefined;
        }
        std::unreachable();
    }

    static bool        IsTypeCompatible(Type expected, Type actual) {
        if (expected == Type::Undefined ||
            actual   == Type::Undefined) return false;
        if (expected == actual) return true;
        return IsTypeCompatible(expected, BaseTypeGet(actual));
    }

public:
    void MetaPrint() {
        HighlightPrint(
            std::format("[{}:{}]\t", loc_.line(), loc_.col()),
            Highlight::Cyan
        );
        HighlightPrint(
            TypeName(type_),
            Highlight::Orange
        );
        HighlightPrint(
            std::format("({})", format::ContainedEscapePrint(lexeme_)),
            Highlight::Default
        );
        std::cerr << std::endl;
    }
};
