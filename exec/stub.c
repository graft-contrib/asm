#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <moonbit.h>
#include "stub_abi.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#endif
#endif

static size_t mbt_asm_get_page_size(void) {
  static size_t cached = 0;
  if (cached == 0) {
#if defined(_WIN32)
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    cached = (si.dwPageSize > 0) ? (size_t)si.dwPageSize : 4096u;
#else
    long ps = sysconf(_SC_PAGESIZE);
    cached = (ps > 0) ? (size_t)ps : 4096u;
#endif
  }
  return cached;
}

static size_t mbt_asm_round_up(size_t n, size_t align) {
  if (align == 0) {
    return n;
  }
  size_t rem = n % align;
  return (rem == 0) ? n : (n + (align - rem));
}

static void mbt_asm_flush_icache(void *start, size_t len) {
  if (len == 0) {
    return;
  }
#if defined(_WIN32)
  FlushInstructionCache(GetCurrentProcess(), start, len);
#elif defined(__APPLE__)
  sys_icache_invalidate(start, len);
#else
  __builtin___clear_cache((char *)start, (char *)start + len);
#endif
}

static void *mbt_asm_os_alloc_rw(size_t map_len, int32_t *out_err) {
#if defined(_WIN32)
  void *mem = VirtualAlloc(NULL, map_len, MEM_COMMIT | MEM_RESERVE,
                           PAGE_READWRITE);
  if (mem == NULL) {
    *out_err = (int32_t)GetLastError();
    return NULL;
  }
  return mem;
#elif defined(__APPLE__)
  void *mem = mmap(NULL, map_len, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_JIT, -1, 0);
  if (mem == MAP_FAILED) {
    *out_err = errno;
    return NULL;
  }
  pthread_jit_write_protect_np(0);
  return mem;
#else
  void *mem = mmap(NULL, map_len, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (mem == MAP_FAILED) {
    *out_err = errno;
    return NULL;
  }
  return mem;
#endif
}

static void *mbt_asm_os_alloc_rx(size_t map_len, int32_t *out_err) {
#if defined(_WIN32)
  void *mem = VirtualAlloc(NULL, map_len, MEM_COMMIT | MEM_RESERVE,
                           PAGE_EXECUTE_READ);
  if (mem == NULL) {
    *out_err = (int32_t)GetLastError();
    return NULL;
  }
  return mem;
#elif defined(__APPLE__)
  void *mem = mmap(NULL, map_len, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_JIT, -1, 0);
  if (mem == MAP_FAILED) {
    *out_err = errno;
    return NULL;
  }
  pthread_jit_write_protect_np(1);
  return mem;
#else
  void *mem = mmap(NULL, map_len, PROT_READ | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (mem == MAP_FAILED) {
    *out_err = errno;
    return NULL;
  }
  return mem;
#endif
}

static int32_t mbt_asm_os_protect_rw(void *addr, size_t len) {
#if defined(_WIN32)
  DWORD old_prot = 0;
  return VirtualProtect(addr, len, PAGE_READWRITE, &old_prot)
             ? 0
             : (int32_t)GetLastError();
#elif defined(__APPLE__)
  (void)addr;
  (void)len;
  pthread_jit_write_protect_np(0);
  return 0;
#else
  return (mprotect(addr, len, PROT_READ | PROT_WRITE) == 0) ? 0 : errno;
#endif
}

static int32_t mbt_asm_os_protect_rx(void *addr, size_t len) {
#if defined(_WIN32)
  DWORD old_prot = 0;
  return VirtualProtect(addr, len, PAGE_EXECUTE_READ, &old_prot)
             ? 0
             : (int32_t)GetLastError();
#elif defined(__APPLE__)
  (void)addr;
  (void)len;
  pthread_jit_write_protect_np(1);
  return 0;
#else
  return (mprotect(addr, len, PROT_READ | PROT_EXEC) == 0) ? 0 : errno;
#endif
}

static void mbt_asm_os_free(void *addr, size_t len) {
#if defined(_WIN32)
  (void)len;
  VirtualFree(addr, 0, MEM_RELEASE);
#else
  munmap(addr, len);
#endif
}

MOONBIT_FFI_EXPORT
int64_t mbt_asm_page_size(void) {
  return (int64_t)mbt_asm_get_page_size();
}

MOONBIT_FFI_EXPORT
int32_t mbt_asm_host_arch(void) {
#if defined(__aarch64__) || defined(_M_ARM64)
  return 1;
#elif defined(__x86_64__) || defined(_M_X64)
  return 2;
#else
  return 0;
#endif
}

/* ExecMem: single immutable W^X executable mapping */

typedef struct {
  uint8_t *base;
  size_t map_len;
  int32_t code_len;
} mbt_asm_exec_mem_t;

static void mbt_asm_exec_mem_finalize(void *obj) {
  mbt_asm_exec_mem_t *m = (mbt_asm_exec_mem_t *)obj;
  if (m->base != NULL && m->map_len > 0) {
    mbt_asm_os_free(m->base, m->map_len);
    m->base = NULL;
    m->map_len = 0;
    m->code_len = 0;
  }
}

static mbt_asm_exec_mem_t *mbt_asm_exec_make_empty(void) {
  mbt_asm_exec_mem_t *ext = (mbt_asm_exec_mem_t *)moonbit_make_external_object(
      mbt_asm_exec_mem_finalize, sizeof(mbt_asm_exec_mem_t));
  ext->base = NULL;
  ext->map_len = 0;
  ext->code_len = 0;
  return ext;
}

MOONBIT_FFI_EXPORT
void *mbt_asm_exec_alloc(mbt_borrowed_bytes_t code, int32_t len, int32_t *out_err) {
  *out_err = 0;
  if (len < 0 || (len > 0 && code == NULL)) {
    *out_err = EINVAL;
    return mbt_asm_exec_make_empty();
  }
  size_t ps = mbt_asm_get_page_size();
  size_t need = (len > 0) ? (size_t)len : ps;
  size_t map_len = mbt_asm_round_up(need, ps);

  void *mem = mbt_asm_os_alloc_rw(map_len, out_err);
  if (mem == NULL) {
    return mbt_asm_exec_make_empty();
  }
  if (len > 0) {
    memcpy(mem, code, (size_t)len);
    mbt_asm_flush_icache(mem, (size_t)len);
  }
  int32_t prc = mbt_asm_os_protect_rx(mem, map_len);
  if (prc != 0) {
    mbt_asm_os_free(mem, map_len);
    *out_err = prc;
    return mbt_asm_exec_make_empty();
  }

  mbt_asm_exec_mem_t *ext = mbt_asm_exec_make_empty();
  ext->base = (uint8_t *)mem;
  ext->map_len = map_len;
  ext->code_len = len;
  return ext;
}

MOONBIT_FFI_EXPORT
void mbt_asm_exec_release(void *obj) {
  if (obj != NULL) {
    mbt_asm_exec_mem_finalize(obj);
  }
}

MOONBIT_FFI_EXPORT
uint64_t mbt_asm_exec_addr(void *obj) {
  mbt_asm_exec_mem_t *m = (mbt_asm_exec_mem_t *)obj;
  return (m != NULL && m->base != NULL) ? (uint64_t)(uintptr_t)m->base : 0u;
}

MOONBIT_FFI_EXPORT
int32_t mbt_asm_exec_len(void *obj) {
  mbt_asm_exec_mem_t *m = (mbt_asm_exec_mem_t *)obj;
  return (m != NULL) ? m->code_len : 0;
}

/* CodeArena: W^X page-slab executable arena supporting trace append/patch */

typedef struct {
  uint8_t *base;
  size_t capacity;
  size_t used;
  size_t page_size;
} mbt_asm_arena_t;

static void mbt_asm_arena_finalize(void *obj) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  if (a->base != NULL && a->capacity > 0) {
    mbt_asm_os_free(a->base, a->capacity);
    a->base = NULL;
    a->capacity = 0;
    a->used = 0;
  }
}

static mbt_asm_arena_t *mbt_asm_arena_make_empty(size_t ps) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)moonbit_make_external_object(
      mbt_asm_arena_finalize, sizeof(mbt_asm_arena_t));
  a->base = NULL;
  a->capacity = 0;
  a->used = 0;
  a->page_size = ps;
  return a;
}

MOONBIT_FFI_EXPORT
void *mbt_asm_arena_new(int32_t min_bytes, int32_t *out_err) {
  *out_err = 0;
  size_t ps = mbt_asm_get_page_size();
  if (min_bytes < 0) {
    *out_err = EINVAL;
    return mbt_asm_arena_make_empty(ps);
  }
  size_t req = (min_bytes > 0) ? (size_t)min_bytes : (64u * 1024u);
  size_t cap = mbt_asm_round_up(req, ps);
  void *mem = mbt_asm_os_alloc_rx(cap, out_err);
  if (mem == NULL) {
    return mbt_asm_arena_make_empty(ps);
  }
  mbt_asm_arena_t *a = mbt_asm_arena_make_empty(ps);
  a->base = (uint8_t *)mem;
  a->capacity = cap;
  a->used = 0;
  a->page_size = ps;
  return a;
}

MOONBIT_FFI_EXPORT
int32_t mbt_asm_arena_append(void *obj, mbt_borrowed_bytes_t code, int32_t len,
                             int32_t align, int32_t *out_err) {
  *out_err = 0;
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  if (a == NULL || a->base == NULL || len < 0 || (len > 0 && code == NULL)) {
    *out_err = EINVAL;
    return -1;
  }
  size_t al = (align > 1) ? (size_t)align : 1u;
  size_t start = mbt_asm_round_up(a->used, al);
  size_t end = start + (size_t)len;
  if (start < a->used || end < start || end > a->capacity) {
    *out_err = ENOMEM;
    return -1;
  }
  size_t ps = a->page_size;
  size_t p_start = (start / ps) * ps;
  size_t p_end = mbt_asm_round_up(end, ps);
  if (p_end > p_start) {
    int32_t prc = mbt_asm_os_protect_rw(a->base + p_start, p_end - p_start);
    if (prc != 0) {
      *out_err = prc;
      return -1;
    }
    if (len > 0) {
      memcpy(a->base + start, code, (size_t)len);
      mbt_asm_flush_icache(a->base + start, (size_t)len);
    }
    prc = mbt_asm_os_protect_rx(a->base + p_start, p_end - p_start);
    if (prc != 0) {
      mbt_asm_arena_finalize(a);
      *out_err = prc;
      return -1;
    }
  }
  a->used = end;
  return (int32_t)start;
}

MOONBIT_FFI_EXPORT
int32_t mbt_asm_arena_patch_u32(void *obj, int32_t offset, uint32_t word) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  if (a == NULL || a->base == NULL || offset < 0 || (offset & 3) != 0 ||
      (size_t)offset + 4u > a->used) {
    return EINVAL;
  }
  size_t ps = a->page_size;
  size_t p_start = ((size_t)offset / ps) * ps;
  int32_t prc = mbt_asm_os_protect_rw(a->base + p_start, ps);
  if (prc != 0) {
    return prc;
  }
  uint32_t *slot = (uint32_t *)(a->base + offset);
  *slot = word;
  mbt_asm_flush_icache(slot, 4u);
  prc = mbt_asm_os_protect_rx(a->base + p_start, ps);
  if (prc != 0) {
    mbt_asm_arena_finalize(a);
  }
  return prc;
}

MOONBIT_FFI_EXPORT
int32_t mbt_asm_arena_patch_bytes(void *obj, int32_t offset,
                                  mbt_borrowed_bytes_t patch, int32_t len) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  if (a == NULL || a->base == NULL || patch == NULL || offset < 0 || len <= 0 ||
      (size_t)offset + (size_t)len > a->used) {
    return EINVAL;
  }
  size_t ps = a->page_size;
  size_t start = (size_t)offset;
  size_t end = start + (size_t)len;
  size_t p_start = (start / ps) * ps;
  size_t p_end = mbt_asm_round_up(end, ps);
  int32_t prc = mbt_asm_os_protect_rw(a->base + p_start, p_end - p_start);
  if (prc != 0) {
    return prc;
  }
  memcpy(a->base + start, patch, (size_t)len);
  mbt_asm_flush_icache(a->base + start, (size_t)len);
  prc = mbt_asm_os_protect_rx(a->base + p_start, p_end - p_start);
  if (prc != 0) {
    mbt_asm_arena_finalize(a);
  }
  return prc;
}

MOONBIT_FFI_EXPORT
void mbt_asm_arena_reset(void *obj) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  if (a != NULL && a->base != NULL) {
    a->used = 0;
  }
}

MOONBIT_FFI_EXPORT
uint64_t mbt_asm_arena_base_addr(void *obj) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  return (a != NULL && a->base != NULL) ? (uint64_t)(uintptr_t)a->base : 0u;
}

MOONBIT_FFI_EXPORT
int32_t mbt_asm_arena_used(void *obj) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  return (a != NULL) ? (int32_t)a->used : 0;
}

MOONBIT_FFI_EXPORT
int32_t mbt_asm_arena_capacity(void *obj) {
  mbt_asm_arena_t *a = (mbt_asm_arena_t *)obj;
  return (a != NULL) ? (int32_t)a->capacity : 0;
}

MOONBIT_FFI_EXPORT
void mbt_asm_arena_release(void *obj) {
  if (obj != NULL) {
    mbt_asm_arena_finalize(obj);
  }
}

/* Direct test trampolines */

MOONBIT_FFI_EXPORT
int64_t mbt_asm_call_i64_0(void *obj, int32_t offset, int32_t *out_err) {
  *out_err = 0;
  mbt_asm_exec_mem_t *m = (mbt_asm_exec_mem_t *)obj;
  if (m == NULL || m->base == NULL || offset < 0 || offset >= m->code_len) {
    *out_err = EINVAL;
    return 0;
  }
  typedef int64_t (*fn_t)(void);
  return ((fn_t)(m->base + offset))();
}

MOONBIT_FFI_EXPORT
int64_t mbt_asm_call_i64_2(void *obj, int32_t offset, int64_t a, int64_t b,
                           int32_t *out_err) {
  *out_err = 0;
  mbt_asm_exec_mem_t *m = (mbt_asm_exec_mem_t *)obj;
  if (m == NULL || m->base == NULL || offset < 0 || offset >= m->code_len) {
    *out_err = EINVAL;
    return 0;
  }
  typedef int64_t (*fn_t)(int64_t, int64_t);
  return ((fn_t)(m->base + offset))(a, b);
}

MOONBIT_FFI_EXPORT
double mbt_asm_call_f64_2(void *obj, int32_t offset, double a, double b,
                          int32_t *out_err) {
  *out_err = 0;
  mbt_asm_exec_mem_t *m = (mbt_asm_exec_mem_t *)obj;
  if (m == NULL || m->base == NULL || offset < 0 || offset >= m->code_len) {
    *out_err = EINVAL;
    return 0.0;
  }
  typedef double (*fn_t)(double, double);
  return ((fn_t)(m->base + offset))(a, b);
}
