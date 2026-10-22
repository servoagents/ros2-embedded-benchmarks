/* White-box test forces different magazine assignments deterministically.
 * Production assignments depend on thread stack addresses and contention. */
#include "ddsi_freelist.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#if DDSI_FREELIST_TYPE != DDSI_FREELIST_DOUBLE
#error "This regression requires DDSI_FREELIST_DOUBLE"
#endif
struct item {
  struct item *next;
  atomic_int held;
};
static struct ddsi_freelist list;
static struct item objects[600];
static void nop_free(void *p) { (void)p; }
static void *producer(void *arg)
{
  freelist_inner_idx = 1;
  ddsi_freelist_push(&list, arg);
  return NULL;
}
static void *stress(void *arg)
{
  freelist_inner_idx = (int)(uintptr_t)arg % 4;
  for (int i = 0; i < 100000; i++) {
    struct item *p = ddsi_freelist_pop(&list);
    if (!p)
      continue;
    if (atomic_exchange(&p->held, 1))
      abort();
    atomic_store(&p->held, 0);
    if (!ddsi_freelist_push(&list, p))
      abort();
  }
  return NULL;
}
int main(void)
{
  ddsi_freelist_init(&list, 2048, offsetof(struct item, next));
  freelist_inner_idx = 0;
  pthread_t t;
  pthread_create(&t, NULL, producer, &objects[0]);
  pthread_join(t, NULL);
  void *p = ddsi_freelist_pop(&list);
  if (p != &objects[0]) {
    fprintf(stderr, "FAIL: reusable object stranded in another partial magazine\n");
    ddsi_freelist_fini(&list, nop_free);
    return 1;
  }
  for (int i = 0; i < 32; i++)
    if (!ddsi_freelist_push(&list, &objects[i]))
      abort();
  pthread_t threads[8];
  for (uintptr_t i = 0; i < 8; i++)
    pthread_create(&threads[i], NULL, stress, (void *)i);
  for (int i = 0; i < 8; i++)
    pthread_join(threads[i], NULL);
  unsigned count = 0;
  while (ddsi_freelist_pop(&list))
    count++;
  ddsi_freelist_fini(&list, nop_free);
  if (count != 32) {
    fprintf(stderr, "FAIL: object conservation %u/32\n", count);
    return 1;
  }
  ddsi_freelist_init(&list, 2048, offsetof(struct item, next));
  freelist_inner_idx = 1;
  for (int i = 0; i < 600; i++)
    if (!ddsi_freelist_push(&list, &objects[i]))
      abort();
  freelist_inner_idx = 0;
  count = 0;
  struct item *item;
  while ((item = ddsi_freelist_pop(&list))) {
    if (atomic_exchange(&item->held, 1))
      abort();
    count++;
  }
  if (count != 600)
    abort();
  ddsi_freelist_fini(&list, nop_free);
  puts("PASS: cross-thread reuse; 800000 concurrent operations; 32/32 conserved; full and partial "
       "magazines 600/600");
  return 0;
}
