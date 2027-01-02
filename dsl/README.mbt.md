# asm/dsl

Graft-only typed assembly DSL built on `graft-contrib/asm/aarch64` and `graft-contrib/asm/x86_64`.

- Width- and class-indexed registers (`Reg[I, W]`, `ClassReg[I, C, W]`) reject ISA, register-class, and width mismatches at compile time.
- Compile-time SIB scale and index types accept scales `1`, `2`, `4`, and `8` while excluding `rsp` as an index.
- Ambient emitter threading via `using` / `given` lets linear assembly blocks omit passing the emitter to each instruction.
- Provides the `Isa` trait, specialized ISA kernels, and named-tuple compilation units (`AsmUnit`, `InsnDesc`, `RelocDesc`).

## Usage

```gmbt
let code = {
  given e : @aarch64.Emitter = @aarch64.Emitter::new()
  @dsl.a64_alloc_frame16()
  @dsl.a64_add64(@dsl.x0, @dsl.x1, @dsl.x2)
  let w0 = @dsl.trunc64_to_32(@dsl.x0)
  @dsl.a64_add32(w0, @dsl.w1, @dsl.w2)
  @dsl.a64_free_frame16()
  @dsl.a64_ret()
  @dsl.a64_finish()
}

let bits32 = @dsl.width_bits[@dsl.W32]() // 32
let bits64 = @dsl.width_bits[@dsl.W64]() // 64
let insns = @dsl.decode_unit_insns[@aarch64.Emitter](code)
```
