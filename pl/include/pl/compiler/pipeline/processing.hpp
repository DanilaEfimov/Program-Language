#pragma once

#include "../assembler/assembler.hpp"
#include "../parser/inspector.hpp"
#include "../parser/parser.hpp"
#include "../parser/symbols.hpp"
#include "../preprocessor/plpp.hpp"
#include "../tokenizer/token.hpp"
#include "../tokenizer/tokenizer.hpp"
#include "dumps.hpp"
#include "jsonify.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <sysexits.h>
#include <system_error>

namespace fs = std::filesystem;

namespace plc {

enum class Phase {
  Preprocessing, // *.i
  Tokenizing,    // *.json
  Parsing,       // *.json
  Assembling,    // *bytecode
};

struct ProcessingOptions {
  std::set<Phase> to_dump;
  fs::path input;
  fileid_t id;
  fs::path output;
  fs::path dump_directory = ".";
  bool keep_intermediates = false;
  plp::InspectorConfig inspection_config;
  std::optional<Phase> stop_after = std::nullopt;
  plp::SymbolTableConfig symbols_options;
};

class Processing {
  const ProcessingOptions &po;

public:
  explicit Processing(const ProcessingOptions &po) : po(po) {}

  int run() {
    std::ifstream in(this->po.input);

    if (!in.is_open()) {
      std::cerr << "failed to open input file: " << this->po.input << '\n';
      return EX_NOINPUT;
    }

    const Phase stop_after = this->po.stop_after.value_or(Phase::Assembling);

    const bool run_tokenizing = stop_after >= Phase::Tokenizing;

    const bool run_parsing = stop_after >= Phase::Parsing;

    const bool run_assembling = stop_after >= Phase::Assembling;

    const std::string basename = this->po.input.stem().string();

    const auto preprocessing_path = this->po.dump_directory / (basename + ".i");

    const auto tokenizing_path =
        this->po.dump_directory / (basename + ".tokens.json");

    const auto parsing_path =
        this->po.dump_directory / (basename + ".ast.json");

    const bool dump_preprocessing =
        this->po.to_dump.contains(Phase::Preprocessing);

    const bool dump_tokenizing =
        run_tokenizing && this->po.to_dump.contains(Phase::Tokenizing);

    const bool dump_parsing =
        run_parsing && this->po.to_dump.contains(Phase::Parsing);

    if (!this->po.to_dump.empty()) {
      std::error_code ec;

      fs::create_directories(this->po.dump_directory, ec);

      if (ec) {
        std::cerr << "failed to create dump directory: " << ec.message()
                  << '\n';
        return EX_CANTCREAT;
      }
    }

    std::ofstream preprocessing_dump;

    if (dump_preprocessing) {
      preprocessing_dump.open(preprocessing_path);

      if (!preprocessing_dump.is_open()) {
        std::cerr << "failed to open preprocessing dump: " << preprocessing_path
                  << '\n';
        return EX_CANTCREAT;
      }
    }

    std::unique_ptr<TokenizingDumper> tokenizing_dump;

    if (dump_tokenizing) {
      tokenizing_dump = std::make_unique<TokenizingDumper>(tokenizing_path);
    }

    std::unique_ptr<ParsingDumper> parsing_dump;

    if (dump_parsing) {
      parsing_dump = std::make_unique<ParsingDumper>(parsing_path);
    }

    plpp::Plpp preprocessor(in, dump_preprocessing,
                            dump_preprocessing ? &preprocessing_dump : nullptr);

    Tokenizer tokenizer(preprocessor, this->po.id, dump_tokenizing,
                        tokenizing_dump.get());

    plp::Parser parser(tokenizer, this->po.inspection_config,
                       this->po.symbols_options, dump_parsing,
                       parsing_dump.get());

    switch (stop_after) {

    case Phase::Preprocessing: {
      while (preprocessor.get() != EOF) {
      }

      break;
    }

    case Phase::Tokenizing: {
      while (tokenizer.next().category != TokenCategory::Eof) {
      }

      break;
    }

    case Phase::Parsing:
    case Phase::Assembling: {
      parser.parse_program();
      break;
    }
    }

    if (!run_assembling)
      return 0;

    const auto &diagnostics = parser.get_diagnostics();

    const bool has_errors = std::any_of(
        diagnostics.begin(), diagnostics.end(),
        [](const Diagnostic &d) { return d.severity == Severity::Error; });

    if (has_errors) {
      std::cerr << "compilation failed: parser reported errors\n";
      return EX_DATAERR;
    }

    std::ofstream out(this->po.output, std::ios::binary);

    if (!out.is_open()) {
      std::cerr << "failed to open output file: " << this->po.output << '\n';
      return EX_CANTCREAT;
    }

    pla::PlAssembler assembler(out);

    const auto &program = parser.get_program();

    for (const auto &operation : program) {
      assembler.write(operation);
    }

    out.flush();

    if (!out) {
      std::cerr << "failed to write output file: " << this->po.output << '\n';
      return EX_IOERR;
    }

    return 0;
  }
};

} // namespace plc
