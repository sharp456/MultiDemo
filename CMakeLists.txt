cmake_minimum_required(VERSION 3.28)
project(multi_demo_auto)

set(CMAKE_CXX_STANDARD 20)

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

    add_executable(${TARGET_NAME} ${MAIN_FILE})
endforeach()
