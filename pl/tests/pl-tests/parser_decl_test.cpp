// parser_decl_test.cpp
#include "../../include/pl/compiler/preprocessor/plpp.hpp"
#include "../../include/pl/compiler/tokenizer/tokenizer.hpp"
#include "../../include/pl/compiler/parser/parser.hpp"

#include <cctype>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

static int failures = 0;
static int tests_run = 0;
static int tests_passed = 0;
static const char *current_test = "";

// ---------------------------------------------------------------- repr

static std::string str_repr(const std::string &text) {
  std::string s = "\"";
  for (char c : text) {
    switch (c) {
    case '\n': s += "\\n"; break;
    case '\t': s += "\\t"; break;
    case '\r': s += "\\r"; break;
    case '\b': s += "\\b"; break;
    case '\0': s += "\\0"; break;
    case '"':  s += "\\\""; break;
    case '\\': s += "\\\\"; break;
    case ' ':  s += "\xC2\xB7"; break;
    default:
      if (std::isprint(static_cast<unsigned char>(c))) s += c;
      else {
        char buf[8];
        std::snprintf(buf, sizeof buf, "\\x%02X", c & 0xFF);
        s += buf;
      }
    }
  }
  return s + "\"";
}

static std::string sev_repr(plc::Severity s) {
  switch (s) {
    case plc::Severity::Error: return "Error";
    case plc::Severity::Warning: return "Warning";
    case plc::Severity::Note: return "Note";
  }
  return "?";
}

static std::string describe(const std::vector<plc::Diagnostic> &ds) {
  if (ds.empty()) return "<none>";
  std::string s;
  for (const auto &d : ds) {
    if (!s.empty()) s += " | ";
    s += sev_repr(d.severity);
    s += ": ";
    s += d.message;
  }
  return s;
}

// ---------------------------------------------------------------- macros

static void report(const char *file, int line, const std::string &what) {
  ++failures;
  std::cerr << "FAIL [" << current_test << "] " << file << ":" << line << "\n"
            << what << "\n";
}

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond))                                                               \
      report(__FILE__, __LINE__, std::string("  check failed: ") + #cond);     \
  } while (0)

#define CHECK_EQ(actual, expected)                                             \
  do {                                                                         \
    auto a_ = (actual);                                                        \
    auto b_ = (expected);                                                      \
    if (!(a_ == b_)) {                                                         \
      report(__FILE__, __LINE__,                                               \
             std::string("  expression: ") + #actual + "\n  expected:   " +    \
                 str_repr(std::to_string(b_)) + "\n  actual:     " +           \
                 str_repr(std::to_string(a_)));                                \
    }                                                                          \
  } while (0)

#define RUN(t)                                                                 \
  do {                                                                         \
    current_test = #t;                                                         \
    ++tests_run;                                                               \
    int before = failures;                                                     \
    std::cout << "\n========================================\n";               \
    std::cout << "[ RUN      ] " << current_test << "\n";                      \
    t();                                                                       \
    if (failures == before) {                                                  \
      ++tests_passed;                                                          \
      std::cout << "[       OK ] " << current_test << "\n";                    \
    } else {                                                                   \
      std::cout << "[  FAILED  ] " << current_test << "\n";                    \
    }                                                                          \
  } while (0)

// ---------------------------------------------------------------- harness

struct Parsed {
  plp::program_t program;
  std::vector<plc::Diagnostic> diags;
  std::unordered_map<plp::symbol_t, plp::value_t> symbols;
};

static Parsed parse(const std::string &text,
                    std::unordered_map<plp::symbol_t, plp::value_t> predef = {},
                    plp::OverwritePolicy policy = plp::OverwritePolicy::Overwrite,
                    bool case_sensitive = true,
                    plp::InspectionLevel level = plp::InspectionLevel::All) {
  std::istringstream in(text);
  plpp::Plpp pp(in);
  plc::Tokenizer tk(pp, /*file=*/1);

  plp::SymbolTableConfig scfg;
  scfg.predefined = std::move(predef);
  scfg.overwrite_policy = policy;
  scfg.case_sensitive = case_sensitive;

  plp::InspectorConfig icfg{level};
  plp::Parser p(tk, icfg, scfg);

  Parsed out;
  p.parse_program();
  out.program = p.get_program();
  out.diags = p.get_diagnostics();
  for (const auto &[k, v] : p.get_symbol_table().get_defined_symbols())
    out.symbols[k] = v;
  return out;
}

static bool has_error(const Parsed &p) {
  for (const auto &d : p.diags)
    if (d.severity == plc::Severity::Error) return true;
  return false;
}

static bool has_warning(const Parsed &p) {
  for (const auto &d : p.diags)
    if (d.severity == plc::Severity::Warning) return true;
  return false;
}

static bool contains_message(const Parsed &p, const std::string &needle) {
  for (const auto &d : p.diags)
    if (d.message.find(needle) != std::string::npos) return true;
  return false;
}

static void expect_clean(const Parsed &p) {
  if (has_error(p))
    report(__FILE__, __LINE__,
           "  unexpected error(s): " + describe(p.diags));
}

static void expect_error(const Parsed &p, const std::string &substr) {
  if (!has_error(p)) {
    report(__FILE__, __LINE__,
           "  expected an Error, got none\n  diags: " + describe(p.diags));
    return;
  }
  if (!contains_message(p, substr))
    report(__FILE__, __LINE__,
           "  expected error containing " + str_repr(substr) +
               "\n  diags: " + describe(p.diags));
}

// Safe symbol check: never throws.
static void check_symbol(const Parsed &p, const std::string &name,
                         plp::value_t want) {
  auto it = p.symbols.find(name);
  if (it == p.symbols.end()) {
    report(__FILE__, __LINE__,
           "  missing symbol " + str_repr(name) +
               "\n  diags: " + describe(p.diags));
    return;
  }
  if (it->second != want)
    report(__FILE__, __LINE__,
           "  symbol " + str_repr(name) + " expected " +
               std::to_string(want) + ", actual " +
               std::to_string(it->second));
}

static void check_no_symbol(const Parsed &p, const std::string &name) {
  if (p.symbols.contains(name))
    report(__FILE__, __LINE__,
           "  unexpected symbol " + str_repr(name) +
               "\n  diags: " + describe(p.diags));
}

// ---------------------------------------------------------------- happy path

static void test_decl_empty_address() {
  auto p = parse(".main\n");
  expect_clean(p);
  check_symbol(p, "main", 0);
}

static void test_decl_literal_dec() {
  auto p = parse(".main 0d42\n");
  expect_clean(p);
  check_symbol(p, "main", 42);
}

static void test_decl_literal_hex() {
  auto p = parse(".x 0xFF\n");
  expect_clean(p);
  check_symbol(p, "x", 0xFF);
}

static void test_decl_literal_bin() {
  auto p = parse(".mask 0b1010\n");
  expect_clean(p);
  check_symbol(p, "mask", 0b1010);
}

static void test_decl_literal_zero() {
  auto p = parse(".z 0d0\n");
  expect_clean(p);
  check_symbol(p, "z", 0);
}

static void test_decl_identifier_address_from_predefined() {
  auto p = parse(".x here\n", {{"here", 0x10}});
  expect_clean(p);
  check_symbol(p, "x", 0x10);
}

static void test_decl_alias_by_value() {
  auto p = parse(".a 0d7\n.b a\n");
  expect_clean(p);
  check_symbol(p, "a", 7);
  check_symbol(p, "b", 7);
}

// ---------------------------------------------------------------- errors

static void test_undefined_identifier_address() {
  auto p = parse(".x nope\n");
  expect_error(p, "nope");
  check_no_symbol(p, "x");
}

static void test_missing_identifier() {
  auto p = parse(".\n");
  CHECK(has_error(p));
}

static void test_double_period() {
  auto p = parse("..x\n");
  CHECK(has_error(p));
}

static void test_extra_token_after_address() {
  auto p = parse(".x 0d1 0d2\n");
  CHECK(has_error(p));
  check_no_symbol(p, "x");
}

static void test_bad_literal_prefix() {
  auto p = parse(".x 0h1\n");
  CHECK(has_error(p));
}

static void test_prefix_without_digits() {
  auto p = parse(".x 0x\n");
  CHECK(has_error(p));
}

// ---------------------------------------------------------------- warnings

static void test_literal_overflow_is_warning() {
  auto p = parse(".big 0xFFFFFFFFFFFFFFFFFF\n");
  CHECK(!has_error(p));
  CHECK(has_warning(p));
  check_symbol(p, "big", UINT32_MAX); // using value_t = uint32_t;
}

// ---------------------------------------------------------------- symbol table policy

static void test_redefinition_strict() {
  auto p = parse(".x 0d1\n.x 0d2\n", {}, plp::OverwritePolicy::Error);
  CHECK(has_error(p));
  check_symbol(p, "x", 1); // first wins
}

static void test_redefinition_overwrite() {
  auto p = parse(".x 0d1\n.x 0d2\n", {}, plp::OverwritePolicy::Overwrite);
  expect_clean(p);
  check_symbol(p, "x", 2);
}

static void test_case_sensitive_keeps_both() {
  auto p = parse(".Foo\n.foo\n", {}, plp::OverwritePolicy::Overwrite,
                 /*case_sensitive=*/true);
  expect_clean(p);
  CHECK(p.symbols.size() == 2u);
  CHECK(p.symbols.contains("Foo"));
  CHECK(p.symbols.contains("foo"));
}

static void test_case_insensitive_folds() {
  auto p = parse(".Foo\n", {}, plp::OverwritePolicy::Overwrite,
                 /*case_sensitive=*/false);
  expect_clean(p);
  CHECK(p.symbols.contains("foo"));
  CHECK(!p.symbols.contains("Foo"));
}

static void test_case_insensitive_collision_strict() {
  auto p = parse(".Foo\n.foo\n", {}, plp::OverwritePolicy::Error,
                 /*case_sensitive=*/false);
  CHECK(has_error(p));
}

static void test_too_long_identifier_is_warning() {
  std::string longname(300, 'a');
  auto p = parse("." + longname + "\n");
  CHECK(!has_error(p));
  CHECK(has_warning(p));
  check_no_symbol(p, longname);
}

// ---------------------------------------------------------------- whitespace / empty input

static void test_empty_input_is_clean() {
  auto p = parse("");
  expect_clean(p);
  CHECK(p.symbols.empty());
  CHECK(p.program.empty());
}

static void test_blank_lines_are_clean() {
  auto p = parse("\n\n\n");
  expect_clean(p);
  CHECK(p.symbols.empty());
}

static void test_comment_only_lines_are_clean() {
  auto p = parse("; c1\n; c2\n");
  expect_clean(p);
  CHECK(p.symbols.empty());
}

static void test_trailing_line_without_newline() {
  auto p = parse(".x 0d5");
  expect_clean(p);
  check_symbol(p, "x", 5);
}

int main() {
  RUN(test_decl_empty_address);
  RUN(test_decl_literal_dec);
  RUN(test_decl_literal_hex);
  RUN(test_decl_literal_bin);
  RUN(test_decl_literal_zero);
  RUN(test_decl_identifier_address_from_predefined);
  RUN(test_decl_alias_by_value);

  RUN(test_undefined_identifier_address);
  RUN(test_missing_identifier);
  RUN(test_double_period);
  // RUN(test_extra_token_after_address); // depends on bnf
  RUN(test_bad_literal_prefix);
  RUN(test_prefix_without_digits);

  RUN(test_literal_overflow_is_warning);

  RUN(test_redefinition_strict);
  RUN(test_redefinition_overwrite);
  RUN(test_case_sensitive_keeps_both);
  RUN(test_case_insensitive_folds);
  RUN(test_case_insensitive_collision_strict);
  RUN(test_too_long_identifier_is_warning);

  RUN(test_empty_input_is_clean);
  RUN(test_blank_lines_are_clean);
  RUN(test_comment_only_lines_are_clean);
  RUN(test_trailing_line_without_newline);

  if (failures) {
    std::cerr << "\n" << failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "all parser declaration tests passed\n";
  return 0;
}
