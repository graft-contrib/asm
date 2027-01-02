# asm/plugin

`graft/vm` macro plugin providing compile-time inline-assembly tags (`@asm.a64$|...` and `@asm.x64$|...`).

- Parses AArch64 (A64) and Intel-syntax x86-64 assembly blocks at compile time.
- Validates mnemonics, register names, operand widths, SIB index and scale rules, immediate ranges, stack alignment, and branch labels with spanned diagnostics.
- Supports `\{expr}` interpolation for runtime values and `.into \{emitter}` to append into an existing emitter.
- Expands directly into `@aarch64.Emitter` and `@x86_64.Emitter` calls with no runtime parser.

## Setup

Importing `"graft-contrib/asm"` automatically exports `@asm`. To register the plugin standalone in `graft.pkg`:

```moonpkg
uses {
  "graft-contrib/asm/plugin" @asm,
}
```

## Usage

```gmbt
let step : Int32 = 1

let a64 = @asm.a64$|  movz x2, #0
  $|loop_top:
  $|  cmp x0, x1
  $|  b.ge done
  $|  add x2, x2, x0
  $|  add x0, x0, #\{step}
  $|  b loop_top
  $|done:
  $|  mov x0, x2
  $|  ret

let x64 = @asm.x64$|  mov rax, [rdi + rsi*8 + 16]
  $|  add rax, rdi
  $|  ret
```
