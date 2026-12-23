#pragma once

#include "../../ir/signatures.hpp"
#include "../diagnostics/diagnostic.hpp"
#include "../diagnostics/errors.hpp"
#include "../mnemonic.hpp"
#include "../pipeline/dumps.hpp"
#include "args.hpp"
#include "ast.hpp"
#include "bnf.hpp"
#include "inspector.hpp"
#include "semantics.hpp"
#include "symbols.hpp"

#include <boost/json.hpp>

#include <span>
#include <variant>
#include <vector>

namespace plp {

struct ParserContext {
  SymbolTable symbol_table;
  token_t opToken;
};

class Parser {
  plc::Tokenizer &tokenizer;
  ParserContext context;
  ValueResolver value_resolver;
  Inspector inspector;
  program_t program;

  bool dump = false;
  plc::ParsingDumper *dump_stream = nullptr;

  std::vector<token_t> line;
  bool eof_seen = false;

  pl::OpSignature parse_signature(ArgsLine args) {
    token_t current;

    pl::OpSignature res{
        .argc = 0, .args = {pl::ValueCategory::None, pl::ValueCategory::None}};

    while (args.next(current)) {
      if (res.argc < pl::max_arg_count)
        res.args[res.argc] = categorize_value(current);

      ++res.argc;
    }

    return res;
  }

  void fill_line() {
    do {
      this->line.clear();
      plc::Token last = this->tokenizer.next();
      while (last.category != plc::TokenCategory::Eol) {
        if (last.category == plc::TokenCategory::Eof) {
          this->eof_seen = true;
          return;
        }

        if (last.category != plc::TokenCategory::Space)
          this->line.push_back(last);

        last = this->tokenizer.next();
      }
    } while (this->line.empty() && !this->eof_seen);
  }

  std::optional<Declaration> parse_declaration(plc::Diagnostic &what) {
    if (this->line.size() < 2) {
      what = plc::Diagnostic{.severity = plc::Severity::Error,
                             .code = plc::unexpected_end,
                             .span = this->line[0].position,
                             .message = "expected identifier"};
      return std::nullopt;
    }

    Declaration declaration{.identifier = {}, .address = 0};
    plc::Token symbol = this->line[1];

    if (symbol.category != plc::TokenCategory::Identifier) {
      what = plc::Diagnostic{
          .severity = plc::Severity::Error,
          .code = plc::unexpected_token,
          .span = symbol.position,
          .message =
              std::format("expected identifier, given '{}'", symbol.lexeme)};
      return std::nullopt;
    }
    declaration.identifier = symbol.lexeme;

    // current default address value case
    // .main e.g.
    if (this->line.size() == 2) {
      declaration.address =
          plabi::value_t(this->program.size() * plabi::command_size);
      return declaration;
    }

    if (this->line.size() < 3) {
      what = plc::Diagnostic{.severity = plc::Severity::Error,
                             .code = plc::unexpected_end,
                             .span = this->line[0].position,
                             .message = "expected identifier or literal"};
      return std::nullopt;
    }

    plc::Token address_arg = this->line[2];
    switch (address_arg.category) {
    case plc::TokenCategory::Identifier: {
      if (this->context.symbol_table.is_defined(address_arg.lexeme)) {
        plabi::value_t value =
            this->context.symbol_table.get_defined_symbols().at(
                address_arg.lexeme);
        declaration.address = value;
        return declaration;
      }
      what = plc::Diagnostic{
          .severity = plc::Severity::Error,
          .code = plc::undefined_symbol,
          .span = address_arg.position,
          .message = std::format("invalid symbol '{}'", address_arg.lexeme)};
      return std::nullopt;
    } break;
    case plc::TokenCategory::Literal: {
      std::optional<plabi::value_t> address =
          this->value_resolver.resolve_literal(address_arg, what);
      if (!address.has_value())
        return std::nullopt;
      declaration.address = address.value();
      return declaration;
    } break;
    default:
      what = plc::Diagnostic{
          .severity = plc::Severity::Error,
          .code = plc::unexpected_token,
          .span = address_arg.position,
          .message = std::format("unexpected token: '{}'", address_arg.lexeme),
      };
      return std::nullopt;
    }
  }

  std::optional<Operation> parse_operation(plc::Diagnostic &what) {
    this->context.opToken = this->line[0];

    auto sign = this->parse_signature(
        ArgsLine(std::span{this->line}.subspan(1, this->line.size() - 1)));

    if (sign.argc > pl::max_arg_count) {
      plc::Diagnostic what{.severity = plc::Severity::Error,
                           .code = plc::invalid_call,
                           .span = this->context.opToken.position,
                           .message = "too many operands for a call",
                           .notes = {std::format("see the signature of {}",
                                                 this->context.opToken.lexeme)},
                           .fix = std::nullopt};
      this->inspector.note(what);
      return std::nullopt;
    }

    auto opcode = plc::mnemonic_to_opcode(
        plc::is_keyword(this->context.opToken.lexeme), sign);

    if (!opcode) {
      what = plc::Diagnostic{
          .severity = plc::Severity::Error,
          .code = plc::invalid_call,
          .span = this->context.opToken.position,
          .message = "operand types do not match the mnemonic signature",
          .fix = std::format("see the {} signature",
                             this->context.opToken.lexeme)};

      return std::nullopt;
    }

    if (this->line.size() != 1 + sign.argc) {
      what = plc::Diagnostic{
          .severity = plc::Severity::Error,
          .code = plc::invalid_call,
          .span = this->line.size() > 1 ? this->line[1].position
                                        : this->line[0].position,
          .message = "argument count does not match the signature",
          .fix = std::format("see the {} signature", this->line[0].lexeme)};
      return std::nullopt;
    }

    std::array<std::optional<plabi::value_t>, pl::max_arg_count> args;
    args.fill(0);
    for (std::size_t i = 0; i < sign.argc; ++i) {
      auto value = this->value_resolver.resolve_value(this->line[1 + i],
                                                      sign.args[i], what);
      if (!value.has_value())
        return std::nullopt;
      args[i] = value.value();
    }

    Operation instruction{.arg1 = {args[0].value(), sign.args[0]},
                          .arg2 = {args[1].value(), sign.args[1]},
                          .op = opcode.value()};
    return instruction;
  }

  std::optional<statement_t> parse_line(plc::Diagnostic &what) {
    StatementType type = StatementRecognizer::recognize(this->line, what);
    switch (type) {
    case StatementType::Declaration:
      return this->parse_declaration(what);
    case StatementType::Operation:
      return this->parse_operation(what);
    default:
      what = plc::Diagnostic{.severity = plc::Severity::Error,
                             .code = plc::invalid_statement,
                             .span = this->line[0].position,
                             .message = "invalid statement"};
      return std::nullopt;
    }
  }

public:
  explicit Parser(plc::Tokenizer &tk, InspectorConfig icfg,
                  SymbolTableConfig tcfg, bool dump = false,
                  plc::ParsingDumper *dump_stream = nullptr)
      : tokenizer(tk), inspector(icfg), context(tcfg),
        value_resolver(this->context.symbol_table), dump(dump),
        dump_stream(dump_stream) {}

  void parse_program() {
    while (!this->finished()) {
      this->parse_next();
    }
  }

  void parse_next() {
    this->fill_line();

    if (this->line.empty())
      return;

    plc::Diagnostic what;
    auto statement = this->parse_line(what);
    if (statement.has_value()) {
      if (this->dump && this->dump_stream)
        *this->dump_stream << statement.value();

      if (!what.message.empty())
        this->inspector.note(what);

      StatementType type = static_cast<StatementType>(statement->index());
      switch (type) {
      case StatementType::Declaration: {
        Declaration &declaration = std::get<Declaration>(statement.value());
        bool defined = this->context.symbol_table.define_symbol(
            declaration.identifier, declaration.address, what);
        if (!defined)
          this->inspector.note(what);
      } break;

      case StatementType::Operation:
        this->program.push_back(
            std::move(std::get<Operation>(statement.value())));
        break;

      default:
        what = plc::Diagnostic{.severity = plc::Severity::Error,
                               .code = plc::invalid_statement,
                               .span = this->line[0].position,
                               .message = "given invalid statement"};
        break;
      }
    }

    if (!what.message.empty())
      this->inspector.note(what);
  }

  const program_t &get_program() const { return this->program; }

  const plp::SymbolTable &get_symbol_table() const noexcept {
    return this->context.symbol_table;
  }

  bool finished() const { return this->eof_seen; }

  const std::vector<plc::Diagnostic> &get_diagnostics() const {
    return this->inspector.get_diagnostics();
  }
};

} // namespace plp
