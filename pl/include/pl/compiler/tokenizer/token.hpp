#pragma once

#include <cstdint>
#include <string>

namespace plc {

enum class TokenCategory {
  Eof,     // enf of file
  Eol,     // end of line
  Space,   // ' '
  Unknown, // unknown token
  Identifier,
  Keyword,    // see keywords.hpp
  Comma,      // ,
  Column,     // :
  Semicolumn, // ;
  Directive,  // $
  lBracket,   // (
  rBracket,   // )
  lfBracket,  // {
  rfBracket,  // }
  lsBracket,  // [
  rsBracket,  // ]
  Period,     // .
  Literal,    // hex | decimal
};

using offset_t = std::uint64_t;

struct LocalPosition {
  std::size_t line;
  std::size_t column;
};

inline bool operator==(LocalPosition left, LocalPosition right) {
  return left.column = right.column && left.line == right.line;
}

using fileid_t = std::uint16_t;

struct GlobalPosition {
  LocalPosition local;
  fileid_t file_id;
};

using tokensize = std::uint16_t;

struct Token {
  std::string lexeme; // only for literals, keywrods and identifiers
  GlobalPosition position;
  TokenCategory category;
};

} // namespace plc
