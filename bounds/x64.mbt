///|
/// Pure x86-64 immediate and shift validators shared by both
/// `asm/x86_64` and the `graft/vm` macro frontend `asm/plugin`.

///|
pub fn is_valid_x64_shift64(shift : Int32) -> Bool {
  shift >= 0 && shift <= 63
}

///|
pub fn is_valid_x64_shift32(shift : Int32) -> Bool {
  shift >= 0 && shift <= 31
}

///|
pub fn is_valid_x64_simm32(val : Int64) -> Bool {
  val >= -2147483648L && val <= 2147483647L
}

///|
pub fn is_valid_x64_uimm32(val : Int64) -> Bool {
  val >= 0L && val <= 4294967295L
}
