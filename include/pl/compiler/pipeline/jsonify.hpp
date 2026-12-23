#pragma once

#include "../helper.hpp"
#include "../parser/ast.hpp"
#include "../tokenizer/token.hpp"

#include <boost/json.hpp>
#include <format>
#include <string>

inline std::string to_string(const plc::TokenCategory cat) {
  switch (cat) {
  case plc::TokenCategory::Eof:
    return "<eof>";
  case plc::TokenCategory::Eol:
    return {plc::ReservedSymbols::sym_eol};
  case plc::TokenCategory::Space:
    return {plc::ReservedSymbols::sym_space};
  case plc::TokenCategory::Unknown:
    return "<unknown>";
  case plc::TokenCategory::Identifier:
    return "<identifier>";
  case plc::TokenCategory::Keyword:
    return "<keyword>";
  case plc::TokenCategory::Comma:
    return {plc::ReservedSymbols::sym_comma};
  case plc::TokenCategory::Column:
    return {plc::ReservedSymbols::sym_column};
  case plc::TokenCategory::Semicolumn:
    return {plc::ReservedSymbols::sym_semicolumn};
  case plc::TokenCategory::Directive:
    return {plc::ReservedSymbols::sym_directive};
  case plc::TokenCategory::lBracket:
    return {plc::ReservedSymbols::sym_lbracket};
  case plc::TokenCategory::rBracket:
    return {plc::ReservedSymbols::sym_rbracket};
  case plc::TokenCategory::lfBracket:
    return {plc::ReservedSymbols::sym_lfbracket};
  case plc::TokenCategory::rfBracket:
    return {plc::ReservedSymbols::sym_rfbracket};
  case plc::TokenCategory::lsBracket:
    return {plc::ReservedSymbols::sym_lsbracket};
  case plc::TokenCategory::rsBracket:
    return {plc::ReservedSymbols::sym_rsbracket};
  case plc::TokenCategory::Period:
    return {plc::ReservedSymbols::sym_period};
  case plc::TokenCategory::Literal:
    return "<literal>";
  }
  return "<invalid>";
}

inline boost::json::value to_json(const plc::LocalPosition l) {
  boost::json::object obj;
  obj["line"] = l.line;
  obj["column"] = l.column;
  return obj;
}

inline boost::json::value to_json(const plc::GlobalPosition p) {
  boost::json::object obj;
  obj["file_id"] = p.file_id;
  obj["local"] = to_json(p.local);
  return obj;
}

inline boost::json::value to_json(const plc::Token &t) {
  boost::json::object obj;
  obj["lexeme"] = t.lexeme;
  obj["category"] = to_string(t.category);
  obj["position"] = to_json(t.position);
  return obj;
}

inline std::string to_string(const plc::LocalPosition l) {
  return boost::json::serialize(to_json(l));
}

inline std::string to_string(const plc::GlobalPosition p) {
  return boost::json::serialize(to_json(p));
}

inline std::string to_string(const plc::Token &t) {
  return boost::json::serialize(to_json(t));
}

namespace plc {

void tag_invoke(boost::json::value_from_tag, boost::json::value &jv,
                const plc::LocalPosition &l) {
  jv = to_json(l);
}

void tag_invoke(boost::json::value_from_tag, boost::json::value &jv,
                const plc::GlobalPosition &p) {
  jv = to_json(p);
}

void tag_invoke(boost::json::value_from_tag, boost::json::value &jv,
                const plc::Token &t) {
  jv = to_json(t);
}

} // namespace plc

namespace plp {

void tag_invoke(boost::json::value_from_tag, boost::json::value &jv,
                const plp::Declaration &d) {
  boost::json::object obj;
  obj["identifier"] = d.identifier;
  obj["address"] = d.address;
  jv = std::move(obj);
}

void tag_invoke(boost::json::value_from_tag, boost::json::value &jv,
                const plp::Operation &o) {
  boost::json::object obj;
  obj["op"] = static_cast<std::uint8_t>(o.op);
  obj["arg1"] = o.arg1.first;
  obj["arg2"] = o.arg2.first;
  jv = std::move(obj);
}

void tag_invoke(boost::json::value_from_tag, boost::json::value &jv,
                const plp::statement_t &s) {
  boost::json::object obj;
  std::visit(
      [&](const auto &v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, plp::Declaration>) {
          obj["kind"] = "declaration";
          obj["value"] = boost::json::value_from(v);
        } else if constexpr (std::is_same_v<T, plp::Operation>) {
          obj["kind"] = "operation";
          obj["value"] = boost::json::value_from(v);
        }
      },
      s);
  jv = std::move(obj);
}

} // namespace plp
