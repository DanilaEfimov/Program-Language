#include "../../include/pl/compiler/parser/bnf.hpp"

#include <gtest/gtest.h>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace pl::bnf;
using TK = plc::TokenCategory;
using SC = pl::bnf::Scope;

plc::Token makeToken(TK category, std::string lexeme = "x",
                     std::size_t column = 1) {
  return plc::Token{
      .lexeme = std::move(lexeme),
      .position = plc::GlobalPosition{
          .local = plc::LocalPosition{.line = 1, .column = column},
          .file_id = 0},
      .category = category,
  };
}

plc::Diagnostic makeDiagnostic() {
  return plc::Diagnostic{
      .severity = plc::Severity::Error,
      .code = "",
      .span = plc::GlobalPosition{
          .local = plc::LocalPosition{.line = 1, .column = 1},
          .file_id = 0},
      .message = "",
  };
}

// -----------------------------------------------------------------------------
// Scope helpers
// -----------------------------------------------------------------------------

TEST(BnfScopeHelpersAdditional, IsBlockOpeningRecognizesOnlyOpeningScopes) {
  EXPECT_TRUE(isBlockOpening(SC::OptOpen));
  EXPECT_TRUE(isBlockOpening(SC::AltOpen));

  EXPECT_FALSE(isBlockOpening(SC::OptClose));
  EXPECT_FALSE(isBlockOpening(SC::AltClose));
  EXPECT_FALSE(isBlockOpening(SC::Fix));
  EXPECT_FALSE(isBlockOpening(SC::Sep));
}

TEST(BnfScopeHelpersAdditional, RejectsClosingScopesAsBlockOpenings) {
  EXPECT_THROW(blockClosing(SC::OptClose), std::runtime_error);
  EXPECT_THROW(blockClosing(SC::AltClose), std::runtime_error);
}

// -----------------------------------------------------------------------------
// bnf_assert: structural validation of grammar rules
// -----------------------------------------------------------------------------

TEST(BnfAssert, AcceptsAnEmptyRule) {
  const Rule rule{};
  EXPECT_TRUE(bnf_assert(rule));
}

TEST(BnfAssert, AcceptsASequenceOfFixedTerms) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword},
                            {SC::Fix, TK::Identifier},
                            {SC::Fix, TK::Literal}};
  EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, AcceptsBalancedOptionalBlock) {
  constexpr Term terms[] = {{SC::OptOpen}, {SC::Fix, TK::Identifier},
                            {SC::OptClose}};
  EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, AcceptsBalancedAlternativeBlock) {
  constexpr Term terms[] = {{SC::AltOpen}, {SC::Fix, TK::Identifier},
                            {SC::Sep}, {SC::Fix, TK::Literal},
                            {SC::AltClose}};
  EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, AcceptsOptionalBlockNestedInsideAlternative) {
  constexpr Term terms[] = {{SC::AltOpen},
                            {SC::Fix, TK::Identifier},
                            {SC::Sep},
                            {SC::OptOpen},
                            {SC::Fix, TK::Literal},
                            {SC::OptClose},
                            {SC::AltClose}};
  EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, AcceptsAlternativeBlockNestedInsideOptional) {
  constexpr Term terms[] = {{SC::OptOpen},
                            {SC::AltOpen},
                            {SC::Fix, TK::Identifier},
                            {SC::Sep},
                            {SC::Fix, TK::Literal},
                            {SC::AltClose},
                            {SC::OptClose}};
  EXPECT_TRUE(bnf_assert(Rule{terms}));
}

TEST(BnfAssert, RejectsUnknownCategoryForFixedTerm) {
  constexpr Term terms[] = {{SC::Fix, TK::Unknown}};
  EXPECT_THROW(bnf_assert(Rule{terms}), const char *);
}

TEST(BnfAssert, RejectsUnclosedOptionalBlock) {
  constexpr Term terms[] = {{SC::OptOpen}, {SC::Fix, TK::Identifier}};
  EXPECT_THROW(bnf_assert(Rule{terms}), const char *);
}

TEST(BnfAssert, RejectsUnclosedAlternativeBlock) {
  constexpr Term terms[] = {{SC::AltOpen}, {SC::Fix, TK::Identifier}};
  EXPECT_THROW(bnf_assert(Rule{terms}), const char *);
}

TEST(BnfAssert, RejectsMismatchedClosingScope) {
  constexpr Term terms[] = {{SC::OptOpen}, {SC::AltClose}};
  EXPECT_THROW(bnf_assert(Rule{terms}), const char *);
}

TEST(BnfAssert, RejectsSeparatorOutsideAlternative) {
  constexpr Term terms[] = {{SC::Fix, TK::Identifier}, {SC::Sep}};
  EXPECT_THROW(bnf_assert(Rule{terms}), const char *);
}

TEST(BnfAssert, RejectsSeparatorAtBeginningOfAlternative) {
  constexpr Term terms[] = {{SC::AltOpen}, {SC::Sep},
                            {SC::Fix, TK::Identifier}, {SC::AltClose}};
  EXPECT_THROW(bnf_assert(Rule{terms}), const char *);
}

TEST(BnfAssert, RejectsConsecutiveSeparators) {
  constexpr Term terms[] = {{SC::AltOpen}, {SC::Fix, TK::Identifier},
                            {SC::Sep}, {SC::Sep},
                            {SC::Fix, TK::Literal}, {SC::AltClose}};
  EXPECT_THROW(bnf_assert(Rule{terms}), const char *);
}

// -----------------------------------------------------------------------------
// skipFixed: local consumption of consecutive fixed terms
// -----------------------------------------------------------------------------

TEST(BnfWalkerSkipFixedAdditional, EmptyRuleDoesNotMoveEitherPointer) {
  const Rule rule{};
  const std::vector<plc::Token> sentence = {makeToken(TK::Keyword, "load")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::skipFixed(sentence, rule, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 0u);
  EXPECT_EQ(p.nextSeenSentenceToken, 0u);
}

TEST(BnfWalkerSkipFixedAdditional, StopsWhenNextRuleTermIsNotFixed) {
  constexpr Term terms[] = {{SC::OptOpen}, {SC::Fix, TK::Identifier},
                            {SC::OptClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Identifier, "r1")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::skipFixed(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 0u);
  EXPECT_EQ(p.nextSeenSentenceToken, 0u);
}

TEST(BnfWalkerSkipFixedAdditional, StartsFromTheSuppliedPointers) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword},
                            {SC::Fix, TK::Identifier},
                            {SC::Fix, TK::Literal}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Keyword, "load", 1), makeToken(TK::Identifier, "r1", 6),
      makeToken(TK::Literal, "42", 9)};
  BnfWalker::SentencePointer p{.nextSeenRuleTerm = 1,
                               .nextSeenSentenceToken = 1};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::skipFixed(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 3u);
  EXPECT_EQ(p.nextSeenSentenceToken, 3u);
}

TEST(BnfWalkerSkipFixedAdditional, StopsAfterTheRuleEndsAndLeavesExtraTokens) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Keyword, "load", 1), makeToken(TK::Literal, "42", 6)};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::skipFixed(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 1u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

TEST(BnfWalkerSkipFixedAdditional, StopsAtEndOfSentenceWithoutAdvancingPastIt) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword},
                            {SC::Fix, TK::Identifier}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Keyword, "load", 1)};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_FALSE(BnfWalker::skipFixed(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 1u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

// -----------------------------------------------------------------------------
// go_impl: matching rule terms from the current cursor
// -----------------------------------------------------------------------------

TEST(BnfWalkerGoImpl, EmptyRuleSucceedsWithoutConsumingInput) {
  const Rule rule{};
  const std::vector<plc::Token> sentence = {makeToken(TK::Keyword, "load")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::go_impl(sentence, rule, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 0u);
  EXPECT_EQ(p.nextSeenSentenceToken, 0u);
}

TEST(BnfWalkerGoImpl, ConsumesAnEntireFixedRule) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword},
                            {SC::Fix, TK::Identifier}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Keyword, "load", 1), makeToken(TK::Identifier, "r1", 6)};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::go_impl(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 2u);
  EXPECT_EQ(p.nextSeenSentenceToken, 2u);
}

TEST(BnfWalkerGoImpl, PreservesTheCursorAtTheFirstMismatchingToken) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword},
                            {SC::Fix, TK::Identifier},
                            {SC::Fix, TK::Literal}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Keyword, "load", 1), makeToken(TK::Literal, "42", 6),
      makeToken(TK::Literal, "7", 9)};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_FALSE(BnfWalker::go_impl(sentence, Rule{terms}, p, what));
  EXPECT_EQ(what.code, plc::unexpected_token);
  EXPECT_EQ(what.span.local.column, 6u);
  EXPECT_EQ(p.nextSeenRuleTerm, 1u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

TEST(BnfWalkerGoImpl, CanStartAtNonzeroRuleAndSentenceOffsets) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword},
                            {SC::Fix, TK::Identifier},
                            {SC::Fix, TK::Literal}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Keyword, "load", 1), makeToken(TK::Identifier, "r1", 6),
      makeToken(TK::Literal, "42", 9)};
  BnfWalker::SentencePointer p{.nextSeenRuleTerm = 1,
                               .nextSeenSentenceToken = 1};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::go_impl(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 3u);
  EXPECT_EQ(p.nextSeenSentenceToken, 3u);
}

TEST(BnfWalkerGoImpl, LeavesTrailingInputForTheOuterGoFunction) {
  // go_impl() finishes when it has consumed the rule. go() additionally
  // checks that the sentence has no unconsumed tokens.
  constexpr Term terms[] = {{SC::Fix, TK::Keyword}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Keyword, "load", 1), makeToken(TK::Literal, "42", 6)};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::go_impl(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 1u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
  EXPECT_EQ(sentence.size(), 2u);
}

// -----------------------------------------------------------------------------
// checkBlock: block acceptance contracts
// These tests call checkBlock() directly to isolate its cursor behavior from
// go_impl()'s outer loop.
// -----------------------------------------------------------------------------

TEST(BnfWalkerCheckBlock, SkipsAnAbsentOptionalBlock) {
  constexpr Term terms[] = {{SC::OptOpen}, {SC::Fix, TK::Identifier},
                            {SC::OptClose}};
  const std::vector<plc::Token> sentence{};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 3u);
  EXPECT_EQ(p.nextSeenSentenceToken, 0u);
}

TEST(BnfWalkerCheckBlock, ConsumesAPresentOptionalBlock) {
  constexpr Term terms[] = {{SC::OptOpen}, {SC::Fix, TK::Identifier},
                            {SC::OptClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Identifier, "r1")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 3u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

TEST(BnfWalkerCheckBlock, SkipsOptionalBlockWhenItsContentsDoNotMatch) {
  constexpr Term terms[] = {{SC::OptOpen}, {SC::Fix, TK::Identifier},
                            {SC::OptClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Literal, "42")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 3u);
  EXPECT_EQ(p.nextSeenSentenceToken, 0u);
}

TEST(BnfWalkerCheckBlock, ConsumesAllTermsOfAPresentMultiTermOptionalBlock) {
  constexpr Term terms[] = {{SC::OptOpen},
                            {SC::Fix, TK::Identifier},
                            {SC::Fix, TK::Literal},
                            {SC::OptClose}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Identifier, "r1", 1), makeToken(TK::Literal, "42", 6)};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 4u);
  EXPECT_EQ(p.nextSeenSentenceToken, 2u);
}

TEST(BnfWalkerCheckBlock, SelectsTheFirstMatchingAlternative) {
  constexpr Term terms[] = {{SC::AltOpen}, {SC::Fix, TK::Identifier},
                            {SC::Sep}, {SC::Fix, TK::Literal},
                            {SC::AltClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Identifier, "r1")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 5u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

TEST(BnfWalkerCheckBlock, SelectsALaterAlternative) {
  constexpr Term terms[] = {{SC::AltOpen}, {SC::Fix, TK::Identifier},
                            {SC::Sep}, {SC::Fix, TK::Literal},
                            {SC::AltClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Literal, "42")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 5u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

TEST(BnfWalkerCheckBlock, ReportsWhenNoAlternativeMatches) {
  constexpr Term terms[] = {{SC::AltOpen}, {SC::Fix, TK::Identifier},
                            {SC::Sep}, {SC::Fix, TK::Literal},
                            {SC::AltClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Keyword, "load", 4)};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  EXPECT_FALSE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(what.code, plc::bnf_unresolvable_sentence);
  EXPECT_EQ(what.span.local.column, 4u);
}

TEST(BnfWalkerCheckBlock, SupportsNestedOptionalInsideAlternative) {
  constexpr Term terms[] = {{SC::AltOpen},
                            {SC::Fix, TK::Identifier},
                            {SC::Sep},
                            {SC::OptOpen},
                            {SC::Fix, TK::Literal},
                            {SC::OptClose},
                            {SC::AltClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Literal, "42")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(bnf_assert(Rule{terms}));
  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 7u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

TEST(BnfWalkerCheckBlock, SupportsNestedAlternativeInsideOptional) {
  constexpr Term terms[] = {{SC::OptOpen},
                            {SC::AltOpen},
                            {SC::Fix, TK::Identifier},
                            {SC::Sep},
                            {SC::Fix, TK::Literal},
                            {SC::AltClose},
                            {SC::OptClose}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Literal, "42")};
  BnfWalker::SentencePointer p{};
  auto what = makeDiagnostic();

  ASSERT_TRUE(bnf_assert(Rule{terms}));
  ASSERT_TRUE(BnfWalker::checkBlock(sentence, Rule{terms}, p, what));
  EXPECT_EQ(p.nextSeenRuleTerm, 7u);
  EXPECT_EQ(p.nextSeenSentenceToken, 1u);
}

// -----------------------------------------------------------------------------
// go: full sentence matching
// -----------------------------------------------------------------------------

TEST(BnfWalkerGoAdditional, AcceptsEmptyRuleAndEmptySentence) {
  const Rule rule{};
  const std::vector<plc::Token> sentence{};
  auto what = makeDiagnostic();

  EXPECT_TRUE(BnfWalker::go(sentence, rule, what));
}

TEST(BnfWalkerGoAdditional, RejectsNonemptySentenceForEmptyRule) {
  const Rule rule{};
  const std::vector<plc::Token> sentence = {makeToken(TK::Keyword, "load")};
  auto what = makeDiagnostic();

  EXPECT_FALSE(BnfWalker::go(sentence, rule, what));
}

TEST(BnfWalkerGoAdditional, RejectsTrailingTokensAfterFixedRule) {
  constexpr Term terms[] = {{SC::Fix, TK::Keyword}};
  const std::vector<plc::Token> sentence = {
      makeToken(TK::Keyword, "load", 1), makeToken(TK::Literal, "42", 6)};
  auto what = makeDiagnostic();

  EXPECT_FALSE(BnfWalker::go(sentence, Rule{terms}, what));
}

TEST(BnfWalkerGoAdditional, RejectsPrematureEndWithoutThrowing) {
  // Contract test: a short sentence should be rejected as a parse failure.
  // In the current implementation go_impl() reaches checkBlock() while the
  // next rule term is still Fix; checkBlock() then calls blockClosing(Fix)
  // and throws. This test is expected to expose that behavior.
  constexpr Term terms[] = {{SC::Fix, TK::Keyword},
                            {SC::Fix, TK::Identifier}};
  const std::vector<plc::Token> sentence = {makeToken(TK::Keyword, "load", 1)};
  auto what = makeDiagnostic();
  bool matched = false;

  EXPECT_NO_THROW(matched = BnfWalker::go(sentence, Rule{terms}, what));
  EXPECT_FALSE(matched);
}

} // namespace
