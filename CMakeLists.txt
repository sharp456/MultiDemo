cmake_minimum_required(VERSION 3.28)
project(multi_demo_auto)

set(CMAKE_CXX_STANDARD 20)

# 查找 protobuf - 使用更现代的方式
find_package(Protobuf CONFIG QUIET)
if(NOT Protobuf_FOUND)
    find_package(Protobuf QUIET)
endif()

# 显示 protobuf 信息
if(Protobuf_FOUND)
    message(STATUS "Protobuf found: ${Protobuf_VERSION}")
    message(STATUS "Protobuf compiler: ${Protobuf_PROTOC_EXECUTABLE}")
    message(STATUS "Protobuf libraries: ${Protobuf_LIBRARIES}")
else()
    message(WARNING "Protobuf not found, ProtobufDemo will be skipped")
endif()

# 查找libevent库 - 使用更兼容的方式
find_library(LIBEVENT_CORE_LIB event_core HINTS /usr/lib /usr/local/lib /usr/lib/x86_64-linux-gnu)
find_library(LIBEVENT_EXTRA_LIB event_extra HINTS /usr/lib /usr/local/lib /usr/lib/x86_64-linux-gnu)
find_library(LIBEVENT_LIB event HINTS /usr/lib /usr/local/lib /usr/lib/x86_64-linux-gnu)
find_path(LIBEVENT_INCLUDE_DIR event2/event.h HINTS /usr/include /usr/local/include)

# 设置libevent相关变量
if(LIBEVENT_CORE_LIB AND LIBEVENT_EXTRA_LIB AND LIBEVENT_INCLUDE_DIR)
    set(LIBEVENT_FOUND TRUE)
    set(LIBEVENT_LIBRARIES ${LIBEVENT_CORE_LIB} ${LIBEVENT_EXTRA_LIB})
    set(LIBEVENT_INCLUDE_DIRS ${LIBEVENT_INCLUDE_DIR})
    message(STATUS "Libevent found: ${LIBEVENT_LIBRARIES}")
    message(STATUS "Libevent include dir: ${LIBEVENT_INCLUDE_DIRS}")
elseif(LIBEVENT_LIB AND LIBEVENT_INCLUDE_DIR)
    set(LIBEVENT_FOUND TRUE)
    set(LIBEVENT_LIBRARIES ${LIBEVENT_LIB})
    set(LIBEVENT_INCLUDE_DIRS ${LIBEVENT_INCLUDE_DIR})
    message(STATUS "Libevent found (single lib): ${LIBEVENT_LIBRARIES}")
    message(STATUS "Libevent include dir: ${LIBEVENT_INCLUDE_DIRS}")
else()
    set(LIBEVENT_FOUND FALSE)
    message(WARNING "Libevent not found, LibeventDemo will be skipped")
endif()

# 扫描所有子目录下的 main.cpp
file(GLOB_RECURSE DEMO_MAIN_FILES
        RELATIVE ${CMAKE_SOURCE_DIR}
        */main.cpp
)

# 扫描所有子目录下包含main函数的.cpp文件（排除已经找到的main.cpp）
file(GLOB_RECURSE OTHER_CPP_FILES
        RELATIVE ${CMAKE_SOURCE_DIR}
        */*.cpp
)

# 过滤掉已经包含在DEMO_MAIN_FILES中的文件
foreach(CPP_FILE ${OTHER_CPP_FILES})
    if(NOT ${CPP_FILE} IN_LIST DEMO_MAIN_FILES)
        # 检查文件是否包含main函数
        file(READ ${CMAKE_SOURCE_DIR}/${CPP_FILE} FILE_CONTENT)
        string(FIND "${FILE_CONTENT}" "int main(" MAIN_POS)
        if(NOT ${MAIN_POS} EQUAL -1)
            list(APPEND DEMO_MAIN_FILES ${CPP_FILE})
        endif()
    endif()
endforeach()

foreach(MAIN_FILE ${DEMO_MAIN_FILES})
    # 获取文件所在目录名和文件名作为 target 名
    get_filename_component(DEMO_DIR ${MAIN_FILE} DIRECTORY)
    get_filename_component(FILE_NAME_WE ${MAIN_FILE} NAME_WE)

    # 创建唯一的目标名：目录名_文件名
    string(REPLACE "/" "_" DIR_NAME ${DEMO_DIR})
    set(TARGET_NAME "${DIR_NAME}_${FILE_NAME_WE}")

    message(STATUS "发现 demo: ${TARGET_NAME} (${MAIN_FILE})")

    # 特殊处理 ProtobufDemo
    if(${DEMO_DIR} STREQUAL "ProtobufDemo")
        if(Protobuf_FOUND)
            # 定义 proto 文件和输出文件
            set(PROTO_FILE ${CMAKE_SOURCE_DIR}/${DEMO_DIR}/addressbook.proto)
            set(PROTO_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/${DEMO_DIR})
            set(PROTO_SRC ${PROTO_OUTPUT_DIR}/addressbook.pb.cc)
            set(PROTO_HDR ${PROTO_OUTPUT_DIR}/addressbook.pb.h)

            # 创建输出目录
            file(MAKE_DIRECTORY ${PROTO_OUTPUT_DIR})

            # 使用 protobuf_generate_cpp 宏（如果可用）或自定义命令
            if(COMMAND protobuf_generate_cpp)
                protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILE})
                # 创建可执行文件
                add_executable(${TARGET_NAME} ${MAIN_FILE} ${PROTO_SRCS} ${PROTO_HDRS})
                # 包含目录
                target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
            else()
                # 添加自定义命令生成 protobuf 文件
                add_custom_command(
                    OUTPUT ${PROTO_SRC} ${PROTO_HDR}
                    COMMAND ${Protobuf_PROTOC_EXECUTABLE}
                    ARGS --cpp_out=${PROTO_OUTPUT_DIR}
                         --proto_path=${CMAKE_SOURCE_DIR}/${DEMO_DIR}
                         ${PROTO_FILE}
                    DEPENDS ${PROTO_FILE}
                    COMMENT "Generating C++ code from ${PROTO_FILE}"
                    VERBATIM
                )

                # 创建可执行文件，包含生成的 protobuf 源文件
                add_executable(${TARGET_NAME} ${MAIN_FILE} ${PROTO_SRC} ${PROTO_HDR})

                # 添加包含目录
                target_include_directories(${TARGET_NAME} PRIVATE ${PROTO_OUTPUT_DIR})
            endif()

            # 链接 protobuf 库
            if(TARGET protobuf::protobuf)
                target_link_libraries(${TARGET_NAME} protobuf::protobuf)
            else()
                target_link_libraries(${TARGET_NAME} ${Protobuf_LIBRARIES})
                target_include_directories(${TARGET_NAME} PRIVATE ${Protobuf_INCLUDE_DIRS})
            endif()

            message(STATUS "ProtobufDemo configured successfully")
        else()
            message(WARNING "Skipping ProtobufDemo - Protobuf not found")
        endif()
    # 特殊处理 LibeventDemo
    elseif(${DEMO_DIR} STREQUAL "LibeventDemo")
        if(LIBEVENT_FOUND)
            add_executable(${TARGET_NAME} ${MAIN_FILE})
            # 链接libevent库
            target_link_libraries(${TARGET_NAME} ${LIBEVENT_LIBRARIES})
            target_include_directories(${TARGET_NAME} PRIVATE ${LIBEVENT_INCLUDE_DIRS})
            message(STATUS "LibeventDemo configured successfully")
        else()
            message(WARNING "Skipping LibeventDemo - Libevent not found")
        endif()
    else()
        add_executable(${TARGET_NAME} ${MAIN_FILE})
    endif()
endforeach()

# 手动添加其他目标（避免重复）
# ActorDemo
if(NOT TARGET ActorDemo_Actor)
    add_executable(ActorDemo_Actor ActorDemo/Actor.cpp)
endif()

# ConsistentHash
if(NOT TARGET ConsistentHash_main)
    add_executable(ConsistentHash_main ConsistentHash/main.cpp)
endif()

# DAGscheduler
if(NOT TARGET DAGscheduler_dag_scheduler)
    add_executable(DAGscheduler_dag_scheduler DAGscheduler/dag_scheduler.cpp)
endif()

# EpollDemo
if(NOT TARGET EpollDemo_epoll)
    add_executable(EpollDemo_epoll EpollDemo/epoll.cpp)
endif()

# httpDemo
if(NOT TARGET httpDemo_demo_server)
    add_executable(httpDemo_demo_server httpDemo/demo_server.cpp)
endif()
if(NOT TARGET httpDemo_demo_client)
    add_executable(httpDemo_demo_client httpDemo/demo_client.cpp)
endif()

# LockFreeQueue
if(NOT TARGET LockFreeQueue_LockFreeQueue)
    if(EXISTS ${CMAKE_SOURCE_DIR}/LockFreeQueue/LockFreeQueue.cpp)
        add_executable(LockFreeQueue_LockFreeQueue LockFreeQueue/LockFreeQueue.cpp)
    endif()
endif()
if(NOT TARGET LockFreeQueue_MPMCLockFreeQueue)
    add_executable(LockFreeQueue_MPMCLockFreeQueue LockFreeQueue/MPMCLockFreeQueue.cpp)
endif()
if(NOT TARGET LockFreeQueue_SPSCLockFreeQueue)
    add_executable(LockFreeQueue_SPSCLockFreeQueue LockFreeQueue/SPSCLockFreeQueue.cpp)
endif()

# SharePtrDemo
if(NOT TARGET SharePtrDemo_shared_ptr)
    add_executable(SharePtrDemo_shared_ptr SharePtrDemo/shared_ptr.cpp)
endif()

# ThreadPoolDemo
if(NOT TARGET ThreadPoolDemo_main)
    add_executable(ThreadPoolDemo_main ThreadPoolDemo/main.cpp)
endif()

# TokenBucketDemo
if(NOT TARGET TokenBucketDemo_TokenBucket)
    add_executable(TokenBucketDemo_TokenBucket TokenBucketDemo/TokenBucket.cpp)
endif()

# TopologicalSort
if(NOT TARGET TopologicalSort_topo_demo)
    add_executable(TopologicalSort_topo_demo TopologicalSort/topo_demo.cpp)
endif()

# vectorDemo
if(NOT TARGET vectorDemo_vector_demo)
    add_executable(vectorDemo_vector_demo vectorDemo/vector_demo.cpp)
endif()

# socketDemo
if(NOT TARGET socketDemo_server)
    add_executable(socketDemo_server socketDemo/server.cpp)
endif()
if(NOT TARGET socketDemo_client)
    add_executable(socketDemo_client socketDemo/client.cpp)
endif()
