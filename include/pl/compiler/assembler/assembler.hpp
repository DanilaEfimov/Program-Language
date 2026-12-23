#pragma once

#include "../parser/ast.hpp"
#include "../../ir/format.hpp"
#include "abi.hpp"

#include <bit>
#include <cstdint>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <type_traits>

namespace pla {

template <typename T>
constexpr T to_little_endian(T value) noexcept {
  if constexpr (std::endian::native == std::endian::little) {
    return value;
  } else {
    return std::byteswap(value);
  }
}

class PlAssembler {
  std::ostream &out;

  template <typename T>
  void write_value(T value) {
    value = to_little_endian(value);
    this->out.write(
        reinterpret_cast<const char *>(&value),
        sizeof(value)
    );
  }

  void write_command(
      pl::OpCode opcode,
      plabi::value_t dst,
      plabi::value_t a,
      plabi::value_t b
  ) {
    using opcode_t = std::underlying_type_t<pl::OpCode>;

    this->write_value(static_cast<opcode_t>(opcode));
    this->write_value(dst);
    this->write_value(a);
    this->write_value(b);
  }

public:
  explicit PlAssembler(std::ostream &o) : out(o) {}

  void write(const plp::Operation &op) {
    this->write_command(
        op.op,
        op.arg1.first,
        op.arg2.first,
        0
    );
  }

  void write_module(const plp::program_t &program) {
    constexpr pl::mlen_t max_commands =
        std::numeric_limits<pl::mlen_t>::max() /
        plabi::command_size;

    if (program.size() > max_commands - 1)
      throw std::length_error("program is too large");

    const pl::mlen_t length =
        (static_cast<pl::mlen_t>(program.size()) + 1) *
        plabi::command_size;

    this->write_value(pl::ModuleHeader::sign);
    this->write_value(pl::ModuleHeader::version);

    pl::SectionHeader<pl::SectionName::Data> bytecode_header;
    bytecode_header.length = length;

    this->write_value(bytecode_header.length);

    for (const auto &op : program)
      this->write(op);

    this->write_command(pl::OpCode::End, 0, 0, 0);

    if (!this->out)
      throw std::runtime_error("failed to write module");
  }
};

static_assert(sizeof(pl::OpCode) == 1);
static_assert(
    plabi::command_size ==
    sizeof(pl::OpCode) + 3 * sizeof(plabi::value_t)
);

} // namespace pla
