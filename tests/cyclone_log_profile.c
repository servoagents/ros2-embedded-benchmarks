/* Host-only tests of the actual pinned DDSRT logger. Fatal tests use child
 * processes and retain SIGABRT; no fatal-policy override or longjmp escape. */
#include "dds/config.h"
#include "dds/ddsrt/log.h"
#include <assert.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
static atomic_uint records;
static _Thread_local char owner;
static _Thread_local int nested;
static int sink_fd = -1;
static char last[DDSRT_LOG_BUFFER_SIZE];
static void check_record(const dds_log_data_t *d)
{
  assert(d->hdrsize < DDSRT_LOG_BUFFER_SIZE);
  assert(d->size + 1 < DDSRT_LOG_BUFFER_SIZE);
  assert(d->message[d->size] == '\n');
  assert(d->message[d->size + 1] == 0);
  assert(strlen(d->message) == d->size + 1);
}
static void sink(void *unused, const dds_log_data_t *d)
{
  (void)unused;
  check_record(d);
  if (owner) {
    assert(d->message[0] == owner);
    assert(d->size == 3);
  } else
    memcpy(last, d->message, d->size + 2);
  atomic_fetch_add(&records, 1);
  if (sink_fd >= 0)
    assert(write(sink_fd, d->message, d->size + 1) == (ssize_t)d->size + 1);
}
static void nested_sink(void *unused, const dds_log_data_t *d)
{
  (void)unused;
  check_record(d);
  if (!nested) {
    nested = 1;
    DDS_ERROR("i\n");
    nested = 0;
  }
}
static void *worker(void *arg)
{
  owner = (char)(uintptr_t)arg;
  for (int i = 0; i < 1000; i++) {
    DDS_ERROR("%c", owner);
    DDS_ERROR("ok\n");
  }
  return NULL;
}
static void fatal_case(int long_message)
{
  int fds[2];
  assert(pipe(fds) == 0);
  pid_t pid = fork();
  assert(pid >= 0);
  if (pid == 0) {
    close(fds[0]);
    sink_fd = fds[1];
    alarm(5);
    struct rlimit r = {0, 0};
    setrlimit(RLIMIT_CORE, &r);
    if (long_message) {
      char text[DDSRT_LOG_BUFFER_SIZE * 2];
      memset(text, 'f', sizeof(text) - 1);
      text[sizeof(text) - 1] = 0;
      DDS_FATAL("%s\n", text);
    } else
      DDS_FATAL("fatal-check\n");
    _exit(99);
  }
  close(fds[1]);
  char text[DDSRT_LOG_BUFFER_SIZE + 1];
  ssize_t n = read(fds[0], text, sizeof(text) - 1);
  assert(n > 0);
  text[n] = 0;
  close(fds[0]);
  int status;
  assert(waitpid(pid, &status, 0) == pid);
  assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
  if (long_message)
    assert(strstr(text, "(trunc)\n"));
  else
    assert(!strcmp(text, "fatal-check\n"));
}
int main(void)
{
  dds_set_log_sink(sink, NULL);
  dds_set_log_mask(DDS_LC_ERROR | DDS_LC_FATAL);
  DDS_ERROR("part");
  assert(atomic_load(&records) == 0);
  DDS_ERROR("-tail\n");
  assert(!strcmp(last, "part-tail\n"));
  char text[DDSRT_LOG_BUFFER_SIZE * 3];
  memset(text, 'x', sizeof(text) - 1);
  text[sizeof(text) - 1] = 0;
  for (size_t n = 1; n < sizeof(text); n++) {
    char save = text[n];
    text[n] = 0;
    DDS_ERROR("%s\n", text);
    assert(strlen(last) < DDSRT_LOG_BUFFER_SIZE);
    text[n] = save;
  }
  DDS_ERROR("%s\n", text);
  assert(strstr(last, "(trunc)\n"));
  DDS_ERROR("reset\n");
  assert(!strcmp(last, "reset\n"));
  unsigned before = atomic_load(&records);
  pthread_t t[4];
  for (unsigned i = 0; i < 4; i++)
    assert(!pthread_create(&t[i], NULL, worker, (void *)(uintptr_t)('A' + i)));
  for (unsigned i = 0; i < 4; i++)
    assert(!pthread_join(t[i], NULL));
  assert(atomic_load(&records) == before + 4000);
  fatal_case(0);
  fatal_case(1);
  /* Reentrant sinks share the caller's TLS record. Only bounded termination
   * is tested; independent nested-message retention is not promised. */
  pid_t p = fork();
  assert(p >= 0);
  if (!p) {
    alarm(5);
    dds_set_log_sink(nested_sink, NULL);
    DDS_ERROR("o\n");
    _exit(0);
  }
  int status;
  assert(waitpid(p, &status, 0) == p);
  assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
  printf("PASS capacity=%d boundaries/long/partial/concurrent/reentrant/fatal\n",
         DDSRT_LOG_BUFFER_SIZE);
}
