cmake_minimum_required(VERSION 3.20)
if(NOT ROS2_ZEPHYR_DIR OR NOT BENCH_PEER_IP)
  message(FATAL_ERROR "Set ROS2_ZEPHYR_DIR and BENCH_PEER_IP")
endif()
include("${ROS2_ZEPHYR_DIR}/cmake/deployment.cmake")
ros2_zephyr_compile_deployment("${CMAKE_CURRENT_LIST_DIR}/deployment.json")
list(APPEND ZEPHYR_EXTRA_MODULES "${ROS2_ZEPHYR_DIR}")
list(APPEND EXTRA_CONF_FILE "${CMAKE_CURRENT_LIST_DIR}/../common/network.conf" "${CMAKE_CURRENT_LIST_DIR}/stacks.conf")
set(ROS2_ZEPHYR_CYCLONEDDS_URI
  "<CycloneDDS><Domain><General><AllowMulticast>false</AllowMulticast><MaxMessageSize>1400B</MaxMessageSize></General><Sizing><ReceiveBufferSize>8KiB</ReceiveBufferSize><ReceiveBufferChunkSize>4KiB</ReceiveBufferChunkSize></Sizing><Discovery><ParticipantIndex>0</ParticipantIndex><MaxAutoParticipantIndex>1</MaxAutoParticipantIndex><Peers><Peer Address='${BENCH_PEER_IP}'/></Peers></Discovery><Internal><MultipleReceiveThreads>false</MultipleReceiveThreads></Internal></Domain></CycloneDDS>"
  CACHE STRING "Declared direct-DDS profile" FORCE)
set(ROS2_ZEPHYR_EXTRA_PACKAGES bench_interfaces)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(bench_ros2_zephyr C CXX)
# Stage the common message package through the existing colcon source workspace.
# The dependency build already discovers all packages under src; no library fork.
ExternalProject_Get_Property(ros2_zephyr_runtime BINARY_DIR)
file(MAKE_DIRECTORY "${BINARY_DIR}/src/local")
file(CREATE_LINK "${CMAKE_CURRENT_LIST_DIR}/../../interfaces/bench_interfaces"
  "${BINARY_DIR}/src/local/bench_interfaces" SYMBOLIC)
target_include_directories(app PRIVATE "${BINARY_DIR}/install/include/bench_interfaces")
target_compile_definitions(app PRIVATE __STDC_WANT_LIB_EXT1__=1)
target_sources(app PRIVATE src/main.c src/vendor_stack.c ../common/diagnostics.c)
zephyr_ld_options(-Wl,--wrap=config_get_wifi_task_stack_size)
ros2_zephyr_add_generated_deployment(app)
include(../common/network.cmake)
