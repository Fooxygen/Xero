
//  Xero
//  Copyright (c) 2026 Fooxygen.
//  Licensed under the MIT License.

#include <utility>

#include "parser/parser.hpp"

namespace parser {

    void Parser::RulesInit() {

        // Utility

        static auto IsOperPriority     = [](TT a, TT b) {
            auto GroupGet = [](TT type) {
                switch (type) {
                    case TT::LBkt:
                    case TT::LParen:
                    case TT::Dot:
                    case TT::ColonColon:
                        return -1;

                    case TT::Star:
                    case TT::Slash:
                    case TT::ModF:
                    case TT::ModT:
                        return -2;

                    case TT::Plus:
                    case TT::Minus:
                        return -3;

                    case TT::Gt:
                    case TT::Ge:
                    case TT::Lt:
                    case TT::Le:
                    case TT::Eq:
                    case TT::Neq:
                    case TT::RelationOper:
                        return -4;

                    case TT::And:
                        return -5;

                    case TT::Or:
                        return -6;

                    default:
                        return -7;
                }
            };
            return GroupGet(a) > GroupGet(b);
        };

        static auto TokenType2OperType = [](TT token, bool is_unary) {
            switch (token) {
                case TT::Plus:          return OT::Plus;
                case TT::Minus:         return is_unary ? OT::Neg : OT::Minus;
                case TT::Star:          return OT::Star;
                case TT::Slash:         return OT::Slash;
                case TT::ModT:          return OT::ModT;
                case TT::ModF:          return OT::ModF;

                case TT::Gt:            return OT::Gt;
                case TT::Ge:            return OT::Ge;
                case TT::Lt:            return OT::Lt;
                case TT::Le:            return OT::Le;
                case TT::Eq:            return OT::Eq;
                case TT::Neq:           return OT::Neq;

                case TT::And:           return OT::And;
                case TT::Or:            return OT::Or;
                case TT::Not:           return OT::Not;

                case TT::PlusAssign:    return OT::Plus;
                case TT::MinusAssign:   return OT::Minus;
                case TT::StarAssign:    return OT::Star;
                case TT::SlashAssign:   return OT::Slash;
                case TT::ModTAssign:    return OT::ModT;
                case TT::ModFAssign:    return OT::ModF;

                default: std::unreachable();
            }
        };

        static auto PathGet            = [](std::unique_ptr<PathExpr> pathexpr) {
            Path path = {};
            for (auto& seg : pathexpr->segments_) {
                path.Add(seg->name_);
            }
            return path;
        };

        static auto Pack2BlockExpr     = [](ASTNODE stmt)
            -> std::unique_ptr<BlockExpr>
        {
            if (stmt->type_ == AT::BlockExpr) {
                return std::unique_ptr<BlockExpr>((BlockExpr*)stmt.release());
            }

            std::vector<ASTNODE> children;
            children.emplace_back(std::move(stmt));
            return std::make_unique<BlockExpr>(children);
        };

        static auto Pack2Exprs         = [](Parser& parser, size_t pos)
            -> std::unique_ptr<Exprs>
        {
            if (parser.IsOptPatternEmpty(pos)) {
                std::vector<std::unique_ptr<Expr>> empty;
                return std::make_unique<Exprs>(empty);
            }

            size_t mp = parser.move_positions_[pos - 1];
            if (parser.symbols_[parser.symbols_.size() - mp].type_astnode() == AT::Exprs)
                return parser.Move<Exprs>(pos);

            std::vector<std::unique_ptr<Expr>> exprs;
            exprs.emplace_back(parser.Move<Expr>(pos));
            return std::make_unique<Exprs>(exprs);
        };

        static auto Expr2TypeExpr      = [](std::unique_ptr<Expr> expr)
            -> std::unique_ptr<TypeExpr>
        {
            if (expr->type_ == AT::TypeExpr)
                return std::unique_ptr<TypeExpr>((TypeExpr*)expr.release());

            if (expr->type_ == AT::IdExpr)
                return std::make_unique<TypeExpr>(((IdExpr*)expr.get())->name_, nullptr, false);

            if (expr->type_ == AT::PathExpr)
                return std::make_unique<TypeExpr>(
                    PathGet(std::unique_ptr<PathExpr>((PathExpr*)expr.release())),
                    nullptr,
                    false
                );

            throw LogErr(LogStage::Parser, "tuple type element must be a type", expr->loc_);
        };

        static std::function<std::unique_ptr<Pattern>(std::unique_ptr<Expr>)>
                    Pack2Pattern       = [](std::unique_ptr<Expr> expr)
            -> std::unique_ptr<Pattern>
        {
            // Struct Pattern
            if (expr->type_ == AT::StructLitExpr) {
                auto& litexpr = (StructLitExpr&)*expr;

                // Fields
                std::vector<StructPattern::Field> fields = {};
                for (auto& child : litexpr.body_->children_) {
                    if (child->type_ == AT::FieldInitExpr) {
                        auto& field = (FieldInitExpr&)*child;

                        fields.emplace_back(StructPattern::Field{
                            field.id_->name_,
                            Pack2Pattern(std::move(field.value_)),
                            field.loc_
                        });
                    }
                    else {
                        Loc  loc   = child->loc_;
                        auto value = std::unique_ptr<Expr>((Expr*)child.release());

                        fields.emplace_back(StructPattern::Field{
                            "",
                            Pack2Pattern(std::move(value)),
                            loc
                        });
                    }
                }

                auto pattern = std::make_unique<StructPattern>(
                    std::move(litexpr.lit_type_),
                    std::move(fields)
                );
                pattern->loc_ = litexpr.loc_;
                return pattern;
            }

            // Const Pattern
            else {
                Loc loc = expr->loc_;
                auto pattern = std::make_unique<ConstPattern>(std::move(expr));
                pattern->loc_ = loc;
                return pattern;
            }
        };

        rules_.clear();

        // Exprs

        // └─ expr, expr -> exprs
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::Comma,
                    AT::Expr
                },
                [this](auto) -> ASTNODE {
                    std::vector<std::unique_ptr<Expr>> args;
                    args.emplace_back(Move<Expr>(1));
                    args.emplace_back(Move<Expr>(3));
                    return std::make_unique<Exprs>(args);
                },
                {}, {}, {},
                TTS_INIT{
                    TT::Comma,  TT::Semicolon, TT::RParen,
                    TT::RBkt, TT::REBkt, TT::RBrace,
                    TT::ColonAssign
                }
            );
        }
        // └─ exprs, expr -> exprs
        {
            RuleAdd(
                PATS_INIT{
                    AT::Exprs,
                    TT::Comma,
                    AT::Expr
                },
                [this](auto) -> ASTNODE {
                    auto exprs = Move<Exprs>(1);
                    auto expr  = Move<Expr>(3);
                    exprs->exprs_.emplace_back(std::move(expr));
                    return exprs;
                },
                {}, {}, {},
                TTS_INIT{
                    TT::Comma,  TT::Semicolon, TT::RParen,
                    TT::RBkt, TT::REBkt, TT::RBrace,
                    TT::ColonAssign
                }
            );
        }
        // └─ id :: id -> pathexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::ColonColon,
                    AT::IdExpr
                },
                [this](auto) -> ASTNODE {
                    std::vector<std::unique_ptr<IdExpr>> segments = {};
                    segments.emplace_back(Move<IdExpr>(1));
                    segments.emplace_back(Move<IdExpr>(3));
                    return std::make_unique<PathExpr>(segments);
                }
            );
        }
        // └─ pathexpr :: id -> pathexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::PathExpr,
                    TT::ColonColon,
                    AT::IdExpr
                },
                [this](auto) -> ASTNODE {
                    auto pathexpr = Move<PathExpr>(1);
                    pathexpr->segments_.emplace_back(Move<IdExpr>(3));
                    return pathexpr;
                }
            );
        }

        // Package and Module

        // └─ use id -> useexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Use,
                    AT::IdExpr
                },
                [this](auto) -> ASTNODE {
                    std::vector<std::unique_ptr<IdExpr>> segments = {};
                    segments.emplace_back(Move<IdExpr>(2));

                    auto pathexpr = std::make_unique<PathExpr>(segments);
                    auto alias    = std::unique_ptr<IdExpr>(nullptr);
                    return std::make_unique<UseExpr>(
                        std::move(pathexpr),
                        std::move(alias)
                    );
                },
                {}, {}, TTS_INIT{ TT::ColonColon }
            );
        }
        // └─ use pathexpr -> useexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Use,
                    AT::PathExpr
                },
                [this](auto) -> ASTNODE {
                    auto pathexpr = Move<PathExpr>(2);
                    auto alias    = std::unique_ptr<IdExpr>(nullptr);
                    return std::make_unique<UseExpr>(
                        std::move(pathexpr),
                        std::move(alias)
                    );
                },
                {}, {}, TTS_INIT{ TT::ColonColon }
            );
        }

        // Type, Declare and Assign

        // └─ id & -> typeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::Amper
                },
                [this](auto) {
                    return std::make_unique<TypeExpr>(
                        Move<IdExpr>(1)->name_,
                        nullptr,
                        true
                    );
                }
            );
        }
        // └─ id [= exprs =] -> typeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::LEBkt,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs }),
                    TT::REBkt
                },
                [this](auto) {
                    return std::make_unique<TypeExpr>(
                        Move<IdExpr>(1)->name_,
                        Pack2Exprs(*this, 3),
                        false
                    );
                },
                {}, {}, TTS_INIT{ TT::Amper }
            );
        }
        // └─ id [= exprs =] & -> typeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::LEBkt,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs }),
                    TT::REBkt,
                    TT::Amper
                },
                [this](auto) {
                    return std::make_unique<TypeExpr>(
                        Move<IdExpr>(1)->name_,
                        Pack2Exprs(*this, 3),
                        true
                    );
                }
            );
        }
        // └─ pathexpr & -> typeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::PathExpr,
                    TT::Amper
                },
                [this](auto) {
                    return std::make_unique<TypeExpr>(
                        PathGet(Move<PathExpr>(1)),
                        nullptr,
                        true
                    );
                }
            );
        }
        // └─ pathexpr [= exprs =] -> typeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::PathExpr,
                    TT::LEBkt,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs }),
                    TT::REBkt
                },
                [this](auto) {
                    return std::make_unique<TypeExpr>(
                        PathGet(Move<PathExpr>(1)),
                        Pack2Exprs(*this, 3),
                        false
                    );
                },
                {}, {}, TTS_INIT{ TT::Amper }
            );
        }
        // └─ pathexpr [= exprs =] & -> typeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::PathExpr,
                    TT::LEBkt,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs }),
                    TT::REBkt,
                    TT::Amper
                },
                [this](auto) {
                    return std::make_unique<TypeExpr>(
                        PathGet(Move<PathExpr>(1)),
                        Pack2Exprs(*this, 3),
                        true
                    );
                }
            );
        }
        // └─ .( exprs ) -> typeexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Dot,
                    TT::LParen,
                    AT::Exprs,
                    TT::RParen
                },
                [this](auto) {
                    auto exprs = Move<Exprs>(3);
                    std::vector<std::unique_ptr<TypeExpr>> tuple_types = {};
                    for (auto& expr : exprs->exprs_) {
                        tuple_types.emplace_back(Expr2TypeExpr(std::move(expr)));
                    }
                    if (tuple_types.size() < 2) {
                        throw LogErr(LogStage::Parser, "tuple type must have at least two elements", PatternLocGet(1));
                    }
                    return std::make_unique<TypeExpr>(std::move(tuple_types), false);
                }
            );
        }
        
        // └─ id: id -> declareexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::Colon,
                    AT::IdExpr
                },
                [this](auto) {
                    return std::make_unique<DeclExpr>(
                        Move<IdExpr>(1)->name_,
                        std::make_unique<TypeExpr>(
                            Move<IdExpr>(3)->name_,
                            nullptr,
                            false
                        ),
                        nullptr
                    );
                },
                {}, {},
                TTS_INIT{ TT::LEBkt, TT::Amper, TT::ColonColon }
            );
        }
        // └─ id: typeexpr -> declareexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::Colon,
                    AT::TypeExpr
                },
                [this](auto) {
                    return std::make_unique<DeclExpr>(
                        Move<IdExpr>(1)->name_,
                        Move<TypeExpr>(3),
                        nullptr
                    );
                }
            );
        }
        // └─ id: pathexpr -> declareexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::Colon,
                    AT::PathExpr
                },
                [this](auto) {
                    return std::make_unique<DeclExpr>(
                        Move<IdExpr>(1)->name_,
                        std::make_unique<TypeExpr>(
                            PathGet(Move<PathExpr>(3)),
                            nullptr,
                            false
                        ),
                        nullptr
                    );
                }
            );
        }
        // └─ id := expr -> declareexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::ColonAssign,
                    AT::Expr
                },
                [this](auto) {
                    return std::make_unique<DeclExpr>(
                        Move<IdExpr>(1)->name_,
                        nullptr,
                        Move<Expr>(3)
                    );
                },
                {}, {}, {},
                TTS_INIT{ TT::Semicolon }
            );
        }
        // └─ exprs := expr -> declareexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::Exprs,
                    TT::ColonAssign,
                    AT::Expr
                },
                [this](auto) {
                    auto exprs = Move<Exprs>(1);
                    std::vector<std::string> tuple_ids = {};
                    for (auto& e : exprs->exprs_) {
                        if (e->type_ != AT::IdExpr) {
                            throw LogErr(LogStage::Parser, "destructuring target must be an identifier", e->loc_);
                        }
                        tuple_ids.emplace_back(((IdExpr*)e.get())->name_);
                    }
                    
                    auto decl = std::make_unique<DeclExpr>(
                        "",
                        nullptr,
                        Move<Expr>(3)
                    );
                    decl->tuple_ids_ = std::move(tuple_ids);
                    return decl;
                },
                {}, {}, {},
                TTS_INIT{ TT::Semicolon }
            );
        }
        // └─ declareexpr = expr -> declareexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::DeclExpr,
                    TT::Assign,
                    AT::Expr
                },
                [this](auto) {
                    auto decl = Move<DeclExpr>(1);
                    return std::make_unique<DeclExpr>(
                        decl->id_,
                        std::move(decl->decl_type_),
                        Move<Expr>(3)
                    );
                },
                {}, {}, {},
                TTS_INIT{
                    TT::Semicolon, TT::Comma
                }
            );
        }
        // └─ const declareexpr ; -> declareexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Const,
                    AT::DeclExpr,
                    TT::Semicolon
                },
                [this](auto) {
                    auto decl = Move<DeclExpr>(2);
                    decl->modifier_ |= VarModifier::Const;
                    return decl;
                }
            );
        }

        // └─ expr assignoper expr; -> assignstmt
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    SymbolPattern({
                        TT::Assign,
                        TT::PlusAssign, TT::MinusAssign, TT::StarAssign, TT::SlashAssign,
                        TT::ModTAssign, TT::ModFAssign
                    }),
                    AT::Expr,
                    TT::Semicolon
                },
                [this](auto) {
                    auto token  = PatternTokenTypeGet(2);
                    auto target = Move<Expr>(1);
                    auto value  = Move<Expr>(3);

                    if (token == TT::Assign)
                        return std::make_unique<AssignStmt>(std::move(target), std::move(value));

                    auto lexpr = std::unique_ptr<Expr>((Expr*)(target->Clone().release()));
                    return std::make_unique<AssignStmt>(
                        std::move(target),
                        std::make_unique<OperExpr>(
                            TokenType2OperType(token, false),
                            std::move(lexpr),
                            std::move(value)
                        )
                    );
                }
            );
        }

        // Function and Method

        // └─ fieldaccessexpr(exprs?) -> methodcallexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::FieldAccessExpr,
                    TT::LParen,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs}),
                    TT::RParen
                },
                [this](auto) {
                    auto access = Move<FieldAccessExpr>(1);
                    return std::make_unique<MethodCallExpr>(
                        std::move(access->base_),
                        std::move(access->field_),
                        Pack2Exprs(*this, 3)
                    );
                }
            );
        }

        // └─ <id, pathexpr> (exprs?) -> fncallexpr
        {
            RuleAdd(
                PATS_INIT{
                    SymbolPattern({ AT::IdExpr, AT::PathExpr }),
                    TT::LParen,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs}),
                    TT::RParen
                },
                [this](auto) {
                    return std::make_unique<FnCallExpr>(
                        Move<Expr>(1),
                        Pack2Exprs(*this, 3)
                    );
                },
                PATS_INIT{ TT::Fn }
            );
        }

        // └─ fn id(exprs?) ->? <id, typeexpr, pathexpr>? blockexpr -> fnexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Fn,
                    AT::IdExpr,
                    TT::LParen,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs }),
                    TT::RParen,
                    SymbolPattern::Opt(TT::Arrow),
                    SymbolPattern::Opt({ AT::IdExpr, AT::TypeExpr, AT::PathExpr }),
                    AT::BlockExpr
                },
                [this](auto) -> ASTNODE {
                    // Params
                    auto params = Pack2Exprs(*this, 4);
                    for (auto& param : params->exprs_) {
                        if (param->type_ != AT::DeclExpr) {
                            throw LogErr(LogStage::Parser, std::format(
                                "parameter of function must be a declaration, not '{}'",
                                param->TypeName()
                            ), param->loc_);
                        }
                    }

                    // Return Type
                    bool has_arrow       = !IsOptPatternEmpty(6);
                    bool has_return_type = !IsOptPatternEmpty(7);
                    std::unique_ptr<TypeExpr> return_type = nullptr;

                    if (has_arrow && !has_return_type) {
                        throw LogErr(LogStage::Parser, "return type must follow '->'", PatternLocGet(6));
                    }
                    if (!has_arrow && has_return_type) {
                        throw LogErr(LogStage::Parser, "return type must follow '->'", PatternLocGet(7));
                    }

                    if (has_return_type) {
                        if      (IsPattern(7, AT::IdExpr)) {
                            return_type = std::make_unique<TypeExpr>(
                                Move<IdExpr>(7)->name_, nullptr, false
                            );
                        }
                        else if (IsPattern(7, AT::TypeExpr)) {
                            return_type = Move<TypeExpr>(7);
                        }
                        else if (IsPattern(7, AT::PathExpr)) {
                            return_type = std::make_unique<TypeExpr>(
                                PathGet(Move<PathExpr>(7)), nullptr, false
                            );
                        }
                    }

                    return std::make_unique<FnExpr>(
                        Move<IdExpr>(2)->name_,
                        std::move(return_type),
                        std::move(params),
                        Move<BlockExpr>(8)
                    );
                }
            );
        }

        // └─ return expr?; -> returnsignalstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::Return,
                    SymbolPattern::Opt(AT::Expr),
                    TT::Semicolon
                },
                [this](auto) {
                    return std::make_unique<ReturnSignalStmt>(
                        !IsOptPatternEmpty(2) ? Move<Expr>(2) : nullptr
                    );
                }
            );
        }

        // Struct and Field

        // └─ struct id blockexpr -> structdeclexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Struct,
                    AT::IdExpr,
                    AT::BlockExpr
                },
                [this](auto) {
                    auto name = Move<IdExpr>(2)->name_;
                    auto body = Move<BlockExpr>(3);

                    // Members
                    for (auto& member : body->children_) {
                        // Method
                        if (member->type_ == AT::FnExpr) continue;

                        // Field
                        if (member->type_ == AT::ExprStmt) {
                            auto& stmt = (ExprStmt&)*member;
                            if (stmt.expr_->type_ == AT::DeclExpr) continue;
                        }

                        // Field: missing semicolon
                        if (member->type_ == AT::DeclExpr) {
                            throw LogErr(LogStage::Parser, "struct field must end with ';'", member->loc_);
                        }

                        // Invalid
                        throw LogErr(LogStage::Parser, "invalid struct member", member->loc_);
                    }

                    return std::make_unique<StructDeclExpr>(
                        name,
                        std::move(body)
                    );
                }
            );
        }

        // └─ <id, pathexpr> blockexpr -> structlitexpr
        {
            RuleAdd(
                PATS_INIT{
                    SymbolPattern({ AT::IdExpr, AT::PathExpr }),
                    AT::BlockExpr
                },
                [this](auto) {
                    std::unique_ptr<TypeExpr> typeexpr = nullptr;

                    if (IsPattern(1, AT::IdExpr)) {
                        typeexpr = std::make_unique<TypeExpr>(
                            Move<IdExpr>(1)->name_, nullptr, false
                        );
                    }
                    else {
                        typeexpr = std::make_unique<TypeExpr>(
                            PathGet(Move<PathExpr>(1)), nullptr, false
                        );
                    }

                    // Fields
                    auto blockexpr = Move<BlockExpr>(2);
                    std::vector<ASTNODE> fields = {};
                    for (auto& child : blockexpr->children_) {
                        if (child->type_ == AT::Exprs) {
                            for (auto& expr : ((Exprs&)*child).exprs_) {
                                fields.emplace_back(std::move(expr));
                            }
                        }
                        else {
                            fields.emplace_back(std::move(child));
                        }
                    }
                    {
                        // Uniformity Check of Named or Unnamed Fields
                        bool   has_named     = false;
                        bool   has_unnamed   = false;
                        size_t first_named   = 0;
                        size_t first_unnamed = 0;

                        for (size_t i = 0; i < fields.size(); i++) {
                            if (fields[i]->type_ == AT::FieldInitExpr) {
                                if (!has_named) { has_named = true; first_named = i; }
                            }
                            else {
                                if (!has_unnamed) { has_unnamed = true; first_unnamed = i; }
                            }
                        }

                        // Only { x = 1, y = 1 } or { 1, 2 } can be used, not { x = 1, 2 }
                        if (has_named && has_unnamed) {
                            throw LogErr(LogStage::Parser,
                                "struct literal fields must be all named or all unnamed",
                                fields[has_unnamed > first_named ? first_unnamed : first_named]->loc_
                            );
                        }

                        // Unnamed Field
                        if (has_unnamed) {
                            for (auto& field : fields) {
                                auto value    = std::unique_ptr<Expr>((Expr*)field.release());
                                auto id       = std::make_unique<IdExpr>("");
                                auto initexpr = std::make_unique<FieldInitExpr>(
                                    std::move(id), std::move(value)
                                );
                                initexpr->loc_      = initexpr->value_->loc_;
                                initexpr->id_->loc_ = initexpr->value_->loc_;

                                field = std::move(initexpr);
                            }
                        }
                    }

                    blockexpr->children_ = std::move(fields);

                    return std::make_unique<StructLitExpr>(
                        std::move(typeexpr),
                        std::move(blockexpr)
                    );
                },
                PATS_INIT{ TT::Arrow, TT::Struct, TT::Enum }
            );
        }

        // └─ expr.id -> fieldaccessexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::Dot,
                    AT::IdExpr
                },
                [this](auto) {
                    return std::make_unique<FieldAccessExpr>(
                        Move<Expr>(1),
                        Move<IdExpr>(3)
                    );
                }
            );
        }

        // └─ id = expr -> fieldinitexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::IdExpr,
                    TT::Assign,
                    AT::Expr
                },
                [this](auto) {
                    return std::make_unique<FieldInitExpr>(
                        Move<IdExpr>(1),
                        Move<Expr>(3)
                    );
                },
                {}, {}, {}, TTS_INIT{ TT::Comma, TT::RBrace }
            );
        }

        // Enum

        // └─ enum id blockexpr -> enumdeclexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Enum,
                    AT::IdExpr,
                    AT::BlockExpr
                },
                [this](auto) {
                    auto name = Move<IdExpr>(2)->name_;
                    auto body = Move<BlockExpr>(3);

                    // Members
                    size_t variant_cnt = 0;

                    for (auto& member : body->children_) {
                        // Method
                        if (member->type_ == AT::FnExpr) continue;

                        // Variant
                        if (member->type_ == AT::ExprStmt) {
                            auto& stmt = (ExprStmt&)*member;
                            if (stmt.expr_->type_ == AT::IdExpr) {
                                variant_cnt++;
                                continue;
                            }
                        }

                        // Variant: missing semicolon
                        if (member->type_ == AT::IdExpr) {
                            throw LogErr(LogStage::Parser, "enum variant must end with ';'", member->loc_);
                        }

                        // Invalid
                        throw LogErr(LogStage::Parser, "invalid enum member", member->loc_);
                    }

                    // Variant: empty
                    if (variant_cnt == 0) {
                        throw LogErr(LogStage::Parser, std::format(
                            "enum '{}' must have at least one variant",
                            name
                        ), body->loc_);
                    }

                    return std::make_unique<EnumDeclExpr>(
                        name,
                        std::move(body)
                    );
                }
            );
        }

        // Expr

        // └─ &expr -> refexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Amper,
                    AT::Expr
                },
                [this](auto) -> ASTNODE {
                    return std::make_unique<RefExpr>(
                        Move<Expr>(2)
                    );
                }
            );
        }
        // └─ (expr) -> expr
        {
            RuleAdd(
                PATS_INIT{
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                },
                [this](auto) -> ASTNODE {
                    return Move<Expr>(2);
                },
                PATS_INIT{ TT::If, TT::Elif, TT::For, TT::While, TT::Match },
                {},
                TTS_INIT{ TT::LBrace, TT::Arrow }
            );
        }

        // Oper

        // └─ expr[expr]
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::LBkt,
                    AT::Expr,
                    TT::RBkt
                },
                [this](auto) {
                    return std::make_unique<OperExpr>(
                        OT::Pick,
                        Move<Expr>(1),
                        Move<Expr>(3)
                    );
                }
            );
        }

        // └─ Binary
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    SymbolPattern({
                        TT::Star, TT::Slash, TT::ModT, TT::ModF,
                        TT::Plus, TT::Minus,
                        TT::Gt,   TT::Ge,    TT::Lt,   TT::Le, TT::Eq, TT::Neq,
                        TT::And,  TT::Or
                    }),
                    AT::Expr
                },
                [this](TT token_next) -> ASTNODE {
                    auto tokentype = PatternTokenTypeGet(2);
                    if (IsOperPriority(token_next, tokentype)) return nullptr;

                    return std::make_unique<OperExpr>(
                        TokenType2OperType(tokentype, false),
                        Move<Expr>(1),
                        Move<Expr>(3)
                    );
                }
            );
        }

        // └─ Unary
        {
            RuleAdd(
                PATS_INIT{
                    SymbolPattern({ TT::Minus, TT::Not }),
                    AT::Expr
                },
                [this](auto) -> ASTNODE {
                    auto token_type = PatternTokenTypeGet(1);
                    auto oper       = Move<Expr>(2);

                    if (token_type == TT::Minus) {
                        if (auto* num = dynamic_cast<NumConst*>(oper.get());
                            num && !num->value_.contains(".") &&
                                   !num->value_.starts_with("-")
                        ) {
                            auto folded = std::make_unique<NumConst>("-" + num->value_);
                            folded->loc_ = num->loc_;
                            return ASTNODE(std::move(folded));
                        }
                    }

                    return std::make_unique<OperExpr>(
                        TokenType2OperType(token_type, true),
                        std::move(oper),
                        nullptr
                    );
                },
                PATS_INIT{ AT::Expr },
                {},
                TTS_INIT{ TT::Dot, TT::LBkt, TT::LParen, TT::ColonColon }
            );
        }

        // Array

        // └─ [exprs?] -> arraylitexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::LBkt,
                    SymbolPattern::Opt({ AT::Expr, AT::Exprs}),
                    TT::RBkt
                },
                [this](auto) {
                    return std::make_unique<ArrayLitExpr>(
                        Pack2Exprs(*this, 2)
                    );
                }
            );
        }

        // Tuple

        // └─ . blockexpr -> tuplelitexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Dot,
                    AT::BlockExpr
                },
                [this](auto) {
                    auto blockexpr = Move<BlockExpr>(2);
                    if (blockexpr->children_.size() != 1 || blockexpr->children_[0]->type_ != AT::Exprs) {
                        throw LogErr(LogStage::Parser,
                            "tuple literal must be comma-separated expressions", blockexpr->loc_
                        );
                    }
                    auto elems = std::unique_ptr<Exprs>((Exprs*)blockexpr->children_[0].release());
                    return std::make_unique<TupleLitExpr>(std::move(elems));
                }
            );
        }

        // Range

        // └─ expr..expr..expr -> rangeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::DotDot,
                    AT::Expr,
                    TT::DotDot,
                    AT::Expr,
                },
                [this](auto) -> ASTNODE {
                    return std::make_unique<RangeExpr>(
                        Move<Expr>(1),
                        Move<Expr>(5),
                        Move<Expr>(3),
                        false
                    );
                },
                {}, {},
                TTS_INIT{
                    TT::DotDot,
                    TT::DotDotEq,
                    TT::LBkt,
                    TT::LParen,
                    TT::Dot
                }
            );
        }
        // └─ expr..expr..=expr -> rangeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::DotDot,
                    AT::Expr,
                    TT::DotDotEq,
                    AT::Expr,
                },
                [this](auto) -> ASTNODE {
                    return std::make_unique<RangeExpr>(
                        Move<Expr>(1),
                        Move<Expr>(5),
                        Move<Expr>(3),
                        true
                    );
                },
                {}, {},
                TTS_INIT{
                    TT::DotDot,
                    TT::DotDotEq,
                    TT::LBkt,
                    TT::LParen,
                    TT::Dot
                }
            );
        }
        // └─ expr..expr -> rangeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::DotDot,
                    AT::Expr,
                },
                [this](auto) -> ASTNODE {
                    return std::make_unique<RangeExpr>(
                        Move<Expr>(1),
                        Move<Expr>(3),
                        nullptr,
                        false
                    );
                },
                {}, {},
                TTS_INIT{
                    TT::DotDot,
                    TT::DotDotEq,
                    TT::LBkt,
                    TT::LParen,
                    TT::Dot
                }
            );
        }
        // └─ expr..=expr -> rangeexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::DotDotEq,
                    AT::Expr,
                },
                [this](auto) -> ASTNODE {
                    return std::make_unique<RangeExpr>(
                        Move<Expr>(1),
                        Move<Expr>(3),
                        nullptr,
                        true
                    );
                },
                {}, {},
                TTS_INIT{
                    TT::DotDot,
                    TT::DotDotEq,
                    TT::LBkt,
                    TT::LParen,
                    TT::Dot
                }
            );
        }

        // Logic

        // └─ if (cond) body -> condstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::If,
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                    { AT::Stmt, AT::BlockExpr }
                },
                [this](auto) {
                    return std::make_unique<CondStmt>(
                        Move<Expr>(3),
                        Pack2BlockExpr(Move<AstNode>(5)),
                        nullptr
                    );
                },
                {}, {},
                TTS_INIT{ TT::Elif, TT::Else }
            );
        }
        // └─ if (cond1) body elif (cond2) body -> condstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::If,
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                    { AT::Stmt, AT::BlockExpr },
                    TT::Elif,
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                    { AT::Stmt, AT::BlockExpr }
                },
                [this](auto) {
                    // Rewrite 'elif (cond2)' as 'else { if (cond2) }'
                    auto next_children = std::vector<ASTNODE>{};
                    next_children.emplace_back(std::make_unique<CondStmt>(
                        Move<Expr>(8),
                        Pack2BlockExpr(Move<AstNode>(10)),
                        nullptr
                    ));
                    auto next = std::make_unique<CondStmt>(
                        nullptr,
                        std::make_unique<BlockExpr>(next_children),
                        nullptr
                    );

                    return std::make_unique<CondStmt>(
                        Move<Expr>(3),
                        Pack2BlockExpr(Move<AstNode>(5)),
                        std::move(next)
                    );
                }
            );
        }
        // └─ if (cond) body else body -> condstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::If,
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                    { AT::Stmt, AT::BlockExpr },
                    TT::Else,
                    { AT::Stmt, AT::BlockExpr }
                },
                [this](auto) {
                    return std::make_unique<CondStmt>(
                        Move<Expr>(3),
                        Pack2BlockExpr(Move<AstNode>(5)),
                        std::make_unique<CondStmt>(
                            nullptr,
                            Pack2BlockExpr(Move<AstNode>(7)),
                            nullptr
                        )
                    );
                }
            );
        }
        // └─ condstmt elif (cond) body -> condstmt
        {
            RuleAdd(
                PATS_INIT{
                    AT::CondStmt,
                    TT::Elif,
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                    { AT::Stmt, AT::BlockExpr }
                },
                [this](auto) {
                    auto  stmt = Move<CondStmt>(1);
                    auto* tail = stmt.get();
                    while (tail->next_) {
                        auto* else_stmt = tail->next_.get();
                        auto* else_body = else_stmt->then_.get();
                        tail = (CondStmt*)else_body->children_.back().get();
                    }

                    // Rewrite 'elif (cond2)' as 'else { if (cond2) }'
                    auto next_children = std::vector<ASTNODE>{};
                    next_children.emplace_back(std::make_unique<CondStmt>(
                        Move<Expr>(4),
                        Pack2BlockExpr(Move<AstNode>(6)),
                        nullptr
                    ));
                    auto next = std::make_unique<BlockExpr>(next_children);

                    tail->next_ = std::make_unique<CondStmt>(
                        nullptr,
                        std::move(next),
                        nullptr
                    );
                    return stmt;
                }
            );
        }
        // └─ condstmt else body -> condstmt
        {
            RuleAdd(
                PATS_INIT{
                    AT::CondStmt,
                    TT::Else,
                    { AT::Stmt, AT::BlockExpr }
                },
                [this](auto) {
                    auto  stmt = Move<CondStmt>(1);
                    auto* tail = stmt.get();
                    while (tail->next_) {
                        auto* else_stmt = tail->next_.get();
                        auto* else_body = else_stmt->then_.get();
                        tail = (CondStmt*)else_body->children_.back().get();
                    }

                    tail->next_ = std::make_unique<CondStmt>(
                        nullptr,
                        Pack2BlockExpr(Move<AstNode>(3)),
                        nullptr
                    );
                    return stmt;
                }
            );
        }

        // Match

        // └─ match (expr) blockexpr -> matchstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::Match,
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                    AT::BlockExpr
                },
                [this](auto) {
                    auto target = Move<Expr>(3);
                    auto body   = Move<BlockExpr>(5);

                    // Branch
                    for (auto& child : body->children_) {
                        if (child->type_ != AT::MatchBranchExpr) {
                            throw LogErr(LogStage::Parser, "invalid match branch", child->loc_);
                        }
                    }

                    return std::make_unique<MatchStmt>(
                        std::move(target),
                        std::move(body)
                    );
                }
            );
        }

        // └─ expr => blockexpr -> matchbranchexpr
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::FatArrow,
                    AT::BlockExpr
                },
                [this](auto) {
                    return std::make_unique<MatchBranchExpr>(
                        Pack2Pattern(Move<Expr>(1)),
                        Move<BlockExpr>(3)
                    );
                }
            );
        }

        // └─ else => blockexpr -> matchbranchexpr
        {
            RuleAdd(
                PATS_INIT{
                    TT::Else,
                    TT::FatArrow,
                    AT::BlockExpr
                },
                [this](auto) {
                    auto pattern = std::make_unique<AnyPattern>();
                    pattern->loc_ = PatternLocGet(1);

                    return std::make_unique<MatchBranchExpr>(
                        std::move(pattern),
                        Move<BlockExpr>(3)
                    );
                }
            );
        }

        // Loop

        // └─ break; -> loopsignalstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::Break,
                    TT::Semicolon
                },
                [](auto) {
                    return std::make_unique<LoopSignalStmt>(
                        LoopSignal::Break
                    );
                }
            );
        }
        // └─ continue; -> loopsignalstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::Continue,
                    TT::Semicolon
                },
                [](auto) {
                    return std::make_unique<LoopSignalStmt>(
                        LoopSignal::Continue
                    );
                }
            );
        }

        // └─ for (x in expr) stmt -> forstmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::For,
                    TT::LParen,
                    AT::IdExpr,
                    TT::In,
                    AT::Expr,
                    TT::RParen,
                    { AT::Stmt, AT::BlockExpr }
                },
                [this](auto) {
                    return std::make_unique<ForStmt>(
                        Move<IdExpr>(3),
                        Move<Expr>(5),
                        Pack2BlockExpr(Move<AstNode>(7))
                    );
                }
            );
        }

        // └─ while (cond) stmt -> whilestmt
        {
            RuleAdd(
                PATS_INIT{
                    TT::While,
                    TT::LParen,
                    AT::Expr,
                    TT::RParen,
                    { AT::Stmt, AT::BlockExpr }
                },
                [this](auto) {
                    return std::make_unique<WhileStmt>(
                        Move<Expr>(3),
                        Pack2BlockExpr(Move<AstNode>(5))
                    );
                }
            );
        }

        // Stmt

        // └─ expr; -> exprstmt
        {
            RuleAdd(
                PATS_INIT{
                    AT::Expr,
                    TT::Semicolon
                },
                [this](auto) {
                    auto expr = Move<Expr>(1);
                    if (expr->type_ == AT::StructDeclExpr) {
                        throw LogErr(LogStage::Parser,
                            "unexpected semicolon after struct declaration", PatternLocGet(2));
                    }
                    if (expr->type_ == AT::EnumDeclExpr) {
                        throw LogErr(LogStage::Parser,
                            "unexpected semicolon after enum declaration", PatternLocGet(2));
                    }
                    return std::make_unique<ExprStmt>(
                        std::move(expr)
                    );
                }
            );
        }
    }
}
