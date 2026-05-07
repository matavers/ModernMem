add_executable(test1 ${CMAKE_CURRENT_SOURCE_DIR}/test1.cpp)
target_link_directories(test1 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../include)
target_link_libraries(test1 PUBLIC core)