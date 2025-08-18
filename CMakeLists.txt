cmake_minimum_required(VERSION 3.28)
project(multi_demo_auto)

set(CMAKE_CXX_STANDARD 20)

# 查找 protobuf - 使用更现代的方式
find_package(Protobuf CONFIG QUIET)
if(NOT Protobuf_FOUND)
    find_package(Protobuf REQUIRED)
endif()

# 显示 protobuf 信息
if(Protobuf_FOUND)
    message(STATUS "Protobuf found: ${Protobuf_VERSION}")
    message(STATUS "Protobuf compiler: ${Protobuf_PROTOC_EXECUTABLE}")
    message(STATUS "Protobuf libraries: ${Protobuf_LIBRARIES}")
else()
    message(WARNING "Protobuf not found, ProtobufDemo will be skipped")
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
    else()
        add_executable(${TARGET_NAME} ${MAIN_FILE})
    endif()
endforeach()
