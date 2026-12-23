#pragma once

#include "../assembler/assembler.hpp"
#include "../parser/ast.hpp"
#include "../tokenizer/token.hpp"
#include "jsonify.hpp"

#include <boost/json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace plc {

namespace fs = std::filesystem;

class PreprocessingDumper {
  std::ofstream out;

public:
  PreprocessingDumper(const fs::path &output) : out(output) {
    if (!this->out.is_open())
      throw std::runtime_error("failed to open preprocessing dump");
  }
  ~PreprocessingDumper() { this->out.flush(); }

  PreprocessingDumper &operator<<(char c) {
    this->out.put(c);
    return *this;
  }
};

class TokenizingDumper {
  boost::json::array tokens;
  fs::path output_path;

public:
  explicit TokenizingDumper(const fs::path &output) : output_path(output) {}

  ~TokenizingDumper() {
    std::ofstream out(output_path);
    if (!out.is_open()) {
      std::cerr << "failed to open tokenizing dump" << std::endl;
      return;
    }
    out << serialize(tokens) << '\n';
  }

  TokenizingDumper &operator<<(const plc::Token &t) {
    tokens.push_back(boost::json::value_from(t));
    return *this;
  }
};

class ParsingDumper {
  boost::json::array statements;
  fs::path output_path;

public:
  explicit ParsingDumper(const fs::path &output) : output_path(output) {}

  ~ParsingDumper() {
    std::ofstream out(output_path);
    if (!out.is_open()) {
      std::cerr << "failed to open parsing dump" << std::endl;
      return;
    }
    out << serialize(statements) << '\n';
  }

  ParsingDumper &operator<<(const plp::statement_t &s) {
    statements.push_back(boost::json::value_from(s));
    return *this;
  }
};

class BytecodeDumper {
  pla::PlAssembler assembler;
  std::ofstream out;

public:
  BytecodeDumper(const fs::path &output)
      : out(output, std::ios::binary), assembler(this->out) {
    if (!this->out.is_open())
      throw std::runtime_error("failed to open bytecode dumping");
  }
  ~BytecodeDumper() { this->out.flush(); }

  BytecodeDumper &operator<<(const plp::Operation &o) {
    this->assembler.write(o);
    return *this;
  }
};

} // namespace plc
