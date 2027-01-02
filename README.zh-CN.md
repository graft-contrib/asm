# asm

[English](README.md) | 简体中文

面向 AArch64 与 x86-64 的机器码汇编器、反汇编器、标签解析器与 Linux W^X 可执行代码缓冲区。提供编译期 inline assembly 宏（`asm/plugin`）、宽度与寄存器类别受类型检查的 DSL（`asm/dsl`）以及纯 MoonBit emitter。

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

在 `moon.pkg` 中导入 `"graft-contrib/asm"` 会自动导出 inline assembly 标签宏（`@asm.a64$|...`、`@asm.x64$|...`）。如需不导入根包单独启用插件，可在 `graft.pkg` 中声明：

```moonpkg
uses {
  "graft-contrib/asm/plugin" @asm,
}
```

## Packages

| Package | Role |
|---|---|
| `graft-contrib/asm` | `CodeBuf`、`Label`、`LabelTable`、`FixupKind`、`RelocTable` 与 `AsmError` |
| `graft-contrib/asm/aarch64` | A64 二进制 emitter、GAS `.S` 文本 emitter 与反汇编器 |
| `graft-contrib/asm/x86_64` | x86-64 二进制 emitter、AT&T `.S` 文本 emitter 与反汇编器 |
| `graft-contrib/asm/bounds` | 立即数、偏移量、移位与逻辑 bitmask 校验器 |
| `graft-contrib/asm/exec` | Linux native W^X 可执行内存（`ExecMem`）与页级 slab arena（`CodeArena`） |
| `graft-contrib/asm/dsl` | Graft 类型安全寄存器、编译期 SIB 检查、`Isa` trait 与 `using`/`given` 隐式 emitter |
| `graft-contrib/asm/plugin` | Graft `graft/vm` inline-assembly 标签宏（`@asm.a64$|...`、`@asm.x64$|...`） |

## Usage

### Inline Assembly

`@asm.a64$|...` 与 `@asm.x64$|...` 在编译期解析并校验汇编指令，支持 `\{expr}` 插值，并直接展开为 emitter 调用：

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

使用 `.into \{emitter}` 可向已有 emitter 追加指令：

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

`asm/dsl` 通过 `using` / `given` 传递当前 emitter，并在编译期约束寄存器的 ISA、寄存器类别、位宽以及 x86-64 SIB index/scale 规则：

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

在 Linux native 目标上，`asm/exec` 将生成的机器码映射到 W^X 内存并直接调用：

```mbt
if @exec.host_arch() == @exec.AArch64 {
  let mem = @exec.ExecMem::from_bytes(code)
  let sum = mem.call_i64_2(0L, 100_000L) // 4_999_950_000L
  mem.release()
}
```

## Pure MoonBit

所有核心包（`asm`、`asm/aarch64`、`asm/x86_64`、`asm/bounds`、`asm/exec`）均启用了 `mbt_compat = "strict"`，可直接在标准 `.mbt` 中通过 `moon add graft-contrib/asm` 使用，零 Graft 依赖：

```mbt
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
