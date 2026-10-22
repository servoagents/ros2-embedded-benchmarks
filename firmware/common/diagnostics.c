/* Qualification diagnostics: invoked only before readiness or by serial command
 * after the host measurement has ended. No diagnostic worker thread. */
#include "diagnostics.h"
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
struct row {
  char name[32];
  size_t size, unused, delta;
  int rc;
};
static struct row rows[32];
static size_t count;
/* Same ISR watermark facility used by this pinned Zephyr thread_analyzer. */
extern int z_stack_space_get(const uint8_t *, size_t, size_t *);
K_KERNEL_STACK_ARRAY_DECLARE(z_interrupt_stacks, CONFIG_MP_MAX_NUM_CPUS, CONFIG_ISR_STACK_SIZE);
/* ESP simpleboot bypasses arch/riscv/reset.S's 0xaa ISR fill. Initialize the
 * watermark before drivers/interrupt use, without touching a live stack frame.
 * The ROM/simpleboot loader uses its separate DRAM_STACK_START stack. */
static int init_isr_watermark(void)
{
  uintptr_t sp;
  __asm__ volatile("mv %0, sp" : "=r"(sp));
  uintptr_t begin = (uintptr_t)K_KERNEL_STACK_BUFFER(z_interrupt_stacks[0]);
  uintptr_t end = begin + K_KERNEL_STACK_SIZEOF(z_interrupt_stacks[0]);
  if (sp >= begin && sp < end)
    end = sp > begin + 256 ? sp - 256 : begin;
  for (volatile uint32_t *p = (volatile uint32_t *)begin; (uintptr_t)(p + 1) <= end; ++p)
    *p = 0xaaaaaaaa;
  return 0;
}
SYS_INIT(init_isr_watermark, PRE_KERNEL_1, 0);

static void collect(const struct k_thread *thread, void *unused)
{
  (void)unused;
  if (count >= ARRAY_SIZE(rows))
    return;
  struct row *r = &rows[count++];
  const char *name = k_thread_name_get((k_tid_t)thread);
  strncpy(r->name, name && name[0] ? name : "unnamed", sizeof(r->name) - 1);
  r->size = thread->stack_info.size;
  r->delta = thread->stack_info.delta;
  r->unused = 0;
  r->rc = k_thread_stack_space_get(thread, &r->unused);
}
void bench_stack_report(const char *phase)
{
  count = 0;
  k_thread_foreach(collect, NULL);
  printk("BENCH_STACK_BEGIN phase=%s count=%u\n", phase, (unsigned)count);
  for (size_t i = 0; i < count; i++) {
    struct row *r = &rows[i];
    printk("BENCH_STACK name=%s size=%u delta=%u unused=%u rc=%d\n", r->name, (unsigned)r->size,
           (unsigned)r->delta, (unsigned)r->unused, r->rc);
    k_sleep(K_MSEC(10)); /* Drain deferred logging outside the timing window. */
  }
  size_t isr_unused = 0;
  int isr_rc = z_stack_space_get((const uint8_t *)K_KERNEL_STACK_BUFFER(z_interrupt_stacks[0]),
                                 K_KERNEL_STACK_SIZEOF(z_interrupt_stacks[0]), &isr_unused);
  printk("BENCH_STACK name=ISR0 size=%u delta=0 unused=%u rc=%d\n",
         (unsigned)K_KERNEL_STACK_SIZEOF(z_interrupt_stacks[0]), (unsigned)isr_unused, isr_rc);
  printk("BENCH_STACK_END phase=%s\n", phase);
  k_sleep(K_MSEC(50));
}
int bench_command(void)
{
  const struct device *uart = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
  unsigned char c;
  return uart_poll_in(uart, &c) == 0 ? c : -1;
}
