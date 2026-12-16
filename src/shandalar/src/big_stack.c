#include "big_stack.h"

#include <stdint.h>
#include <sys/mman.h>
#include <unistd.h>

#if defined(__aarch64__)
/* fn(argc, argv) with sp at top; back on the caller's stack afterwards. The
 * frame records still chain, so a backtrace goes on into the caller's. */
__attribute__((naked)) static int call_on_stack(int argc, char **argv, int (*fn)(int, char **),
                                                void *top)
{
  __asm__ volatile("stp x29, x30, [sp, #-16]!\n"
                   "mov x29, sp\n"
                   "mov x9, sp\n"
                   "mov sp, x3\n"
                   "sub sp, sp, #16\n"
                   "str x9, [sp]\n"
                   "blr x2\n"
                   "ldr x9, [sp]\n"
                   "mov sp, x9\n"
                   "ldp x29, x30, [sp], #16\n"
                   "ret\n");
}
#endif

static uintptr_t g_low;
static uintptr_t g_high;

int shandalar_run_on_big_stack(int (*fn)(int, char **), int argc, char **argv, size_t size)
{
#if defined(__aarch64__)
  const size_t page = (size_t)getpagesize();
  char *stack;
  size = (size + page - 1) / page * page;
  stack = mmap(NULL, size + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (stack != MAP_FAILED) {
    int result;
    mprotect(stack, page, PROT_NONE); /* running out ends here, not in other memory */
    g_low = (uintptr_t)stack + page;
    g_high = g_low + size;
    result = call_on_stack(argc, argv, fn, (void *)g_high);
    g_low = g_high = 0;
    munmap(stack, size + page);
    return result;
  }
#else
  (void)size;
#endif
  return fn(argc, argv);
}

int shandalar_big_stack_bounds(uintptr_t *low, uintptr_t *high)
{
  if (!g_low)
    return 0;
  *low = g_low;
  *high = g_high;
  return 1;
}
