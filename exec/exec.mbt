///|
/// Immutable W^X executable memory region backed by `mmap`/`mprotect` (RX).
/// Released automatically on finalization or deterministically via `release()`.
pub type ExecMem

///|
/// Appendable W^X page-slab executable arena supporting trace linking via `patch_u32`.
pub type CodeArena

///|
/// Host CPU architecture reported at compile time by the native runtime stub.
#derive(Eq, Debug)
pub(all) enum HostArch {
  AArch64
  X86_64
  Unknown
}

///|
extern "c" fn mbt_asm_page_size() -> Int64 = "mbt_asm_page_size"

///|
extern "c" fn mbt_asm_host_arch() -> Int32 = "mbt_asm_host_arch"

///|
#borrow(code, out_err)
extern "c" fn mbt_asm_exec_alloc(
  code : Bytes,
  len : Int32,
  out_err : Ref[Int32],
) -> ExecMem = "mbt_asm_exec_alloc"

///|
#borrow(m)
extern "c" fn mbt_asm_exec_release(m : ExecMem) = "mbt_asm_exec_release"

///|
#borrow(m)
extern "c" fn mbt_asm_exec_addr(m : ExecMem) -> UInt64 = "mbt_asm_exec_addr"

///|
#borrow(m)
extern "c" fn mbt_asm_exec_len(m : ExecMem) -> Int32 = "mbt_asm_exec_len"

///|
#borrow(out_err)
extern "c" fn mbt_asm_arena_new(
  min_bytes : Int32,
  out_err : Ref[Int32],
) -> CodeArena = "mbt_asm_arena_new"

///|
#borrow(arena, code, out_err)
extern "c" fn mbt_asm_arena_append(
  arena : CodeArena,
  code : Bytes,
  len : Int32,
  align : Int32,
  out_err : Ref[Int32],
) -> Int32 = "mbt_asm_arena_append"

///|
#borrow(arena)
extern "c" fn mbt_asm_arena_patch_u32(
  arena : CodeArena,
  offset : Int32,
  word : UInt32,
) -> Int32 = "mbt_asm_arena_patch_u32"

///|
#borrow(arena, patch)
extern "c" fn mbt_asm_arena_patch_bytes(
  arena : CodeArena,
  offset : Int32,
  patch : Bytes,
  len : Int32,
) -> Int32 = "mbt_asm_arena_patch_bytes"

///|
#borrow(arena)
extern "c" fn mbt_asm_arena_base_addr(arena : CodeArena) -> UInt64 = "mbt_asm_arena_base_addr"

///|
#borrow(arena)
extern "c" fn mbt_asm_arena_used(arena : CodeArena) -> Int32 = "mbt_asm_arena_used"

///|
#borrow(arena)
extern "c" fn mbt_asm_arena_capacity(arena : CodeArena) -> Int32 = "mbt_asm_arena_capacity"

///|
#borrow(arena)
extern "c" fn mbt_asm_arena_reset(arena : CodeArena) = "mbt_asm_arena_reset"

///|
#borrow(arena)
extern "c" fn mbt_asm_arena_release(arena : CodeArena) = "mbt_asm_arena_release"

///|
#borrow(m, out_err)
extern "c" fn mbt_asm_call_i64_0(
  m : ExecMem,
  offset : Int32,
  out_err : Ref[Int32],
) -> Int64 = "mbt_asm_call_i64_0"

///|
#borrow(m, out_err)
extern "c" fn mbt_asm_call_i64_2(
  m : ExecMem,
  offset : Int32,
  a : Int64,
  b : Int64,
  out_err : Ref[Int32],
) -> Int64 = "mbt_asm_call_i64_2"

///|
#borrow(m, out_err)
extern "c" fn mbt_asm_call_f64_2(
  m : ExecMem,
  offset : Int32,
  a : Double,
  b : Double,
  out_err : Ref[Int32],
) -> Double = "mbt_asm_call_f64_2"

///|
/// Returns the host OS page size reported by `sysconf(_SC_PAGESIZE)` (e.g. 16384 on `aarch64+16k`).
pub fn page_size() -> Int64 {
  mbt_asm_page_size()
}

///|
/// Returns the host CPU architecture for guarding live native JIT execution.
pub fn host_arch() -> HostArch {
  match mbt_asm_host_arch() {
    1 => AArch64
    2 => X86_64
    _ => Unknown
  }
}

///|
/// Copies `code` into a fresh page-aligned W^X executable mapping (`RW -> icache flush -> RX`).
pub fn ExecMem::from_bytes(code : Bytes) -> ExecMem raise @asm.AsmError {
  let err : Ref[Int32] = { val: 0, }
  let mem = mbt_asm_exec_alloc(code, code.length(), err)
  if err.val != 0 {
    raise @asm.ExecMapFailed(err.val)
  }
  mem
}

///|
pub fn ExecMem::addr(self : ExecMem) -> UInt64 {
  mbt_asm_exec_addr(self)
}

///|
pub fn ExecMem::length(self : ExecMem) -> Int32 {
  mbt_asm_exec_len(self)
}

///|
pub fn ExecMem::release(self : ExecMem) -> Unit {
  mbt_asm_exec_release(self)
}

///|
fn ExecMem::validate_call_offset(
  self : ExecMem,
  offset : Int32,
) -> Unit raise @asm.AsmError {
  if self.addr() == 0UL {
    raise @asm.InvalidOperand("ExecMem has been released")
  }
  let len = self.length()
  if offset < 0 || offset >= len {
    raise @asm.InvalidOperand("call offset out of bounds")
  }
}

///|
pub fn ExecMem::call_i64_0(
  self : ExecMem,
  offset~ : Int32 = 0,
) -> Int64 raise @asm.AsmError {
  self.validate_call_offset(offset)
  let err : Ref[Int32] = { val: 0, }
  let res = mbt_asm_call_i64_0(self, offset, err)
  if err.val != 0 {
    raise @asm.ExecMapFailed(err.val)
  }
  res
}

///|
pub fn ExecMem::call_i64_2(
  self : ExecMem,
  a : Int64,
  b : Int64,
  offset~ : Int32 = 0,
) -> Int64 raise @asm.AsmError {
  self.validate_call_offset(offset)
  let err : Ref[Int32] = { val: 0, }
  let res = mbt_asm_call_i64_2(self, offset, a, b, err)
  if err.val != 0 {
    raise @asm.ExecMapFailed(err.val)
  }
  res
}

///|
pub fn ExecMem::call_f64_2(
  self : ExecMem,
  a : Double,
  b : Double,
  offset~ : Int32 = 0,
) -> Double raise @asm.AsmError {
  self.validate_call_offset(offset)
  let err : Ref[Int32] = { val: 0, }
  let res = mbt_asm_call_f64_2(self, offset, a, b, err)
  if err.val != 0 {
    raise @asm.ExecMapFailed(err.val)
  }
  res
}

///|
/// Allocates a page-aligned W^X executable arena holding at least `min_bytes`.
pub fn CodeArena::new(
  min_bytes~ : Int32 = 65536,
) -> CodeArena raise @asm.AsmError {
  let err : Ref[Int32] = { val: 0, }
  let arena = mbt_asm_arena_new(min_bytes, err)
  if err.val != 0 {
    raise @asm.ExecMapFailed(err.val)
  }
  arena
}

///|
/// Appends `code` aligned to `align` bytes using strict W^X page transitions.
/// Returns the byte offset of the appended code inside the arena.
pub fn CodeArena::append(
  self : CodeArena,
  code : Bytes,
  align~ : Int32 = 16,
) -> Int32 raise @asm.AsmError {
  let err : Ref[Int32] = { val: 0, }
  let off = mbt_asm_arena_append(self, code, code.length(), align, err)
  if err.val != 0 {
    raise @asm.ExecMapFailed(err.val)
  }
  off
}

///|
/// Atomically patches one 4-byte-aligned instruction word in place under W^X.
pub fn CodeArena::patch_u32(
  self : CodeArena,
  offset : Int32,
  word : UInt32,
) -> Unit raise @asm.AsmError {
  let rc = mbt_asm_arena_patch_u32(self, offset, word)
  if rc != 0 {
    raise @asm.ExecMapFailed(rc)
  }
}

///|
/// Patches an arbitrary byte range in place under strict W^X page transitions
/// (e.g. overwriting a 5-byte x86-64 `nop5` with `E9 rel32`).
pub fn CodeArena::patch_bytes(
  self : CodeArena,
  offset : Int32,
  patch : Bytes,
) -> Unit raise @asm.AsmError {
  let rc = mbt_asm_arena_patch_bytes(self, offset, patch, patch.length())
  if rc != 0 {
    raise @asm.ExecMapFailed(rc)
  }
}

///|
pub fn CodeArena::base_addr(self : CodeArena) -> UInt64 {
  mbt_asm_arena_base_addr(self)
}

///|
pub fn CodeArena::used(self : CodeArena) -> Int32 {
  mbt_asm_arena_used(self)
}

///|
pub fn CodeArena::capacity(self : CodeArena) -> Int32 {
  mbt_asm_arena_capacity(self)
}

///|
/// Resets the bump cursor to zero so existing W^X backing pages can be reused.
/// Callers must guarantee no live execution or pointers reference old offsets.
pub fn CodeArena::reset(self : CodeArena) -> Unit {
  mbt_asm_arena_reset(self)
}

///|
pub fn CodeArena::release(self : CodeArena) -> Unit {
  mbt_asm_arena_release(self)
}
