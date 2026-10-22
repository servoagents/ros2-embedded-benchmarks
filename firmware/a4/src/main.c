#include "diagnostics.h"
#include "generated_ros_init.h"
#include "wifi.h"
#include <rcl/error_handling.h>
#include <rcl/rcl.h>
#include <rclc/executor.h>
#include <rclc/rclc.h>
#include <ros2_zephyr/allocator.h>
#include <zephyr/kernel.h>
static ros2z_deployment_context_t deployment;
static unsigned publish_errors;
extern int dds_lookup_participant(unsigned, int *, size_t);
extern int dds_lifecycle_report(int);
static void lifecycle_report(void)
{
  int participant;
  if (dds_lookup_participant(73, &participant, 1) == 1)
    dds_lifecycle_report(participant);
}
void subscription_callback(const void *message)
{
  if (rcl_publish(&deployment.publisher_outgoing, message, NULL) != RCL_RET_OK)
    publish_errors++;
}
#define CHECK(call)                                                                                \
  do {                                                                                             \
    int check_code = (call);                                                                       \
    if (check_code) {                                                                              \
      printk("BENCH_ROS2Z_FAIL line=%d code=%d\n", __LINE__, check_code);                          \
      return check_code;                                                                           \
    }                                                                                              \
  } while (0)
int main(void)
{
  CHECK(bench_wifi_connect());

  rcl_allocator_t allocator = {
      .allocate = ros2_zephyr_allocate,
      .deallocate = ros2_zephyr_deallocate,
      .reallocate = ros2_zephyr_reallocate,
      .zero_allocate = ros2_zephyr_zero_allocate,
      .state = ros2_zephyr_allocator_state(ROS2_ZEPHYR_ALLOCATION_ROS),
  };
  rclc_support_t support = {0};
  bench_stack_report("before-discovery");
  CHECK(rclc_support_init(&support, 0, NULL, &allocator));
  CHECK(ros2z_deployment_init(&deployment, &support, &allocator));

  bench_stack_report("startup");
  printk("BENCH_ROS2Z_READY bytes=64 domain=73 depth=1\n");
  for (;;) {
    rcl_ret_t rc = rclc_executor_spin_some(&deployment.executor, RCL_MS_TO_NS(500));
    if (rc != RCL_RET_OK && rc != RCL_RET_TIMEOUT)
      CHECK(rc);
    int command = bench_command();
    if (command == 's') {
      bench_stack_report("post-traffic");
    }
    if (command == 'h') {
      lifecycle_report();
    }
    if (command == 'e') {
      /* Deliberate public-API validation error, outside any timing window. */
      const char *invalid = rcl_publisher_get_topic_name(NULL);
      printk("BENCH_ROS2Z_ERROR_PROBE rejected=%d message=%s\n", invalid == NULL,
             rcl_get_error_string().str);
      rcl_reset_error();

      bench_stack_report("error-path");
    }
    if (command == 'q') {
      bench_stack_report("before-shutdown");
      CHECK(ros2z_deployment_fini(&deployment));
      CHECK(rclc_support_fini(&support));

      bench_stack_report("shutdown");
      printk("BENCH_ROS2Z_STOPPED\n");
      return 0;
    }
    if (publish_errors) {
      printk("BENCH_ROS2Z_FAIL publish=%u\n", publish_errors);
      return -1;
    }
  }
}
