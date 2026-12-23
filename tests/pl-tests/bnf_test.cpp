
#include <gtest/gtest.h>

#include "../../include/pl/compiler/parser/bnf.hpp"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace pl::bnf;

namespace {

using plc::Token;
using plc::TokenCategory;
using plc::GlobalPosition;
using plc::LocalPosition;

Token make_token(TokenCategory category, std::string lexeme = "",
                 std::size_t line = 1, std::size_t column = 1) {
    return Token{
        .lexeme = std::move(lexeme),
        .position = GlobalPosition{
            .local = LocalPosition{line, column},
            .file_id = 0
        },
        .category = category
    };
}

std::vector<Token> make_sentence(
    std::initializer_list<TokenCategory> categories) {
    std::vector<Token> result;
    std::size_t column = 1;

    for (auto category : categories) {
        result.push_back(make_token(category, "token", 1, column++));
    }

    return result;
}

} // namespace

// 1. BNF ASSERT

TEST(BnfAssert, AcceptsEmptyRule) {
    const std::vector<Term> terms;
    EXPECT_TRUE(bnf_assert(Rule{terms.data(), terms.size()}));
}

TEST(BnfAssert, AcceptsSimpleFixedRule) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword},
        {SC::Fix, TK::Identifier},
        {SC::Fix, TK::Period}
    };

    EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, AcceptsOptionalBlock) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword},
        {SC::OptOpen},
        {SC::Fix, TK::Identifier},
        {SC::OptClose}
    };

    EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, AcceptsAlternativeBlock) {
    const Term terms[] = {
        {SC::AltOpen},
        {SC::Fix, TK::Identifier},
        {SC::Sep},
        {SC::Fix, TK::Literal},
        {SC::AltClose}
    };

    EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, AcceptsNestedBlocks) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword},
        {SC::OptOpen},
        {SC::AltOpen},
        {SC::Fix, TK::Identifier},
        {SC::Sep},
        {SC::Fix, TK::Literal},
        {SC::AltClose},
        {SC::OptClose}
    };

    EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, RejectsUnknownFixedCategory) {
    const Term terms[] = {
        {SC::Fix, TK::Unknown}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsUnclosedOptionalBlock) {
    const Term terms[] = {
        {SC::OptOpen},
        {SC::Fix, TK::Identifier}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsUnclosedAlternativeBlock) {
    const Term terms[] = {
        {SC::AltOpen},
        {SC::Fix, TK::Identifier}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsUnexpectedOptionalClose) {
    const Term terms[] = {
        {SC::OptClose}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsUnexpectedAlternativeClose) {
    const Term terms[] = {
        {SC::AltClose}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsMismatchedClosingScope) {
    const Term terms[] = {
        {SC::OptOpen},
        {SC::AltOpen},
        {SC::OptClose},
        {SC::AltClose}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsSeparatorOutsideAlternative) {
    const Term terms[] = {
        {SC::Fix, TK::Identifier},
        {SC::Sep}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsSeparatorAtBeginning) {
    const Term terms[] = {
        {SC::AltOpen},
        {SC::Sep},
        {SC::Fix, TK::Identifier},
        {SC::AltClose}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsConsecutiveSeparators) {
    const Term terms[] = {
        {SC::AltOpen},
        {SC::Fix, TK::Identifier},
        {SC::Sep},
        {SC::Sep},
        {SC::Fix, TK::Literal},
        {SC::AltClose}
    };

    EXPECT_THROW(bnf_assert(Rule{terms}), const char*);
}

TEST(BnfAssert, RejectsExcessiveNesting) {
    std::vector<Term> terms;

    for (int i = 0; i < 65; ++i) {
        terms.push_back({SC::OptOpen});
    }

    EXPECT_THROW(
        bnf_assert(Rule{terms.data(), terms.size()}),
        const char*
    );
}

TEST(BnfAssert, RepositoryRulesAreValid) {
    for (const Rule& rule : RuleRepo::rules) {
        EXPECT_NO_THROW(bnf_assert(rule));
    }
}

// 2. OPT RESOLVER

TEST(OptResolver, MatchesSingleFixedVariant) {
    fix_bnf_block variant = {
        {SC::Fix, TK::Identifier}
    };

    std::vector<fix_bnf_block> variants = {variant};

    BnfBlock<SC::OptOpen> block{variants};

    auto sentence = make_sentence({
        TK::Identifier
    });

    auto result = OptResolver::resolve(block, sentence);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->size(), 1);
}

TEST(OptResolver, MatchesOneOfSeveralVariants) {
    std::vector<fix_bnf_block> variants = {
        {{SC::Fix, TK::Identifier}},
        {{SC::Fix, TK::Literal}}
    };

    BnfBlock<SC::OptOpen> block{variants};

    auto sentence = make_sentence({
        TK::Literal
    });

    auto result = OptResolver::resolve(block, sentence);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->front().category, TK::Literal);
}

TEST(OptResolver, ReturnsNulloptWhenNothingMatches) {
    std::vector<fix_bnf_block> variants = {
        {{SC::Fix, TK::Identifier}},
        {{SC::Fix, TK::Literal}}
    };

    BnfBlock<SC::OptOpen> block{variants};

    auto sentence = make_sentence({
        TK::Keyword
    });

    EXPECT_FALSE(OptResolver::resolve(block, sentence).has_value());
}

TEST(OptResolver, RejectsDifferentSequenceLength) {
    std::vector<fix_bnf_block> variants = {
        {
            {SC::Fix, TK::Identifier},
            {SC::Fix, TK::Literal}
        }
    };

    BnfBlock<SC::OptOpen> block{variants};

    auto sentence = make_sentence({
        TK::Identifier
    });

    EXPECT_FALSE(OptResolver::resolve(block, sentence).has_value());
}

TEST(OptResolver, RejectsEmptySentenceForNonemptyVariant) {
    std::vector<fix_bnf_block> variants = {
        {{SC::Fix, TK::Identifier}}
    };

    BnfBlock<SC::OptOpen> block{variants};

    const std::vector<Token> sentence;

    EXPECT_FALSE(OptResolver::resolve(block, sentence).has_value());
}

TEST(OptResolver, MatchesEmptyVariantWithEmptySentence) {
    std::vector<fix_bnf_block> variants = {
        {}
    };

    BnfBlock<SC::OptOpen> block{variants};

    const std::vector<Token> sentence;

    EXPECT_TRUE(OptResolver::resolve(block, sentence).has_value());
}

// 3. ALT RESOLVER

TEST(AltResolver, AcceptsFirstAlternative) {
    std::vector<fix_bnf_block> variants = {
        {{SC::Fix, TK::Identifier}},
        {{SC::Fix, TK::Literal}}
    };

    BnfBlock<SC::AltOpen> block{variants};

    auto sentence = make_sentence({
        TK::Identifier
    });

    EXPECT_TRUE(AltResolver::resolve(block, sentence).has_value());
}

TEST(AltResolver, AcceptsSecondAlternative) {
    std::vector<fix_bnf_block> variants = {
        {{SC::Fix, TK::Identifier}},
        {{SC::Fix, TK::Literal}}
    };

    BnfBlock<SC::AltOpen> block{variants};

    auto sentence = make_sentence({
        TK::Literal
    });

    auto result = AltResolver::resolve(block, sentence);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->front().category, TK::Literal);
}

TEST(AltResolver, ThrowsWhenNoAlternativeMatches) {
    std::vector<fix_bnf_block> variants = {
        {{SC::Fix, TK::Identifier}},
        {{SC::Fix, TK::Literal}}
    };

    BnfBlock<SC::AltOpen> block{variants};

    auto sentence = make_sentence({
        TK::Keyword
    });

    EXPECT_THROW(
        AltResolver::resolve(block, sentence),
        std::runtime_error
    );
}

// 4. FIX RESOLVER

TEST(FixResolver, AcceptsMatchingSequence) {
    fix_bnf_block variant = {
        {SC::Fix, TK::Keyword},
        {SC::Fix, TK::Identifier}
    };

    BnfBlock<SC::Fix> block{variant};

    auto sentence = make_sentence({
        TK::Keyword,
        TK::Identifier
    });

    auto result = FixResolver::resolve(block, sentence);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->size(), 2);
}

TEST(FixResolver, RejectsWrongTokenCategory) {
    fix_bnf_block variant = {
        {SC::Fix, TK::Keyword},
        {SC::Fix, TK::Identifier}
    };

    BnfBlock<SC::Fix> block{variant};

    auto sentence = make_sentence({
        TK::Keyword,
        TK::Literal
    });

    EXPECT_THROW(
        FixResolver::resolve(block, sentence),
        std::runtime_error
    );
}

TEST(FixResolver, RejectsDifferentSequenceLength) {
    fix_bnf_block variant = {
        {SC::Fix, TK::Keyword},
        {SC::Fix, TK::Identifier}
    };

    BnfBlock<SC::Fix> block{variant};

    auto sentence = make_sentence({
        TK::Keyword
    });

    EXPECT_THROW(
        FixResolver::resolve(block, sentence),
        std::runtime_error
    );
}

// 5. BNF WALKER

TEST(BnfWalker, AcceptsEmptyRuleAndEmptySentence) {
    const std::vector<Term> terms;
    const std::vector<Token> sentence;

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfWalker::go(
        sentence,
        Rule{terms.data(), terms.size()},
        diagnostic
    ));
}

TEST(BnfWalker, AcceptsSingleFixedToken) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword}
    };

    auto sentence = make_sentence({
        TK::Keyword
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfWalker::go(
        sentence,
        Rule{terms},
        diagnostic
    ));
}

TEST(BnfWalker, RejectsUnexpectedToken) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword}
    };

    auto sentence = make_sentence({
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_FALSE(BnfWalker::go(
        sentence,
        Rule{terms},
        diagnostic
    ));
}

TEST(BnfWalker, RejectsMissingToken) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword},
        {SC::Fix, TK::Identifier}
    };

    auto sentence = make_sentence({
        TK::Keyword
    });

    plc::Diagnostic diagnostic{};

    EXPECT_FALSE(BnfWalker::go(
        sentence,
        Rule{terms},
        diagnostic
    ));
}

TEST(BnfWalker, RejectsExtraTokens) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword}
    };

    auto sentence = make_sentence({
        TK::Keyword,
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_FALSE(BnfWalker::go(
        sentence,
        Rule{terms},
        diagnostic
    ));
}

// 6. BNF TREE: OPERATION

TEST(BnfTree, OperationAcceptsKeywordOnly) {
    auto sentence = make_sentence({
        TK::Keyword
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

TEST(BnfTree, OperationAcceptsKeywordAndIdentifier) {
    auto sentence = make_sentence({
        TK::Keyword,
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

TEST(BnfTree, OperationAcceptsKeywordAndLiteral) {
    auto sentence = make_sentence({
        TK::Keyword,
        TK::Literal
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

TEST(BnfTree, OperationAcceptsTwoIdentifiers) {
    auto sentence = make_sentence({
        TK::Keyword,
        TK::Identifier,
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

TEST(BnfTree, OperationAcceptsIdentifierAndLiteral) {
    auto sentence = make_sentence({
        TK::Keyword,
        TK::Identifier,
        TK::Literal
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

TEST(BnfTree, OperationAcceptsLiteralAndIdentifier) {
    auto sentence = make_sentence({
        TK::Keyword,
        TK::Literal,
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

TEST(BnfTree, OperationAcceptsTwoLiterals) {
    auto sentence = make_sentence({
        TK::Keyword,
        TK::Literal,
        TK::Literal
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

TEST(BnfTree, OperationRejectsMissingKeyword) {
    auto sentence = make_sentence({
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_FALSE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Operation,
        diagnostic
    ));
}

// 7. BNF TREE: DECLARATION

TEST(BnfTree, DeclarationAcceptsMinimalForm) {
    auto sentence = make_sentence({
        TK::Period,
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Declaration,
        diagnostic
    ));
}

TEST(BnfTree, DeclarationAcceptsOptionalIdentifier) {
    auto sentence = make_sentence({
        TK::Period,
        TK::Identifier,
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Declaration,
        diagnostic
    ));
}

TEST(BnfTree, DeclarationAcceptsOptionalLiteral) {
    auto sentence = make_sentence({
        TK::Period,
        TK::Identifier,
        TK::Literal
    });

    plc::Diagnostic diagnostic{};

    EXPECT_TRUE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Declaration,
        diagnostic
    ));
}

TEST(BnfTree, DeclarationRejectsMissingPeriod) {
    auto sentence = make_sentence({
        TK::Identifier
    });

    plc::Diagnostic diagnostic{};

    EXPECT_FALSE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Declaration,
        diagnostic
    ));
}

TEST(BnfTree, DeclarationRejectsMissingIdentifier) {
    auto sentence = make_sentence({
        TK::Period
    });

    plc::Diagnostic diagnostic{};

    EXPECT_FALSE(BnfTree::definition_match(
        sentence,
        RuleRepo::RuleName::Declaration,
        diagnostic
    ));
}

// 8. DIAGNOSTICS

TEST(BnfWalker, UnexpectedTokenDiagnosticContainsTokenLexeme) {
    const Term terms[] = {
        {SC::Fix, TK::Keyword}
    };

    std::vector<Token> sentence = {
        make_token(TK::Identifier, "my_variable", 3, 5)
    };

    plc::Diagnostic diagnostic{};

    EXPECT_FALSE(BnfWalker::go(
        sentence,
        Rule{terms},
        diagnostic
    ));

    EXPECT_EQ(diagnostic.code, plc::unexpected_token);
    EXPECT_EQ(diagnostic.span.local.line, 3);
    EXPECT_EQ(diagnostic.span.local.column, 5);
    EXPECT_NE(
        diagnostic.message.find("my_variable"),
        std::string::npos
    );
}
