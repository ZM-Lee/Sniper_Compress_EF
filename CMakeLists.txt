cmake_minimum_required(VERSION 3.16)
project(rmcc_sniper_ef VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenVINO REQUIRED)
find_package(Protobuf REQUIRED)
find_path(MOSQUITTO_INCLUDE_DIR mosquitto.h)
find_library(MOSQUITTO_LIBRARY mosquitto)
if(NOT MOSQUITTO_INCLUDE_DIR OR NOT MOSQUITTO_LIBRARY)
    message(FATAL_ERROR "libmosquitto not found")
endif()

set(RMCC_SNIPER_EF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(rmcc_sniper_ef SHARED
    src/compress/eflic_encoder.cpp
    src/compress/rmcc_sniper_ef_encoder.cpp
    src/compress/shm_ring.cpp
)
set_target_properties(rmcc_sniper_ef PROPERTIES OUTPUT_NAME rmcc_sniper_ef)
target_include_directories(rmcc_sniper_ef PUBLIC ${RMCC_SNIPER_EF_ROOT}/include)
target_link_libraries(rmcc_sniper_ef PUBLIC openvino::runtime)
target_compile_definitions(rmcc_sniper_ef PRIVATE
    "RMCC_SNIPER_EF_PROJECT_ROOT=${RMCC_SNIPER_EF_ROOT}")

add_executable(rmcc_sniper_ef_sender
    src/cli/rmcc_sniper_ef_sender.cpp
    src/serial/serial_tx.cpp
    src/mqtt/mqtt_sender.cpp
    src/mqtt/rmcc.pb.cpp
)
target_include_directories(rmcc_sniper_ef_sender PRIVATE
    ${RMCC_SNIPER_EF_ROOT}/src
    ${RMCC_SNIPER_EF_ROOT}/include
    ${MOSQUITTO_INCLUDE_DIR}
    ${Protobuf_INCLUDE_DIRS}
)
target_link_libraries(rmcc_sniper_ef_sender PRIVATE
    rmcc_sniper_ef ${MOSQUITTO_LIBRARY} protobuf::libprotobuf)

set(DAHENG_ROOT "" CACHE PATH "Daheng Galaxy SDK root")
find_path(DAHENG_INCLUDE_DIR NAMES daheng_camera/driver/GxIAPI.h GxIAPI.h
    PATHS "${RMCC_SNIPER_EF_ROOT}/include" "${DAHENG_ROOT}/include"
          "${DAHENG_ROOT}/inc" "${DAHENG_ROOT}/Galaxy_camera/inc")
find_library(DAHENG_GXIAPI_LIBRARY NAMES gxiapi
    PATHS "${DAHENG_ROOT}/lib" "${DAHENG_ROOT}/lib/x86_64"
          "${DAHENG_ROOT}/Galaxy_camera/lib" /usr/lib /usr/local/lib)
if(DAHENG_INCLUDE_DIR AND DAHENG_GXIAPI_LIBRARY)
    add_executable(rmcc_sniper_ef_camera src/camera/camera_capture.cpp)
    target_include_directories(rmcc_sniper_ef_camera PRIVATE
        ${DAHENG_INCLUDE_DIR} ${RMCC_SNIPER_EF_ROOT}/include)
    target_link_libraries(rmcc_sniper_ef_camera PRIVATE
        rmcc_sniper_ef ${DAHENG_GXIAPI_LIBRARY} pthread)
else()
    message(WARNING "Daheng Galaxy SDK not found; camera target disabled")
endif()

enable_testing()
add_executable(test_eflic_pack src/test/test_eflic_pack.cpp)
target_include_directories(test_eflic_pack PRIVATE ${RMCC_SNIPER_EF_ROOT}/include)
target_link_libraries(test_eflic_pack PRIVATE rmcc_sniper_ef)
target_compile_definitions(test_eflic_pack PRIVATE
    "RMCC_SNIPER_EF_TEST_ROOT=${RMCC_SNIPER_EF_ROOT}")
add_test(NAME eflic_pack COMMAND test_eflic_pack)
