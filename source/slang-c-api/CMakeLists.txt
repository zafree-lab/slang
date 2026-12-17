# Full C-ABI + C++ RAII Universal Engine Bridge for Slang

option(SLANG_ENABLE_C_API "Build the slang-c-api universal engine bridge library" ON)
option(SLANG_ENABLE_C_API_TESTS "Build the slang-c-api C and C++ tests" ON)

if(SLANG_ENABLE_C_API)
    if(SLANG_LIB_TYPE STREQUAL "STATIC")
        add_library(slang-c-api STATIC slang-c-api.cpp)
        target_compile_definitions(slang-c-api PUBLIC SLANG_C_API_STATIC)
    else()
        add_library(slang-c-api SHARED slang-c-api.cpp)
    endif()

    target_compile_features(slang-c-api PRIVATE cxx_std_17)
    target_include_directories(
        slang-c-api
        PUBLIC
            $<BUILD_INTERFACE:${slang_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_link_libraries(slang-c-api PRIVATE slang)

    # Place output alongside slang-compiler so DLLs resolve cleanly at runtime
    set_target_properties(
        slang-c-api
        PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/bin"
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/lib"
            ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/lib"
    )

    if(SLANG_ENABLE_C_API_TESTS)
        add_executable(test-slang-c tests/test_slang_c.c)
        target_link_libraries(test-slang-c PRIVATE slang-c-api)
        set_target_properties(
            test-slang-c
            PROPERTIES
                C_STANDARD 11
                C_STANDARD_REQUIRED ON
                RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/bin"
        )

        add_executable(test-slang-cpp tests/test_slang_cpp.cpp)
        target_link_libraries(test-slang-cpp PRIVATE slang-c-api)
        set_target_properties(
            test-slang-cpp
            PROPERTIES
                CXX_STANDARD 17
                CXX_STANDARD_REQUIRED ON
                RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>/bin"
        )
    endif()
endif()
