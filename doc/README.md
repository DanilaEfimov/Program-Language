# PL: Technical Reference

This document describes the current compiler, module format, ABI, and virtual-machine execution model. It is intended as an implementation reference rather than a language tutorial.

## Compilation model

The compiler processes a source file in four stages:

1. **Preprocessing** reads the source character stream, removes `;` comments through the end of each line, and skips selected control whitespace.
2. **Tokenization** converts the resulting stream into tokens and attaches source positions to them.
3. **Parsing** recognizes declarations and operations, resolves literals and symbols, validates operand signatures, and builds the program representation.
4. **Assembly** serializes the operation sequence into a PL module.

The preprocessor is currently a small input filter, not a macro-expansion system. In particular, command-line `--define NAME=VALUE` entries are inserted into the parser's symbol table; they are not textual preprocessor macros.

For a single input file, the compiler writes the output beside the source file and replaces its extension with `.plm` by default. `-o` selects an explicit output path and is restricted to a single input file. `-E` stops after preprocessing; `--stop-after` can select another pipeline stage. `--dump` writes selected preprocessing, tokenization, or parsing intermediates, while `--save-temps` requests all three.

## Source and parser representation

The parser consumes the token stream line by line. Ordinary space tokens are discarded before a line is parsed. The current grammar has two statement forms:

```text
operation   := keyword [<identifier | literal> [identifier | literal]]
declaration := . identifier [identifier | literal]
```

A declaration adds a name-to-address binding to the symbol table. It does not produce a VM instruction. A declaration without an explicit value binds the name to the current program position, calculated as the number of already parsed operations multiplied by the 13-byte command size. An explicit literal supplies an address directly; an identifier reuses an existing symbol's value. Symbol resolution is performed while parsing, so a name must already be present in the symbol table when it is referenced.

The parser does not construct a general expression tree. Its main intermediate representation is `plp::Operation`, which contains an opcode and two operand slots. Each operand stores a resolved 32-bit value together with its category: `Literal`, `Variable`, or `None`. The parser uses the mnemonic and these categories to select the concrete opcode. For example, an operation with a literal second operand and the corresponding operation with a variable second operand become different opcodes.

The current instruction signatures accept at most two operands. The first operand of arithmetic, comparison, and write operations is a variable/address. The second operand is selected according to the particular opcode signature. `read` accepts a literal destination address; `print` accepts a variable; `jmp` and `switch` accept either a literal or a variable; `jnz` accepts two variables.

## Compiler abstractions

### Tokens

A token is represented by `plc::Token`:

- `lexeme` stores the token text;
- `category` identifies its syntactic category;
- `position` stores a `GlobalPosition`, consisting of a file identifier and a line/column position.

The tokenizer distinguishes identifiers, keywords, literals, spaces, end-of-line and end-of-file markers, and reserved punctuation. Numeric literals use an explicit base prefix: `0d` for decimal, `0x` for hexadecimal, and `0b` for binary. The parser resolves literal values to `plabi::value_t` and resolves identifiers through the symbol table.

### Operations and opcodes

The parser's `Operation` representation is source-oriented: it retains operand categories so that the assembler can select the appropriate opcode. The serialized instruction is lower-level and does not store those categories separately. Literal-versus-variable behavior is encoded in the opcode itself.

The opcode values are part of the module ABI and are defined in `pl/ir/opcode.hpp`:

```text
00 End
01 AddLiteral       02 AddVar
03 MulLiteral       04 MulVar
05 DivLiteral       06 DivVar
07 EqualLiteral     08 EqualVar
09 LessLiteral      0A LessVar
0B RightLiteral     0C RightVar
0D LeftLiteral      0E LeftVar
0F WriteLiteral     10 WriteVar
11 Print            12 Read
13 JumpLiteral      14 JumpVar
15 SwitchLiteral    16 SwitchVar
17 JumpIf
```

The source mnemonic `le` maps to the `Less` opcode and currently performs strict less-than (`<`), not less-than-or-equal. `eq` stores `1` when its operands are equal and `0` otherwise. Arithmetic is performed on unsigned 32-bit values; division by zero is a runtime error.

### Diagnostics

A `plc::Diagnostic` contains a severity (`Note`, `Warning`, or `Error`), a diagnostic code, a source position, a message, optional notes, and an optional suggested fix. The position identifies a file, line, and column; it is not a multi-token source range.

The current diagnostic code families include statement and symbol errors (`E01`–`E05`), grammar and token errors (`E10`–`E14`), literal overflow (`W01`), and identifiers exceeding the configured length (`W11`). The parser's inspector controls which diagnostics are retained: it can suppress them, retain warnings and errors, or retain all severities.

## Binary module format

A module file contains a fixed header followed by one byte segment:

```text
Offset  Size  Field
0       4     Signature (0xABBA2026)
4       4     Module format version
8       8     Data segment length, in bytes
16      N     Data segment
```

The current module version is `1`. The loader checks the signature and rejects a module whose version is newer than the VM's supported version. The length field is a 64-bit unsigned integer. The data segment contains the complete executable and writable memory image; there is no separate code section and no separate data section.

The assembler serializes integer fields in little-endian order. The current loader and decoder read those fields into native integer objects with `memcpy`; consequently, the implementation should be treated as little-endian-host oriented. Big-endian portability is not established by the current reader.

## Instruction ABI

The ABI types are defined in `pl/compiler/assembler/abi.hpp`:

```cpp
using value_t   = std::uint32_t;
using command_t = value_t;
using offset_t  = std::int64_t;
using address_t = std::uint64_t;
using ip_t      = value_t;
```

A command is exactly 13 bytes. Its fields are written individually, without native-structure padding:

```text
Byte offset  Size  Field
0            1     opcode
1            4     dst or imm
5            4     a
9            4     b
```

The first 32-bit field is a union in the decoder representation. It is interpreted as `dst` by ordinary instructions and as `imm` by control-transfer instructions whose first field contains an immediate value or address. The second and third 32-bit fields are `a` and `b`. The current assembler writes the second source operand to `a` and writes zero to `b`; `b` is reserved by the current encoding and is not used by the current executor.

The assembler emits one 13-byte `End` command after the program operations. The data-segment length is therefore `(operation_count + 1) * 13` bytes for a module produced by the current assembler. The decoder reads a command from the current instruction pointer and requires at least 13 bytes to remain in the segment.

## Memory model and addressing

The VM exposes a single contiguous byte segment for each module. Instructions and mutable data occupy the same segment and are represented by the same `std::uint8_t` array. The VM does not distinguish an instruction address from a data address, and it does not enforce a code/data boundary. A write to memory can therefore modify bytes that will later be decoded as an instruction; conversely, bytes that look like instructions can be used as data.

Ordinary memory values are 32-bit unsigned words. A word access reads or writes four bytes beginning at the supplied byte address. Addresses are byte offsets, not instruction indices. Since each instruction is 13 bytes long, instruction boundaries occur at offsets that are multiples of 13 in a conventionally assembled program, but the memory interface itself does not impose that alignment on data accesses.

A source-level symbol is an address binding, not a separately allocated variable. There is no dedicated pointer type. A pointer is simply a 32-bit word whose value is interpreted as another byte address. This is the distinction between the two forms of `write`:

```text
write destination 0d65   ; store the literal 65 at destination
write pointer source     ; read an address from pointer, then copy source's word there
```

The first operand of the second form identifies a memory cell containing the destination address. The second operand identifies a memory cell containing the value to copy. Similarly, `jmp` with a literal uses an absolute instruction-pointer value, while `jmp` with a variable reads the destination instruction pointer from the addressed memory word.

The ABI uses 64-bit types for `address_t` and module length, but instruction operands and the instruction pointer are 32-bit. Values encoded in commands, including variable addresses and indirect jump targets, are therefore limited to the 32-bit value representation.

## Sessions and execution

A VM is constructed from a vector of modules. The `Workspace` creates one `Session` for each module and initially selects session index `0`. A session contains its own module memory and its own `SessionContext`, whose only execution field is the instruction pointer. The module memory and instruction pointer are therefore independent between sessions. The input and output streams, by contrast, belong to the workspace and are shared by all sessions.

`switch` selects another session by its zero-based index. Its variable form reads the index from a memory word. Switching does not copy memory, create a new execution context, or push a return address. Each session retains its own instruction pointer while it is inactive. There is no call stack or automatic return mechanism associated with sessions.

The runtime treats `switch` as a control transfer and does not apply the ordinary 13-byte instruction-pointer advance after it. The outgoing session consequently retains its instruction pointer at the `switch` instruction; the selected session resumes at its own stored instruction pointer. Programs that switch between sessions must account for this explicitly. An invalid session index is detected when the workspace next accesses the selected session and is reported as a runtime error.

For ordinary sequential execution, the runtime advances the active session's instruction pointer by 13 bytes after the instruction executes. `jmp` and `jnz` set the instruction pointer explicitly; `switch` changes the active session. `skip` and `back` adjust the instruction pointer by a byte offset during execution, after which the runtime still applies the ordinary 13-byte step. `End` terminates the runtime loop.

The current executor implements the following instruction behavior:

- `add`, `mul`, `div`, `eq`, and `le` update the first addressed word in place. The second operand is either an immediate literal or another addressed word, as selected by the opcode.
- `write` stores an immediate word or performs the indirect copy described above.
- `print` writes the addressed 32-bit word to the workspace output stream as binary data; it does not format the value as decimal text.
- `read` reads one input line and writes its bytes, followed by a zero byte, at the literal destination address.
- `jmp` jumps to an immediate address or to the address stored in the addressed word. `jnz` checks its second operand's word; when it is nonzero, the first operand's word supplies the destination instruction pointer.
- `skip` and `back` move the instruction pointer by a byte offset. Their operand may be an immediate value or a value loaded from memory.
- `switch` changes the active session; `end` terminates execution.

The VM checks instruction-pointer and memory accesses and reports faults through its result code. The public `VM::run()` interface returns a `RunResult` containing an `ExCode` and an error message. The result codes distinguish success, undefined commands, segment faults, and other runtime errors.

## Example: factorial

The repository includes a small factorial program in [`factorial.pl`](factorial.pl). It reads an integer, performs the calculation using the VM instruction set, and writes the result through `print`.

The example can be assembled and run from this directory:

```sh
derpy factorial.pl
printf '8\n' | plvm factorial.plm > out
xxd out
```

For input `8`, the result is `40320`. The current `print` instruction writes the 32-bit value as binary data rather than formatting it as decimal text. On a little-endian host, `xxd` therefore shows:

```text
00000000: 809d 0000
```

The four bytes represent `0x00009D80`, which is `40320`.

![Factorial program demonstration](demo.png)

*Running `factorial.pl` with input `8` and inspecting the binary output.*

## Implementation boundaries

The module format and opcode values are explicit ABI details; changing either can make existing `.plm` files incompatible with a VM. The shared code/data segment is also a semantic property of the current machine, not merely an assembler convention. Any future addition of separate sections, wider command operands, a new session model, or a different command size must therefore be treated as an ABI change.
