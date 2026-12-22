// parser_decl_test.cpp

#include "../../include/pl/compiler/preprocessor/plpp.hpp"
#include "../../include/pl/compiler/tokenizer/tokenizer.hpp"
#include "../../include/pl/compiler/parser/parser.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// ---------------------------------------------------------------- harness

struct Parsed {
    plp::program_t program;
    std::vector<plc::Diagnostic> diags;
    std::unordered_map<plp::symbol_t, plp::value_t> symbols;
};

static Parsed parse(
    const std::string &text,
    std::unordered_map<plp::symbol_t, plp::value_t> predef = {},
    plp::OverwritePolicy policy = plp::OverwritePolicy::Overwrite,
    bool case_sensitive = true,
    plp::InspectionLevel level = plp::InspectionLevel::All
) {
    std::istringstream in(text);
    plpp::Plpp pp(in);
    plc::Tokenizer tk(pp, /*file=*/1);

    plp::SymbolTableConfig scfg;
    scfg.predefined = std::move(predef);
    scfg.overwrite_policy = policy;
    scfg.case_sensitive = case_sensitive;

    plp::InspectorConfig icfg{level};
    plp::Parser parser(tk, icfg, scfg);

    Parsed out;
    parser.parse_program();

    out.program = parser.get_program();
    out.diags = parser.get_diagnostics();

    for (const auto &[key, value] :
         parser.get_symbol_table().get_defined_symbols()) {
        out.symbols[key] = value;
    }

    return out;
}

static bool has_error(const Parsed &p) {
    for (const auto &d : p.diags) {
        if (d.severity == plc::Severity::Error)
            return true;
    }
    return false;
}

static bool has_warning(const Parsed &p) {
    for (const auto &d : p.diags) {
        if (d.severity == plc::Severity::Warning)
            return true;
    }
    return false;
}

static bool contains_message(const Parsed &p, const std::string &needle) {
    for (const auto &d : p.diags) {
        if (d.message.find(needle) != std::string::npos)
            return true;
    }
    return false;
}

static std::string describe(const Parsed &p) {
    if (p.diags.empty())
        return "<none>";

    std::string result;

    for (const auto &d : p.diags) {
        if (!result.empty())
            result += " | ";

        switch (d.severity) {
        case plc::Severity::Error:
            result += "Error";
            break;
        case plc::Severity::Warning:
            result += "Warning";
            break;
        case plc::Severity::Note:
            result += "Note";
            break;
        }

        result += ": " + d.message;
    }

    return result;
}

static void expect_clean(const Parsed &p) {
    EXPECT_FALSE(has_error(p)) << "Unexpected diagnostics: " << describe(p);
}

static void expect_error(const Parsed &p, const std::string &substr) {
    ASSERT_TRUE(has_error(p))
        << "Expected an Error, got none. Diagnostics: " << describe(p);

    EXPECT_TRUE(contains_message(p, substr))
        << "Expected error containing \"" << substr
        << "\". Diagnostics: " << describe(p);
}

static void check_symbol(
    const Parsed &p,
    const std::string &name,
    plp::value_t expected
) {
    const auto it = p.symbols.find(name);

    ASSERT_NE(it, p.symbols.end())
        << "Missing symbol \"" << name
        << "\". Diagnostics: " << describe(p);

    EXPECT_EQ(it->second, expected)
        << "Unexpected value of symbol \"" << name << "\"";
}

static void check_no_symbol(const Parsed &p, const std::string &name) {
    EXPECT_FALSE(p.symbols.contains(name))
        << "Unexpected symbol \"" << name
        << "\". Diagnostics: " << describe(p);
}

// ---------------------------------------------------------------- happy path
// ---------------------------------------------------------------- declaration grammar
// declaration := . identifier [identifier | literal]

TEST(ParserDeclaration, AcceptsDeclarationWithoutAddress) {
    auto p = parse(".main\n");

    expect_clean(p);
    check_symbol(p, "main", 0);
}

TEST(ParserDeclaration, AcceptsIdentifierAddress) {
    auto p = parse(".x here\n", {{"here", 0x10}});

    expect_clean(p);
    check_symbol(p, "x", 0x10);
}

TEST(ParserDeclaration, AcceptsLiteralAddress) {
    auto p = parse(".main 0d42\n");

    expect_clean(p);
    check_symbol(p, "main", 42);
}

// ---------------------------------------------------------------- literal forms

TEST(ParserDeclaration, AcceptsHexadecimalLiteral) {
    auto p = parse(".x 0xFF\n");

    expect_clean(p);
    check_symbol(p, "x", 0xFF);
}

TEST(ParserDeclaration, AcceptsBinaryLiteral) {
    auto p = parse(".mask 0b1010\n");

    expect_clean(p);
    check_symbol(p, "mask", 0b1010);
}

TEST(ParserDeclaration, AcceptsZeroLiteral) {
    auto p = parse(".z 0d0\n");

    expect_clean(p);
    check_symbol(p, "z", 0);
}

// ---------------------------------------------------------------- invalid grammar

TEST(ParserDeclaration, RejectsMissingIdentifier) {
    auto p = parse(".\n");

    EXPECT_TRUE(has_error(p));
}

TEST(ParserDeclaration, RejectsUnexpectedTokenAfterPeriod) {
    auto p = parse("..x\n");

    EXPECT_TRUE(has_error(p));
}

TEST(ParserDeclaration, RejectsExtraTokenAfterAddress) {
    auto p = parse(".x 0d1 extra\n");

    EXPECT_TRUE(has_error(p));
}

// ---------------------------------------------------------------- address resolution

TEST(ParserDeclaration, ResolvesPreviouslyDefinedIdentifier) {
    auto p = parse(
        ".a 0d7\n"
        ".b a\n"
    );

    expect_clean(p);
    check_symbol(p, "a", 7);
    check_symbol(p, "b", 7);
}

TEST(ParserDeclaration, RejectsUndefinedIdentifierAddress) {
    auto p = parse(".x nope\n");

    expect_error(p, "nope");
    check_no_symbol(p, "x");
}

// ---------------------------------------------------------------- literal diagnostics

TEST(ParserDeclaration, RejectsUnsupportedLiteralPrefix) {
    auto p = parse(".x 0h1\n");

    EXPECT_TRUE(has_error(p));
}

TEST(ParserDeclaration, RejectsLiteralWithoutDigits) {
    auto p = parse(".x 0x\n");

    EXPECT_TRUE(has_error(p));
}

TEST(ParserDeclaration, ReportsLiteralOverflowAsWarning) {
    auto p = parse(".big 0xFFFFFFFFFFFFFFFFFF\n");

    EXPECT_FALSE(has_error(p));
    EXPECT_TRUE(has_warning(p));
    check_symbol(p, "big", UINT32_MAX);
}

// ---------------------------------------------------------------- symbol table

TEST(ParserDeclaration, RejectsRedefinitionWithStrictPolicy) {
    auto p = parse(
        ".x 0d1\n"
        ".x 0d2\n",
        {},
        plp::OverwritePolicy::Error
    );

    EXPECT_TRUE(has_error(p));
    check_symbol(p, "x", 1);
}

TEST(ParserDeclaration, OverwritesRedefinedSymbol) {
    auto p = parse(
        ".x 0d1\n"
        ".x 0d2\n",
        {},
        plp::OverwritePolicy::Overwrite
    );

    expect_clean(p);
    check_symbol(p, "x", 2);
}

TEST(ParserDeclaration, KeepsCaseSensitiveIdentifiersSeparate) {
    auto p = parse(
        ".Foo\n"
        ".foo\n",
        {},
        plp::OverwritePolicy::Overwrite,
        true
    );

    expect_clean(p);

    EXPECT_EQ(p.symbols.size(), 2u);
    EXPECT_TRUE(p.symbols.contains("Foo"));
    EXPECT_TRUE(p.symbols.contains("foo"));
}

TEST(ParserDeclaration, FoldsIdentifiersWhenCaseInsensitive) {
    auto p = parse(
        ".Foo\n",
        {},
        plp::OverwritePolicy::Overwrite,
        false
    );

    expect_clean(p);

    EXPECT_TRUE(p.symbols.contains("foo"));
    EXPECT_FALSE(p.symbols.contains("Foo"));
}

TEST(ParserDeclaration, ReportsCaseInsensitiveRedefinition) {
    auto p = parse(
        ".Foo\n"
        ".foo\n",
        {},
        plp::OverwritePolicy::Error,
        false
    );

    EXPECT_TRUE(has_error(p));
}

TEST(ParserDeclaration, WarnsAboutOverlongIdentifier) {
    const std::string longname(300, 'a');
    auto p = parse("." + longname + "\n");

    EXPECT_FALSE(has_error(p));
    EXPECT_TRUE(has_warning(p));
    check_no_symbol(p, longname);
}

// ---------------------------------------------------------------- input handling

TEST(ParserDeclaration, AcceptsLineWithoutTrailingNewline) {
    auto p = parse(".x 0d5");

    expect_clean(p);
    check_symbol(p, "x", 5);
}

TEST(ParserDeclaration, EmptyInputIsClean) {
    auto p = parse("");

    expect_clean(p);

    EXPECT_TRUE(p.symbols.empty());
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserDeclaration, BlankLinesAreClean) {
    auto p = parse("\n\n\n");

    expect_clean(p);
    EXPECT_TRUE(p.symbols.empty());
}

TEST(ParserDeclaration, CommentOnlyLinesAreClean) {
    auto p = parse(
        "; first comment\n"
        "; second comment\n"
    );

    expect_clean(p);
    EXPECT_TRUE(p.symbols.empty());
}
