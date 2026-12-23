# PL

PL is a small, low-level, assembly-like language. The `derpy` compiler turns source files into bytecode for the project's own virtual machine. The language stays close to the machine: instructions operate on values, memory addresses and the instruction pointer.

<p align="right">
  <a href="https://www.pinterest.com/pin/562598178427685632/">
    <img src="https://i.pinimg.com/736x/db/c2/03/dbc2033611d1759f0e5a202be9f4e9d1.jpg" alt="Derpy Hooves" width="170">
  </a>
  <br>
  <sub>Derpy Hooves, keeping an eye on the bytecode. More: <a href="https://ru.pinterest.com/pin/55450639163271999/">one</a> · <a href="https://ru.pinterest.com/pin/912471574507378200/">two</a>.</sub>
</p>

## Source syntax

A source file is a sequence of statements, one per line. `;` starts a comment that continues to the end of the line. Numeric literals have an explicit base prefix: `0d42` (decimal), `0x2A` (hexadecimal), `0b101010` (binary).

A declaration starts with a dot:

- `.name` binds a symbol to the current bytecode position;
- `.name 0d17` assigns an explicit address;
- `.name other` reuses a previously defined symbol's value.

Declarations do not produce instructions. The instruction set includes:

| Instructions | Meaning |
| --- | --- |
| `add`, `mul`, `div` | Update the first memory cell using a literal or a second cell's value. |
| `eq`, `le` | Store a comparison result (`0` or `1`). `le` currently means strict less-than (`<`). |
| `write` | Store a literal, or copy a word through a pointer. |
| `read`, `print` | Read a line into memory at a literal address; print a word's low byte as a character. |
| `jmp`, `jnz` | Unconditional jump, or jump when a condition is nonzero. Variable targets are read from memory. |
| `switch` | Select another loaded VM session. |
| `skip`, `back` | Move the instruction pointer by a byte offset. |
| `end` | Stop execution. |

## Memory and addressing

Each module has one contiguous byte array. Bytecode and writable memory share it; the current module format has no separate data section. Normal memory operations read or write 32-bit (`uint32_t`) words. `read` is the exception: it copies an input line, including its terminating zero byte.

A source-level name is a symbol-table entry containing a byte address, not a separately allocated variable. For example, `add value 0d1` reads the word at `value`, adds one and writes the result back there.

There is no dedicated pointer type. A pointer is an ordinary memory word interpreted as an address. In `write pointer source`, the VM reads an address from the cell named by `pointer`, reads a value from `source`, then writes that value to the loaded address. `jmp pointer` similarly reads its destination from memory. `write cell 0d7`, on the other hand, writes the literal directly to the address bound to `cell`.

Addresses are byte offsets, not instruction numbers. An instruction is 13 bytes: a one-byte opcode and three 32-bit fields. The instruction pointer is a byte offset and normally advances by 13. `jmp` with a literal takes an absolute byte address; `skip` and `back` adjust the pointer by byte offsets. The VM checks memory and instruction-pointer bounds.

## Small programs

This prints `7`:

```asm
; Jump over one command-sized slot and use part of it as a 32-bit cell.
jmp 0d26
end
.value 0d17

write value 0d48  ; ASCII '0'
add value 0d7      ; 48 + 7 = 55, ASCII '7'
print value
end
```

The skipped `end` occupies bytes 13–25. The word at byte address 17 lies inside that slot, so it can be used without overwriting an instruction that will execute.

This also prints `7`, using pointer-style indirection:

```asm
jmp 0d52
end
.pointer 0d17
end
.target 0d30
end
.source 0d43

write pointer 0d30
write source 0d55
write pointer source
print target
end
```

The first three `end` instructions are skipped storage slots. `pointer` contains the address of `target`; `write pointer source` copies the word at `source` to that address.

## Compiler

`derpy` runs four phases: preprocessing, tokenizing, parsing and assembling. For one input file, the default output name uses the `.bytecode` extension. `-o` sets another output path and is only available with one input file.

```sh
derpy program.pl
derpy -o program.bytecode program.pl
```

| Option | Meaning |
| --- | --- |
| `-h`, `--help`; `--version` | Show help or compiler version. |
| `-o FILE`, `--output FILE` | Set the bytecode output path (one input only). |
| `-E`, `--preprocess-only` | Stop after preprocessing. |
| `--stop-after PHASE` | Stop after `preprocessing`, `tokenizing`, `parsing` or `assembling`. |
| `--dump PHASES` | Dump `preprocessing`, `tokenizing` and/or `parsing` output (comma-separated). |
| `--save-temps` | Save all intermediate outputs. |
| `--dump-dir DIR` | Choose the directory for intermediate outputs. |
| `--define NAME=VALUE` | Predefine a symbol; repeatable. Accepts decimal, `0x` and `0b` values. |
| `--overwrite POLICY` | Set redefinition policy: `allow` or `error`. |
| `--max-identifier-length N` | Set the maximum symbol-name length (1–255). |
| `--verbose` | Show warnings and errors instead of all diagnostics. |

For example:

```sh
derpy --define LIMIT=0x40 --dump tokenizing,parsing program.pl
```
