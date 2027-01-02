///|
/// Pure AArch64 immediate, offset, and bitmask validators shared by both
/// `asm/aarch64` and the `graft/vm` macro frontend `asm/plugin`.

///|
pub fn is_valid_a64_imm12(imm : Int32) -> Bool {
  imm >= 0 && imm <= 4095
}

///|
pub fn is_valid_a64_imm16(imm : Int32) -> Bool {
  imm >= 0 && imm <= 65535
}

///|
pub fn is_valid_a64_shift64(shift : Int32) -> Bool {
  shift >= 0 && shift <= 63
}

///|
pub fn is_valid_a64_shift32(shift : Int32) -> Bool {
  shift >= 0 && shift <= 31
}

///|
pub fn is_valid_a64_pair_off(offset : Int32) -> Bool {
  (offset & 7) == 0 && offset >= -512 && offset <= 504
}

///|
pub fn is_valid_a64_simm9(offset : Int32) -> Bool {
  offset >= -256 && offset <= 255
}

///|
pub fn is_valid_a64_uimm64_off(offset : Int32) -> Bool {
  offset >= 0 && (offset & 7) == 0 && offset <= 32760
}

///|
pub fn is_valid_a64_scaled_or_unscaled_64(offset : Int32) -> Bool {
  is_valid_a64_uimm64_off(offset) || is_valid_a64_simm9(offset)
}

///|
pub fn is_valid_a64_uimm32_off(offset : Int32) -> Bool {
  offset >= 0 && (offset & 3) == 0 && offset <= 16380
}

///|
pub fn is_valid_a64_b_rel(byte_offset : Int32) -> Bool {
  (byte_offset & 3) == 0 &&
  byte_offset >= -134_217_728 &&
  byte_offset <= 134_217_724
}

///|
/// Encodes a 64-bit ARM64 logical bitmask immediate as `(N, immr, imms)`.
/// Returns `None` for values that cannot be represented (including `0` and `~0`).
pub fn encode_logical_imm64(val : UInt64) -> (UInt32, UInt32, UInt32)? {
  if val == 0UL || val == 0xFFFF_FFFF_FFFF_FFFFUL {
    return None
  }
  let mut size : Int32 = 64
  while size > 2 {
    let half = size >> 1
    let mask = (1UL << half) - 1UL
    let lo = val & mask
    let hi = (val >> half) & mask
    if lo == hi {
      size = half
    } else {
      break
    }
  }
  let elem_mask = if size == 64 {
    0xFFFF_FFFF_FFFF_FFFFUL
  } else {
    (1UL << size) - 1UL
  }
  let elem = val & elem_mask
  let mut r : Int32 = 0
  let mut rot = elem
  let mut found = false
  for step in 0..<size {
    let candidate = if step == 0 {
      elem
    } else {
      ((elem >> step) | (elem << (size - step))) & elem_mask
    }
    let lsb = candidate & 1UL
    let msb = (candidate >> (size - 1)) & 1UL
    if lsb == 1UL && msb == 0UL {
      rot = candidate
      r = step
      found = true
      break
    }
  }
  if !found {
    return None
  }
  if (rot & (rot + 1UL)) != 0UL {
    return None
  }
  let mut ones : Int32 = 0
  let mut tmp = rot
  while tmp != 0UL {
    ones += 1
    tmp = tmp >> 1
  }
  if ones <= 0 || ones >= size {
    return None
  }
  let immr = ((size - r) % size).reinterpret_as_uint() & 0x3FU
  let n_bit : UInt32 = if size == 64 { 1U } else { 0U }
  let len_prefix = (-(size << 1) & 0x3F).reinterpret_as_uint()
  let imms = (len_prefix | (ones - 1).reinterpret_as_uint()) & 0x3FU
  Some((n_bit, immr, imms))
}
