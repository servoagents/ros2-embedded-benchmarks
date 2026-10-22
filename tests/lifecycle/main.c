/* Diagnostic host harness: exact pinned C RMW, generated Ping64, no extra readers. */
#define _GNU_SOURCE
#include "bench_interfaces/msg/detail/ping64__rosidl_typesupport_cyclonedds_c.h"
#include "bench_interfaces/msg/detail/ping64__struct.h"
#include "dds/ddsi/ddsi_entity_index.h"
#include "dds/ddsi/ddsi_gc.h"
#include "dds/ddsi/ddsi_thread.h"
#include "dds/ddsrt/heap.h"
#include "dds__entity.h"
#include "rcutils/strdup.h"
#include "rmw_cyclonedds_c.c"
#include <execinfo.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* Host-only metadata. This is never compiled into the target firmware. */
typedef union block block;
union block {
  max_align_t alignment;
  struct {
    block *next, *prev;
    size_t size;
    unsigned long id;
    unsigned generation;
    int depth;
    void *trace[20];
  } m;
};
static pthread_mutex_t allocations_lock = PTHREAD_MUTEX_INITIALIZER;
static block *allocations;
static unsigned long serial;
static atomic_uint generation;
static void *tracked_malloc(size_t n)
{
  if (n > SIZE_MAX - sizeof(block))
    return NULL;
  block *b = malloc(sizeof(*b) + n);
  if (!b)
    return NULL;
  b->m.size = n;
  b->m.generation = atomic_load(&generation);
  b->m.depth = backtrace(b->m.trace, 20);
  pthread_mutex_lock(&allocations_lock);
  b->m.id = ++serial;
  b->m.prev = NULL;
  b->m.next = allocations;
  if (allocations)
    allocations->m.prev = b;
  allocations = b;
  pthread_mutex_unlock(&allocations_lock);
  return b + 1;
}
static void tracked_free(void *p)
{
  if (!p)
    return;
  block *b = (block *)p - 1;
  pthread_mutex_lock(&allocations_lock);
  if (b->m.prev)
    b->m.prev->m.next = b->m.next;
  else
    allocations = b->m.next;
  if (b->m.next)
    b->m.next->m.prev = b->m.prev;
  pthread_mutex_unlock(&allocations_lock);
  free(b);
}
static void *tracked_calloc(size_t n, size_t s)
{
  if (s && n > SIZE_MAX / s)
    return NULL;
  void *p = tracked_malloc(n * s);
  if (p)
    memset(p, 0, n * s);
  return p;
}
static void *tracked_realloc(void *p, size_t n)
{
  if (!p)
    return tracked_malloc(n);
  void *q = tracked_malloc(n);
  if (q) {
    size_t old = ((block *)p - 1)->m.size;
    memcpy(q, p, old < n ? old : n);
    tracked_free(p);
  }
  return q;
}
static void snapshot(const char *root, unsigned cycle)
{
  char path[1024];
  snprintf(path, sizeof(path), "%s/live-%03u.tsv", root, cycle);
  FILE *f = fopen(path, "w");
  if (!f)
    abort();
  size_t bytes = 0, count = 0;
  pthread_mutex_lock(&allocations_lock);
  for (block *b = allocations; b; b = b->m.next) {
    bytes += b->m.size;
    count++;
    fprintf(f, "%lu\t%u\t%zu\t%p", b->m.id, b->m.generation, b->m.size, (void *)(b + 1));
    for (int i = 0; i < b->m.depth; i++)
      fprintf(f, "\t%p", b->m.trace[i]);
    fputc('\n', f);
  }
  pthread_mutex_unlock(&allocations_lock);
  fclose(f);
  printf("SNAPSHOT cycle=%u bytes=%zu blocks=%zu\n", cycle, bytes, count);
  fflush(stdout);
}
static int proxies(struct ddsi_domaingv *gv, bool report)
{
  struct ddsi_thread_state *ts = ddsi_lookup_thread_state();
  ddsi_thread_state_awake(ts, gv);
  int n = 0;
  enum ddsi_entity_kind kinds[] = {DDSI_EK_PROXY_PARTICIPANT, DDSI_EK_PROXY_WRITER,
                                   DDSI_EK_PROXY_READER};
  for (size_t k = 0; k < 3; k++) {
    struct ddsi_entity_enum it;
    ddsi_entidx_enum_init(&it, gv->entity_index, kinds[k]);
    struct ddsi_entity_common *e;
    while ((e = ddsi_entidx_enum_next(&it))) {
      n++;
      if (report)
        printf("PROXY gen=%u kind=%d guid=%08x:%08x:%08x:%08x\n", atomic_load(&generation),
               kinds[k], e->guid.prefix.u[0], e->guid.prefix.u[1], e->guid.prefix.u[2],
               e->guid.entityid.u);
    }
    ddsi_entidx_enum_fini(&it);
  }
  ddsi_thread_state_asleep(ts);
  return n;
}
extern int dds_lifecycle_report(dds_entity_t);
extern void ddsi_gcreq_queue_drain(struct ddsi_gcreq_queue *);
#define CHECK(x)                                                                                   \
  do {                                                                                             \
    if (!(x)) {                                                                                    \
      fprintf(stderr, "FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, #x,                             \
              rmw_get_error_string().str);                                                         \
      abort();                                                                                     \
    }                                                                                              \
  } while (0)
int main(int argc, char **argv)
{
  CHECK(argc == 3);
  unsigned cycles = atoi(argv[2]);
  const char *out = argv[1];
  ddsrt_set_allocator(
      (ddsrt_allocation_ops_t){tracked_malloc, tracked_calloc, tracked_realloc, tracked_free});
  setenv("CYCLONEDDS_URI",
         "<CycloneDDS><Domain><General><Interfaces><NetworkInterface "
         "name='lo'/></Interfaces><AllowMulticast>false</AllowMulticast><MaxMessageSize>1400B</"
         "MaxMessageSize></General><Sizing><ReceiveBufferSize>8KiB</"
         "ReceiveBufferSize><ReceiveBufferChunkSize>4KiB</ReceiveBufferChunkSize></"
         "Sizing><Discovery><ParticipantIndex>0</ParticipantIndex><MaxAutoParticipantIndex>1</"
         "MaxAutoParticipantIndex><Peers><Peer "
         "Address='127.0.0.1'/></Peers></Discovery><Internal><MultipleReceiveThreads>false</"
         "MultipleReceiveThreads></Internal></Domain></CycloneDDS>",
         1);
  rmw_init_options_t opts = rmw_get_zero_initialized_init_options();
  CHECK(rmw_init_options_init(&opts, rcutils_get_default_allocator()) == RMW_RET_OK);
  opts.domain_id = getenv("REPRO_DOMAIN") ? atoi(getenv("REPRO_DOMAIN")) : 74;
  opts.enclave = rcutils_strdup("/", opts.allocator);
  rmw_context_t ctx = rmw_get_zero_initialized_context();
  CHECK(rmw_init(&opts, &ctx) == RMW_RET_OK);
  CHECK(rmw_init_options_fini(&opts) == RMW_RET_OK);
  rmw_node_t *node = rmw_create_node(&ctx, "lifecycle_echo", "/");
  CHECK(node);
  const rosidl_message_type_support_t *type = ROSIDL_TYPESUPPORT_INTERFACE__MESSAGE_SYMBOL_NAME(
      rosidl_typesupport_cyclonedds_c, bench_interfaces, msg, Ping64)();
  rmw_qos_profile_t qos = rmw_qos_profile_default;
  qos.depth = 1;
  qos.reliability = RMW_QOS_POLICY_RELIABILITY_BEST_EFFORT;
  qos.durability = RMW_QOS_POLICY_DURABILITY_VOLATILE;
  rmw_publisher_options_t po = rmw_get_default_publisher_options();
  rmw_subscription_options_t so = rmw_get_default_subscription_options();
  rmw_publisher_t *pub = rmw_create_publisher(node, type, "/bench/pong", &qos, &po);
  CHECK(pub);
  rmw_subscription_t *sub = rmw_create_subscription(node, type, "/bench/ping", &qos, &so);
  CHECK(sub);
  rmw_wait_set_t *ws = rmw_create_wait_set(&ctx, 1);
  CHECK(ws);
  dds_entity *de;
  CHECK(dds_entity_pin(ctx.impl->domain, &de) == DDS_RETCODE_OK);
  struct ddsi_domaingv *gv = &((dds_domain *)de)->gv;
  ddsi_gcreq_queue_drain(gv->gcreq_queue);
  snapshot(out, 0);
  for (unsigned c = 1; c <= cycles; c++) {
    atomic_store(&generation, c);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
      char dest[1024], seq[30];
      snprintf(dest, sizeof(dest), "%s/peer-%03u", out, c);
      snprintf(seq, sizeof(seq), "%u", c * 1000);
      setenv("BENCH_SEQ_BASE", seq, 1);
      setenv("ROS_DOMAIN_ID", getenv("REPRO_DOMAIN") ? getenv("REPRO_DOMAIN") : "74", 1);
      setenv("RMW_IMPLEMENTATION", "rmw_cyclonedds_cpp", 1);
      setenv("CYCLONEDDS_URI",
             "<CycloneDDS><Domain><General><Interfaces><NetworkInterface "
             "name='lo'/></Interfaces><AllowMulticast>false</AllowMulticast></"
             "General><Discovery><ParticipantIndex>1</ParticipantIndex><Peers><Peer "
             "Address='127.0.0.1'/></Peers></Discovery></Domain></CycloneDDS>",
             1);
      execl("build/install64/bench_peer/lib/bench_peer/bench_peer", "bench_peer", dest, "--smoke",
            NULL);
      _exit(127);
    }
    bool seen = false;
    int status;
    unsigned echoes = 0;
    while (waitpid(pid, &status, WNOHANG) == 0) {
      void *data = sub->data;
      rmw_subscriptions_t subs = {1, &data};
      rmw_time_t timeout = {0, 10000000};
      rmw_ret_t rc = rmw_wait(&subs, NULL, NULL, NULL, NULL, ws, &timeout);
      CHECK(rc == RMW_RET_OK || rc == RMW_RET_TIMEOUT);
      bool taken = false;
      bench_interfaces__msg__Ping64 msg;
      CHECK(rmw_take(sub, &msg, &taken, NULL) == RMW_RET_OK);
      if (taken) {
        CHECK(rmw_publish(pub, &msg, NULL) == RMW_RET_OK);
        echoes++;
      }
      if (!seen && proxies(gv, false) > 0) {
        proxies(gv, true);
        seen = true;
      }
    }
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(echoes == 100);
    unsigned ticks = 0;
    while (proxies(gv, false) > 0 && ticks++ < 4000)
      usleep(10000);
    CHECK(proxies(gv, false) == 0);
    /* Queue drain waits for outstanding requests including deferred callbacks, not a timer. */
    ddsi_gcreq_queue_drain(gv->gcreq_queue);
    CHECK(proxies(gv, false) == 0);
    printf("QUIESCENT cycle=%u proxies=0 gc_drained=1 echoes=%u\n", c, echoes);
    dds_lifecycle_report(ctx.impl->participant);
    snapshot(out, c);
  }
  dds_entity_unpin(de);
  CHECK(rmw_destroy_wait_set(ws) == RMW_RET_OK);
  CHECK(rmw_destroy_subscription(node, sub) == RMW_RET_OK);
  CHECK(rmw_destroy_publisher(node, pub) == RMW_RET_OK);
  CHECK(rmw_destroy_node(node) == RMW_RET_OK);
  CHECK(rmw_shutdown(&ctx) == RMW_RET_OK);
  CHECK(rmw_context_fini(&ctx) == RMW_RET_OK);
  snapshot(out, cycles + 1);
  return 0;
}
