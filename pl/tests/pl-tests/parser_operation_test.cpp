
#include "../../include/pl/compiler/preprocessor/plpp.hpp"
#include "../../include/pl/compiler/tokenizer/tokenizer.hpp"
#include "../../include/pl/compiler/parser/parser.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// ---------------------------------------------------------------- harness
// (see parser_decl_test.cpp)

struct Parsed {
    plp::program_t program;
    std::vector<plc::Diagnostic> diags;
    std::unordered_map<plp::symbol_t, plp::value_t> symbols;
};

static const char *token_category_name(plc::TokenCategory category) {
    switch (category) {
    case plc::TokenCategory::Eof:         return "Eof";
    case plc::TokenCategory::Eol:         return "Eol";
    case plc::TokenCategory::Space:       return "Space";
    case plc::TokenCategory::Unknown:     return "Unknown";
    case plc::TokenCategory::Identifier:  return "Identifier";
    case plc::TokenCategory::Keyword:     return "Keyword";
    case plc::TokenCategory::Comma:       return "Comma";
    case plc::TokenCategory::Column:      return "Column";
    case plc::TokenCategory::Semicolumn:  return "Semicolumn";
    case plc::TokenCategory::Directive:   return "Directive";
    case plc::TokenCategory::lBracket:    return "lBracket";
    case plc::TokenCategory::rBracket:    return "rBracket";
    case plc::TokenCategory::lfBracket:   return "lfBracket";
    case plc::TokenCategory::rfBracket:   return "rfBracket";
    case plc::TokenCategory::lsBracket:   return "lsBracket";
    case plc::TokenCategory::rsBracket:   return "rsBracket";
    case plc::TokenCategory::Period:      return "Period";
    case plc::TokenCategory::Literal:     return "Literal";
    }

    return "Unknown";
}

static const char *value_category_name(pl::ValueCategory category) {
    switch (category) {
    case pl::ValueCategory::Literal:  return "Literal";
    case pl::ValueCategory::Variable: return "Variable";
    case pl::ValueCategory::None:     return "None";
    }

    return "Unknown";
}

static const char *opcode_name(pl::OpCode opcode) {
    switch (opcode) {
    case pl::OpCode::End:           return "End";
    case pl::OpCode::AddLiteral:    return "AddLiteral";
    case pl::OpCode::AddVar:        return "AddVar";
    case pl::OpCode::MulLiteral:    return "MulLiteral";
    case pl::OpCode::MulVar:        return "MulVar";
    case pl::OpCode::DivLiteral:    return "DivLiteral";
    case pl::OpCode::DivVar:        return "DivVar";
    case pl::OpCode::EqualLiteral:  return "EqualLiteral";
    case pl::OpCode::EqualVar:      return "EqualVar";
    case pl::OpCode::LessLiteral:   return "LessLiteral";
    case pl::OpCode::LessVar:       return "LessVar";
    case pl::OpCode::RightLiteral:  return "RightLiteral";
    case pl::OpCode::RightVar:      return "RightVar";
    case pl::OpCode::LeftLiteral:   return "LeftLiteral";
    case pl::OpCode::LeftVar:       return "LeftVar";
    case pl::OpCode::WriteLiteral:  return "WriteLiteral";
    case pl::OpCode::WriteVar:      return "WriteVar";
    case pl::OpCode::Print:         return "Print";
    case pl::OpCode::Read:          return "Read";
    case pl::OpCode::JumpLiteral:   return "JumpLiteral";
    case pl::OpCode::JumpVar:       return "JumpVar";
    case pl::OpCode::SwitchLiteral: return "SwitchLiteral";
    case pl::OpCode::SwitchVar:     return "SwitchVar";
    case pl::OpCode::JumpIf:        return "JumpIf";
    }

    return "Unknown";
}

static void print_tokens(const std::string &text) {
    std::istringstream in(text);
    plpp::Plpp pp(in);
    plc::Tokenizer tk(pp, /*file=*/1);

    std::cout << "\n========== TOKENS ==========\n";

    for (;;) {
        const plc::Token token = tk.next();

        std::cout
            << '[' << token.position.local.line
            << ':' << token.position.local.column << "] "
            << token_category_name(token.category)
            << " ";

        switch (token.category) {
        case plc::TokenCategory::Eol:
            std::cout << "<EOL>";
            break;

        case plc::TokenCategory::Eof:
            std::cout << "<EOF>";
            break;

        default:
            std::cout << std::quoted(token.lexeme);
            break;
        }

        std::cout << '\n';

        if (token.category == plc::TokenCategory::Eof)
            break;
    }

    std::cout << "============================\n";
}

static void print_program(const plp::program_t &program) {
    std::cout << "\n========== PROGRAM ==========\n";

    if (program.empty())
        std::cout << "<empty>\n";

    for (std::size_t i = 0; i < program.size(); ++i) {
        const auto &op = program[i];

        std::cout
            << '[' << i << "] "
            << opcode_name(op.op)
            << " (0x" << std::hex
            << static_cast<unsigned>(op.op)
            << std::dec << ')';

        const auto print_arg = [](const char *name, const plp::arg_t &arg) {
            if (arg.second == pl::ValueCategory::None)
                return;

            std::cout
                << ' ' << name << '=' << arg.first
                << " [" << value_category_name(arg.second) << ']';
        };

        print_arg("arg1", op.arg1);
        print_arg("arg2", op.arg2);

        std::cout << '\n';
    }

    std::cout << "=============================\n";
}

static Parsed parse(
    const std::string &text,
    std::unordered_map<plp::symbol_t, plp::value_t> predef = {},
    plp::OverwritePolicy policy = plp::OverwritePolicy::Overwrite,
    bool case_sensitive = true,
    plp::InspectionLevel level = plp::InspectionLevel::All
) {
    // First pass: tokenize input for debugging.
    print_tokens(text);

    // Second pass: parse the original input.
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

    print_program(out.program);

    return out;
}

static bool has_error(const Parsed &p) {
    for (const auto &d : p.diags)
        if (d.severity == plc::Severity::Error)
            return true;
    return false;
}

static bool has_warning(const Parsed &p) {
    for (const auto &d : p.diags)
        if (d.severity == plc::Severity::Warning)
            return true;
    return false;
}

static bool contains_message(const Parsed &p, const std::string &needle) {
    for (const auto &d : p.diags)
        if (d.message.find(needle) != std::string::npos)
            return true;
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
        case plc::Severity::Error:   result += "Error";   break;
        case plc::Severity::Warning: result += "Warning"; break;
        case plc::Severity::Note:    result += "Note";    break;
        }

        result += ": " + d.message;
    }

    return result;
}

static void expect_clean(const Parsed &p) {
    EXPECT_FALSE(has_error(p))
        << "Unexpected diagnostics: " << describe(p);
}

static void expect_error(const Parsed &p, const std::string &substr) {
    ASSERT_TRUE(has_error(p))
        << "Expected an Error, got none. Diagnostics: " << describe(p);

    EXPECT_TRUE(contains_message(p, substr))
        << "Expected error containing \"" << substr
        << "\". Diagnostics: " << describe(p);
}

static plp::Operation only_op(const Parsed &p) {
    if (p.program.size() != 1) {
        ADD_FAILURE()
            << "Expected exactly one operation. Got "
            << p.program.size()
            << ". Diagnostics: " << describe(p);
        return {};
    }

    return p.program.front();
}

// ---------------------------------------------------------------- helpers

static void expect_arg(
    const plp::arg_t &arg,
    plabi::value_t value,
    pl::ValueCategory category
) {
    EXPECT_EQ(arg.first, value);
    EXPECT_EQ(arg.second, category);
}

// ---------------------------------------------------------------- happy path

TEST(ParserOperation, AcceptsEndWithoutArguments) {
    auto p = parse("end\n");

    expect_clean(p);
    ASSERT_EQ(p.program.size(), 1u);
    EXPECT_EQ(p.program[0].op, pl::OpCode::End);
}

TEST(ParserOperation, AcceptsPrintWithVariable) {
    auto p = parse(
        ".letter 0d1\n"
        "print letter\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::Print);
    expect_arg(op.arg1, 1, pl::ValueCategory::Variable);
    EXPECT_EQ(op.arg2.second, pl::ValueCategory::None);
}

TEST(ParserOperation, AcceptsReadWithLiteral) {
    auto p = parse("read 0d32\n");

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::Read);
    expect_arg(op.arg1, 32, pl::ValueCategory::Literal);
}

TEST(ParserOperation, AcceptsAddVariableLiteral) {
    auto p = parse(
        ".x 0d5\n"
        "add x 0d2\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::AddLiteral);
    expect_arg(op.arg1, 5, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 2, pl::ValueCategory::Literal);
}

TEST(ParserOperation, AcceptsAddVariableVariable) {
    auto p = parse(
        ".x 0d5\n"
        ".y 0d9\n"
        "add x y\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::AddVar);
    expect_arg(op.arg1, 5, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 9, pl::ValueCategory::Variable);
}

TEST(ParserOperation, AcceptsEqualVariableLiteral) {
    auto p = parse(
        ".x 0d7\n"
        "eq x 0d7\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::EqualLiteral);
    expect_arg(op.arg1, 7, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 7, pl::ValueCategory::Literal);
}

TEST(ParserOperation, AcceptsEqualVariableVariable) {
    auto p = parse(
        ".x 0d1\n"
        ".y 0d2\n"
        "eq x y\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::EqualVar);
    expect_arg(op.arg1, 1, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 2, pl::ValueCategory::Variable);
}

TEST(ParserOperation, AcceptsJumpLiteral) {
    auto p = parse("jmp 0d10\n");

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::JumpLiteral);
    expect_arg(op.arg1, 10, pl::ValueCategory::Literal);
}

TEST(ParserOperation, AcceptsJumpVariable) {
    auto p = parse(
        ".target 0d10\n"
        "jmp target\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::JumpVar);
    expect_arg(op.arg1, 10, pl::ValueCategory::Variable);
}

TEST(ParserOperation, AcceptsWriteVariableLiteralOperands) {
    auto p = parse(
        ".x 0d1\n"
        "write x 0d2\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::WriteLiteral);
    expect_arg(op.arg1, 1, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 2, pl::ValueCategory::Literal);
}

TEST(ParserOperation, AcceptsWriteVariableVariableOperands) {
    auto p = parse(
        ".x 0d1\n"
        ".y 0d2\n"
        "write x y\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::WriteVar);
    expect_arg(op.arg1, 1, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 2, pl::ValueCategory::Variable);
}

TEST(ParserOperation, AcceptsBinaryLiteralForms) {
    auto p = parse(
        ".x 0d5\n"
        "add x 0xFF\n"
        "add x 0b1010\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 2u);

    EXPECT_EQ(p.program[0].op, pl::OpCode::AddLiteral);
    expect_arg(p.program[0].arg1, 5, pl::ValueCategory::Variable);
    expect_arg(p.program[0].arg2, 0xFF, pl::ValueCategory::Literal);

    EXPECT_EQ(p.program[1].op, pl::OpCode::AddLiteral);
    expect_arg(p.program[1].arg1, 5, pl::ValueCategory::Variable);
    expect_arg(p.program[1].arg2, 0b1010, pl::ValueCategory::Literal);
}

// ---------------------------------------------------------------- multi-line programs

TEST(ParserOperation, KeepsProgramOrder) {
    auto p = parse(
        ".x 0d1\n"
        ".y 0d2\n"
        "add x 0d1\n"
        "print x\n"
        "end\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 3u);
    EXPECT_EQ(p.program[0].op, pl::OpCode::AddLiteral);
    EXPECT_EQ(p.program[1].op, pl::OpCode::Print);
    EXPECT_EQ(p.program[2].op, pl::OpCode::End);
}

TEST(ParserOperation, ProgramIsEmptyForDeclarationsOnly) {
    auto p = parse(
        ".x 0d1\n"
        ".y 0d2\n"
    );

    expect_clean(p);
    EXPECT_TRUE(p.program.empty());
}

// ---------------------------------------------------------------- grammar errors

TEST(ParserOperation, RejectsUnknownMnemonic) {
    auto p = parse("frobnicate 0d1\n");

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsMoreOperandsThanGrammarAllows) {
    auto p = parse(
        ".x 0d1\n"
        "print x 0d2 0d3\n"
    );

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsTooFewOperands) {
    auto p = parse(
        ".x 0d1\n"
        "add x\n"
    );

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsZeroOperandsForBinaryOp) {
    auto p = parse("add\n");

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsOperandForEnd) {
    auto p = parse("end 0d1\n");

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

// ---------------------------------------------------------------- value resolution

TEST(ParserOperation, RejectsUndefinedVariableOperand) {
    auto p = parse("add ghost 0d1\n");

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsUndefinedVariableInSecondVariableSlot) {
    auto p = parse(
        ".x 0d1\n"
        "add x ghost\n"
    );

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsLiteralInVariableSlot) {
    auto p = parse("add 0d1 0d2\n");

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsVariableInLiteralSlot) {
    auto p = parse(
        ".x 0d1\n"
        "read x\n"
    );

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsOldWriteOperandOrder) {
    auto p = parse(
        ".x 0d1\n"
        "write 0d2 x\n"
    );

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, ResolvesPredefinedVariables) {
    auto p = parse(
        "add dst preset\n",
        {
            {"dst", 0x10},
            {"preset", 0x20}
        }
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::AddVar);
    expect_arg(op.arg1, 0x10, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 0x20, pl::ValueCategory::Variable);
}

TEST(ParserOperation, CaseInsensitiveVariableLookup) {
    auto p = parse(
        ".FOO 0d9\n"
        "add foo 0d1\n",
        {},
        plp::OverwritePolicy::Overwrite,
        false
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::AddLiteral);
    expect_arg(op.arg1, 9, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 1, pl::ValueCategory::Literal);
}

// ---------------------------------------------------------------- literal diagnostics

TEST(ParserOperation, RejectsUnsupportedLiteralPrefix) {
    auto p = parse("read 0h1\n");

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, RejectsLiteralWithoutDigits) {
    auto p = parse("read 0x\n");

    EXPECT_TRUE(has_error(p));
    EXPECT_TRUE(p.program.empty());
}

TEST(ParserOperation, ReportsLiteralOverflowAsWarningButKeepsOp) {
    auto p = parse("read 0xFFFFFFFFFFFFFFFFFF\n");

    EXPECT_FALSE(has_error(p));
    EXPECT_TRUE(has_warning(p));

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::Read);
    EXPECT_EQ(op.arg1.first, UINT32_MAX);
    EXPECT_EQ(op.arg1.second, pl::ValueCategory::Literal);
}

// ---------------------------------------------------------------- input handling

TEST(ParserOperation, AcceptsLineWithoutTrailingNewline) {
    auto p = parse("end");

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 1u);
    EXPECT_EQ(p.program[0].op, pl::OpCode::End);
}

TEST(ParserOperation, BlankLinesDoNotProduceOps) {
    auto p = parse("\n\nend\n\n");

    expect_clean(p);
    ASSERT_EQ(p.program.size(), 1u);
    EXPECT_EQ(p.program[0].op, pl::OpCode::End);
}

TEST(ParserOperation, CommentsDoNotProduceOps) {
    auto p = parse(
        "; comment\n"
        "end\n"
        "; trailing\n"
    );

    expect_clean(p);
    ASSERT_EQ(p.program.size(), 1u);
    EXPECT_EQ(p.program[0].op, pl::OpCode::End);
}

// ---------------------------------------------------------------- signature coverage

TEST(ParserOperation, RecognizesPrintJumpAndSwitch) {
    auto p = parse(
        ".x 0d1\n"
        "print x\n"
        "jmp 0d10\n"
        "switch 0d1\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 3u);

    EXPECT_EQ(p.program[0].op, pl::OpCode::Print);
    expect_arg(p.program[0].arg1, 1, pl::ValueCategory::Variable);

    EXPECT_EQ(p.program[1].op, pl::OpCode::JumpLiteral);
    expect_arg(p.program[1].arg1, 10, pl::ValueCategory::Literal);

    EXPECT_EQ(p.program[2].op, pl::OpCode::SwitchLiteral);
    expect_arg(p.program[2].arg1, 1, pl::ValueCategory::Literal);
}

TEST(ParserOperation, RecognizesJumpAndSwitchVariableOps) {
    auto p = parse(
        ".x 0d1\n"
        "jmp x\n"
        "switch x\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 2u);

    EXPECT_EQ(p.program[0].op, pl::OpCode::JumpVar);
    EXPECT_EQ(p.program[1].op, pl::OpCode::SwitchVar);

    expect_arg(p.program[0].arg1, 1, pl::ValueCategory::Variable);
    expect_arg(p.program[1].arg1, 1, pl::ValueCategory::Variable);
}

TEST(ParserOperation, RecognizesJumpIfWithTwoVariableOperands) {
    auto p = parse(
        ".condition 0d1\n"
        ".target 0d2\n"
        "jnz condition target\n"
    );

    expect_clean(p);

    const auto &op = only_op(p);

    EXPECT_EQ(op.op, pl::OpCode::JumpIf);
    expect_arg(op.arg1, 1, pl::ValueCategory::Variable);
    expect_arg(op.arg2, 2, pl::ValueCategory::Variable);
}

TEST(ParserOperation, RecognizesAllShifts) {
    auto p = parse(
        ".x 0d1\n"
        "back 0d1\n"
        "back x\n"
        "skip 0d1\n"
        "skip x\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 4u);

    EXPECT_EQ(p.program[0].op, pl::OpCode::LeftLiteral);
    EXPECT_EQ(p.program[1].op, pl::OpCode::LeftVar);
    EXPECT_EQ(p.program[2].op, pl::OpCode::RightLiteral);
    EXPECT_EQ(p.program[3].op, pl::OpCode::RightVar);

    expect_arg(p.program[0].arg1, 1, pl::ValueCategory::Literal);
    expect_arg(p.program[1].arg1, 1, pl::ValueCategory::Variable);
    expect_arg(p.program[2].arg1, 1, pl::ValueCategory::Literal);
    expect_arg(p.program[3].arg1, 1, pl::ValueCategory::Variable);
}

TEST(ParserOperation, RecognizesAllArithmeticBinaryOps) {
    auto p = parse(
        ".x 0d1\n"
        ".y 0d2\n"
        "add x 0d2\n"
        "add x y\n"
        "mul x 0d2\n"
        "mul x y\n"
        "div x 0d2\n"
        "div x y\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 6u);

    EXPECT_EQ(p.program[0].op, pl::OpCode::AddLiteral);
    EXPECT_EQ(p.program[1].op, pl::OpCode::AddVar);
    EXPECT_EQ(p.program[2].op, pl::OpCode::MulLiteral);
    EXPECT_EQ(p.program[3].op, pl::OpCode::MulVar);
    EXPECT_EQ(p.program[4].op, pl::OpCode::DivLiteral);
    EXPECT_EQ(p.program[5].op, pl::OpCode::DivVar);

    for (std::size_t i = 0; i < p.program.size(); ++i) {
        expect_arg(
            p.program[i].arg1,
            1,
            pl::ValueCategory::Variable
        );

        EXPECT_EQ(
            p.program[i].arg2.second,
            i % 2 == 0
                ? pl::ValueCategory::Literal
                : pl::ValueCategory::Variable
        );
    }
}

TEST(ParserOperation, RecognizesComparisonOps) {
    auto p = parse(
        ".x 0d1\n"
        ".y 0d2\n"
        "eq x 0d1\n"
        "eq x y\n"
        "lt x 0d1\n"
        "lt x y\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 4u);

    EXPECT_EQ(p.program[0].op, pl::OpCode::EqualLiteral);
    EXPECT_EQ(p.program[1].op, pl::OpCode::EqualVar);
    EXPECT_EQ(p.program[2].op, pl::OpCode::LessLiteral);
    EXPECT_EQ(p.program[3].op, pl::OpCode::LessVar);

    for (const auto &op : p.program)
        EXPECT_EQ(op.arg1.second, pl::ValueCategory::Variable);

    EXPECT_EQ(p.program[0].arg2.second, pl::ValueCategory::Literal);
    EXPECT_EQ(p.program[1].arg2.second, pl::ValueCategory::Variable);
    EXPECT_EQ(p.program[2].arg2.second, pl::ValueCategory::Literal);
    EXPECT_EQ(p.program[3].arg2.second, pl::ValueCategory::Variable);
}

TEST(ParserOperation, RecognizesWriteOps) {
    auto p = parse(
        ".x 0d1\n"
        ".y 0d2\n"
        "write x 0d5\n"
        "write x y\n"
    );

    expect_clean(p);

    ASSERT_EQ(p.program.size(), 2u);

    EXPECT_EQ(p.program[0].op, pl::OpCode::WriteLiteral);
    EXPECT_EQ(p.program[1].op, pl::OpCode::WriteVar);

    expect_arg(p.program[0].arg1, 1, pl::ValueCategory::Variable);
    expect_arg(p.program[0].arg2, 5, pl::ValueCategory::Literal);

    expect_arg(p.program[1].arg1, 1, pl::ValueCategory::Variable);
    expect_arg(p.program[1].arg2, 2, pl::ValueCategory::Variable);
}
