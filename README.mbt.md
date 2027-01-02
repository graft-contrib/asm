# asm

English | [简体中文](README.zh-CN.md)

Machine-code assembler, disassembler, label resolver, and Linux W^X executable code buffer for AArch64 and x86-64. Provides compile-time inline assembly macros (`asm/plugin`), width- and class-checked registers (`asm/dsl`), and pure MoonBit emitters.

## Contents

- [Install](#install)
- [Packages](#packages)
- [Usage](#usage)
  - [Inline Assembly](#inline-assembly)
  - [Typed DSL](#typed-dsl)
  - [Executable Memory](#executable-memory)
- [Pure MoonBit](#pure-moonbit)

## Install

```bash
graft add graft-contrib/asm
```

Importing `"graft-contrib/asm"` in `moon.pkg` automatically exports the inline assembly macros (`@asm.a64$|...`, `@asm.x64$|...`). To use the plugin standalone without importing the root package, declare it in `graft.pkg`:

```moonpkg
uses {
  "graft-contrib/asm/plugin" @asm,
}
```

## Packages

| Package | Role |
|---|---|
| `graft-contrib/asm` | `CodeBuf`, `Label`, `LabelTable`, `FixupKind`, `RelocTable`, and `AsmError` |
| `graft-contrib/asm/aarch64` | A64 binary emitter, GAS `.S` text emitter, and disassembler |
| `graft-contrib/asm/x86_64` | x86-64 binary emitter, AT&T `.S` text emitter, and disassembler |
| `graft-contrib/asm/bounds` | Immediate, displacement, shift, and logical bitmask validators |
| `graft-contrib/asm/exec` | Linux native W^X executable memory (`ExecMem`) and page-slab arena (`CodeArena`) |
| `graft-contrib/asm/dsl` | Graft typed registers, compile-time SIB checks, `Isa` trait, and ambient `using`/`given` emitters |
| `graft-contrib/asm/plugin` | Graft `graft/vm` inline-assembly tag macros (`@asm.a64$|...`, `@asm.x64$|...`) |

## Usage

### Inline Assembly

`@asm.a64$|...` and `@asm.x64$|...` parse and validate assembly at compile time, support `\{expr}` interpolation, and expand directly into emitter calls:

```gmbt
let step : Int32 = 1

let code = @asm.a64$|  movz x2, #0
  $|loop_top:
  $|  cmp x0, x1
  $|  b.ge done
  $|  add x2, x2, x0
  $|  add x0, x0, #\{step}
  $|  b loop_top
  $|done:
  $|  mov x0, x2
  $|  ret

let text = @aarch64.disasm_bytes(code)
```

Append into an existing emitter with `.into \{emitter}`:

```gmbt
let e = @aarch64.Emitter::new()
@asm.a64$|  .into \{e}
  $|  fmul d2, d0, d0
  $|  fmadd d0, d1, d1, d2
  $|  fsqrt d0, d0
  $|  ret
let fp_code = e.finish()
```

### Typed DSL

`asm/dsl` threads the active emitter via `using` / `given` and checks register ISA, class, width, and x86-64 SIB index/scale constraints at compile time:

```gmbt
let a64_code = {
  given e : @aarch64.Emitter = @aarch64.Emitter::new()
  @dsl.a64_alloc_frame16()
  @dsl.a64_add64(@dsl.x0, @dsl.x1, @dsl.x2)
  let w0 = @dsl.trunc64_to_32(@dsl.x0)
  @dsl.a64_add32(w0, @dsl.w1, @dsl.w2)
  @dsl.a64_free_frame16()
  @dsl.a64_ret()
  @dsl.a64_finish()
}

let x64_code = {
  given e : @x86_64.Emitter = @x86_64.Emitter::new()
  @dsl.x64_load_sib8(@dsl.rax, @dsl.rdi, @dsl.sib_rsi, @dsl.scale8(), 16)
  @dsl.x64_add64(@dsl.rax, @dsl.rdi)
  @dsl.x64_ret()
  @dsl.x64_finish()
}
```

### Executable Memory

On Linux native targets, `asm/exec` maps emitted machine code into W^X memory and invokes it directly:

```mbt nocheck
if @exec.host_arch() == @exec.AArch64 {
  let mem = @exec.ExecMem::from_bytes(code)
  let sum = mem.call_i64_2(0L, 100_000L) // 4_999_950_000L
  mem.release()
}
```

## Pure MoonBit

All core packages (`asm`, `asm/aarch64`, `asm/x86_64`, `asm/bounds`, `asm/exec`) enforce `mbt_compat = "strict"` and work directly in standard `.mbt` with `moon add graft-contrib/asm`:

```mbt nocheck
let e = @aarch64.Emitter::new()
let loop_top = e.new_label()
let done = e.new_label()
e.mov(@aarch64.x2, @aarch64.xzr)
e.bind(loop_top)
e.cmp(@aarch64.x0, @aarch64.x1)
e.b_cond(@aarch64.Ge, done)
e.add(@aarch64.x2, @aarch64.x2, @aarch64.x0)
e.add_imm(@aarch64.x0, @aarch64.x0, 1)
e.b(loop_top)
e.bind(done)
e.mov(@aarch64.x0, @aarch64.x2)
e.ret()
let code = e.finish()
```
