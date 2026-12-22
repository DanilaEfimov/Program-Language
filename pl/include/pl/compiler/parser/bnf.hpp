#pragma once

#include "../diagnostics/diagnostic.hpp"
#include "../diagnostics/errors.hpp"
#include "../tokenizer/token.hpp"
#include <array>
#include <format>
#include <iterator>
#include <span>
#include <variant>
#include <vector>

#define ALT_INN true
#define ALT_OUT false

#define OPT_INN true
#define OPT_OUT false

namespace pl::bnf {

enum class Scope {
  OptOpen,  // [
  OptClose, // ]
  AltOpen,  // <
  AltClose, // >
  Fix,      // token
  Sep,      // |
};

using TK = plc::TokenCategory;
using SC = Scope;

struct Term {
  Scope scope;
  TK category = TK::Unknown;
};

using Rule = std::span<const Term>;

struct RuleRepo {

  enum class RuleName {
    Operation,
    Declaration,
  };

  // operation := keyword [<identifier | literal> [identifier | literal]]
  static constexpr Term operation_terms[] = {
      {SC::Fix, TK::Keyword},
      {SC::OptOpen},
      {SC::AltOpen},
      {SC::Fix, TK::Identifier},
      {SC::Sep},
      {SC::Fix, TK::Literal},
      {SC::AltClose},
      {SC::OptOpen},
      {SC::AltOpen},
      {SC::Fix, TK::Identifier},
      {SC::Sep},
      {SC::Fix, TK::Literal},
      {SC::AltClose},
      {SC::OptClose},
      {SC::OptClose},
  };

  // declaration := . identifier [identifier | literal]
  static constexpr Term declaration_terms[] = {
      {SC::Fix, TK::Period},
      {SC::Fix, TK::Identifier},
      {SC::OptOpen},
      {SC::AltOpen},
      {SC::Fix, TK::Identifier},
      {SC::Sep},
      {SC::Fix, TK::Literal},
      {SC::AltClose},
      {SC::OptClose},
  };

  // ! order has to match RuleName order
  static constexpr std::array<Rule, 2> rules = {
      Rule{operation_terms},
      Rule{declaration_terms},
  };
};

inline constexpr bool bnf_assert(Rule rule) {
  // * Checks:
  // * every Optional block has to be balanced
  // * every Alternative block has to be balanced
  // * every Fixed term has to be non-unknown category
  // * opt block has to be closed by OptClose
  // * alt block has to be closed by AltClose

  int top = 0;
  int cur = 0;
  int alt_level = 0;
  bool inside_alt = false;
  std::array<SC, 64> scopes;

  for (auto &term : rule) {
    switch (term.scope) {
    case SC::OptOpen: {
      if (top >= std::size(scopes))
        throw "bnf_assert: rule is too long";
      scopes[top++] = term.scope;
    } break;
    case SC::AltOpen: {
      if (top >= std::size(scopes))
        throw "bnf_assert: rule is too long";
      scopes[top++] = term.scope;
      alt_level++;
      inside_alt = true;
    } break;
    case SC::AltClose: {
      if (top <= 0 || scopes[top - 1] != SC::AltOpen)
        throw "bnf_assert: unbalanced alternative block";
      top--;
      alt_level--;
      inside_alt = alt_level > 0;
    } break;
    case SC::OptClose: {
      if (top <= 0 || scopes[top - 1] != SC::OptOpen)
        throw "bnf_assert: unbalanced optional block";
      top--;
    } break;
    case SC::Fix: {
      if (term.category == TK::Unknown)
        throw "bnf_assert: unknown token category";
    } break;
    case SC::Sep: {
      if (cur <= 0 || !inside_alt || rule[cur - 1].scope != SC::Fix)
        throw "bnf_assert: nothing to separate";
    } break;
    default:
      break;
    }
    cur++;
  }

  if (top != 0)
    throw "bnf_assert: unclosed block at end of rule";
  return true;
}

namespace {

constexpr bool all_valid() {
  for (Rule r : RuleRepo::rules)
    if (!bnf_assert(r))
      return false;
  return true;
}

static_assert(all_valid(), "BNF rule is malformed");

} // anonymous namespace

template <Scope S> struct BnfBlock;

using fix_bnf_block = std::vector<Term>;

template <> struct BnfBlock<Scope::AltOpen> {
  const std::vector<fix_bnf_block> &variants;
  ;
};

template <> struct BnfBlock<Scope::OptOpen> {
  const std::vector<fix_bnf_block> &variants;
};

template <> struct BnfBlock<Scope::Fix> {
  const fix_bnf_block &variant;
};

using bnf_resolved = std::optional<fix_bnf_block>;

template <Scope S, class Derived> struct BnfResolver {
  // terminal resolver
  bnf_resolved resolve(const BnfBlock<S> &block,
                       const std::vector<plc::Token> &sentence) const {
    return static_cast<Derived *>(this)->resolve(block, sentence);
  }
};

struct OptResolver : public BnfResolver<Scope::OptOpen, OptResolver> {
  // expects terminals only, no nested opt/alt blocks
  static bnf_resolved resolve(const BnfBlock<Scope::OptOpen> &block,
                              const std::vector<plc::Token> &sentence) {
    for (const auto &alt : block.variants) {
      if (OptResolver::fix_match(alt, sentence))
        return alt;
    }
    return std::nullopt;
  }

  static bool fix_match(const fix_bnf_block &block,
                        const std::vector<plc::Token> &sentence) {
    if (block.size() != sentence.size())
      return false;
    bool match = true;
    for (std::size_t i = 0; i < sentence.size() && match; ++i) {
      match &= block[i].category == sentence[i].category;
    }
    return match;
  }
};

struct AltResolver : public BnfResolver<Scope::AltOpen, AltResolver> {
  static bnf_resolved resolve(const BnfBlock<Scope::AltOpen> &block,
                              const std::vector<plc::Token> &sentence) {
    auto resolved = OptResolver::resolve(
        BnfBlock<Scope::OptOpen>{block.variants}, sentence);
    if (!resolved.has_value())
      throw std::runtime_error("AltReolver: no one alternative has matched");
    return resolved;
  }
};

struct FixResolver : public BnfResolver<Scope::Fix, FixResolver> {
  static bnf_resolved resolve(const BnfBlock<Scope::Fix> &block,
                              const std::vector<plc::Token> &sentence) {
    auto resolved = OptResolver::resolve(
        BnfBlock<Scope::OptOpen>{{block.variant}}, sentence);
    if (!resolved.has_value())
      throw std::runtime_error("FixReolver: has no matched");
    return resolved;
  }
};

inline constexpr bool isBlockOpening(Scope s) noexcept {
  return s == Scope::AltOpen || s == Scope::OptOpen;
}

inline constexpr Scope blockClosing(Scope s) {
  if (!isBlockOpening(s))
    throw std::runtime_error("BNF: wrong block opening given");
  if (s == Scope::OptOpen)
    return Scope::OptClose;
  else
    return Scope::AltClose;
}

struct BnfWalker {
  struct SentencePointer {
    std::size_t nextSeenRuleTerm = 0;
    std::size_t nextSeenSentenceToken = 0;
  };

  static bool go_impl(const std::vector<plc::Token> &sentence,
                    const Rule &r,
                    SentencePointer &p,
                    plc::Diagnostic &what) {
    while (p.nextSeenRuleTerm < r.size()) {
        const SentencePointer current = p;

        if (!BnfWalker::skipFixed(sentence, r, p, what))
            return false;

        if (p.nextSeenRuleTerm == r.size())
            return true;

        if (!BnfWalker::checkBlock(sentence, r, p, what))
            return false;

        if (p.nextSeenRuleTerm == r.size())
            return true;

        if (current.nextSeenRuleTerm == p.nextSeenRuleTerm &&
            current.nextSeenSentenceToken == p.nextSeenSentenceToken) {
            what = plc::Diagnostic{
                .severity = plc::Severity::Error,
                .code = plc::bnf_unresolvable_sentence,
                .message = "can not reach the end of the rule"
            };
            return false;
        }
    }

    return true;
  }

  static bool go(const std::vector<plc::Token> &sentence, const Rule &r,
                 plc::Diagnostic &what) {
    SentencePointer p;
    bool satisfied = BnfWalker::go_impl(sentence, r, p, what);
    return satisfied && p.nextSeenRuleTerm == r.size() &&
           p.nextSeenSentenceToken == sentence.size();
  }

  static bool checkBlock(const std::vector<plc::Token> &sentence,
                       const Rule &rule, SentencePointer &p,
                       plc::Diagnostic &what) {
    const auto block_begin = p.nextSeenRuleTerm;
    const auto opening = rule[block_begin].scope;
    const auto closing = blockClosing(opening);

    const auto other_opening =
        opening == SC::OptOpen ? SC::AltOpen : SC::OptOpen;
    const auto other_closing = blockClosing(other_opening);

    const auto sentence_begin = p.nextSeenSentenceToken;

    std::size_t balance = 1;
    std::size_t other_scope_balance = 0;

    std::size_t branch_begin = block_begin + 1;

    std::size_t matched_sentence_end = sentence_begin;
    bool matched = false;

    auto try_fragment = [&](std::size_t begin, std::size_t end) {
      SentencePointer candidate{};
      candidate.nextSeenRuleTerm = 0;
      candidate.nextSeenSentenceToken = sentence_begin;

      plc::Diagnostic candidate_diagnostic{};

      if (!BnfWalker::go_impl(
              sentence,
              rule.subspan(begin, end - begin),
              candidate,
              candidate_diagnostic)) {
          return false;
      }

      matched_sentence_end = candidate.nextSeenSentenceToken;
      return true;
    };

    for (std::size_t i = block_begin + 1; i < rule.size(); ++i) {
        const auto scope = rule[i].scope;

        if (scope == opening)
            ++balance;
        else if (scope == closing)
            --balance;
        else if (scope == other_opening)
            ++other_scope_balance;
        else if (scope == other_closing)
            --other_scope_balance;

        if (opening == SC::AltOpen &&
            scope == SC::Sep &&
            balance == 1 &&
            other_scope_balance == 0) {

            if (!matched)
                matched = try_fragment(branch_begin, i);

            branch_begin = i + 1;
            continue;
        }

        if (balance == 0) {
            if (opening == SC::OptOpen) {
                matched = try_fragment(block_begin + 1, i);

                p.nextSeenRuleTerm = i + 1;

                if (matched)
                    p.nextSeenSentenceToken = matched_sentence_end;

                return true;
            }

            if (opening == SC::AltOpen) {
                if (!matched)
                    matched = try_fragment(branch_begin, i);

                if (!matched) {
                    what = plc::Diagnostic{
                        .severity = plc::Severity::Error,
                        .code = plc::bnf_unresolvable_sentence,
                        .span = sentence.front().position,
                        .message = "no one bnf option has been matched",
                    };
                    return false;
                }

                p.nextSeenRuleTerm = i + 1;
                p.nextSeenSentenceToken = matched_sentence_end;
                return true;
            }
        }
    }

    what = plc::Diagnostic{
        .severity = plc::Severity::Error,
        .code = plc::bnf_unresolvable_sentence,
        .span = sentence.front().position,
        .message = "unterminated bnf block",
    };

    return false;
  }

  static bool skipFixed(const std::vector<plc::Token> &sentence,
                        const Rule &rule, SentencePointer &p,
                        plc::Diagnostic &what) {
    while (p.nextSeenRuleTerm < rule.size() &&
           p.nextSeenSentenceToken < sentence.size() &&
           rule[p.nextSeenRuleTerm].scope == Scope::Fix) {
      const auto &token = sentence[p.nextSeenSentenceToken];
      if (rule[p.nextSeenRuleTerm].category != token.category) {
        what = plc::Diagnostic{
            .severity = plc::Severity::Error,
            .code = plc::unexpected_token,
            .span = token.position,
            .message = std::format("unexpected token '{}'", token.lexeme)};
        return false;
      }
      p.nextSeenRuleTerm++;
      p.nextSeenSentenceToken++;
    }

    if(p.nextSeenRuleTerm >= rule.size())
      return true;

    
    if(rule[p.nextSeenRuleTerm].scope == Scope::Fix) {
      what = plc::Diagnostic{
        .severity=plc::Severity::Error,
        .code=plc::bnf_unresolvable_sentence,
        .span = sentence.empty() ? plc::GlobalPosition{} : sentence.front().position,
        .message="not enought terms was given"
      };
      return false;
    }
    
    return true;
  }
};

struct BnfTree {

  static bool definition_match(const std::vector<plc::Token> &sentence,
                               RuleRepo::RuleName rule, plc::Diagnostic &what) {
    const Rule &r = RuleRepo::rules[static_cast<std::size_t>(rule)];

    try {
      return BnfWalker::go(sentence, r, what);
    } catch (const std::runtime_error &e) {
      what = plc::Diagnostic{.severity = plc::Severity::Error,
                             .code = plc::invalid_statement,
                             .span = sentence[0].position,
                             .message = e.what()};
      return false;
    }
  }
};

} // namespace pl::bnf
