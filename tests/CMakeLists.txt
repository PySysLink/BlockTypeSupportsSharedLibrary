include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/release-1.12.1.zip
)
# For Windows: prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

find_package(Eigen3 REQUIRED NO_MODULE)
find_package(fmt REQUIRED)
find_package(spdlog REQUIRED)

# The library that the block of the tests loads
add_library(SharedLibraryTestPlugin SHARED typed_block_plugin.cpp)
target_include_directories(SharedLibraryTestPlugin PRIVATE ${PROJECT_SOURCE_DIR}/src ${PySysLinkBase_INCLUDE_DIRS})
target_link_libraries(SharedLibraryTestPlugin PRIVATE PySysLinkBase::PySysLinkBase)

add_executable(SharedLibraryTests
    SharedLibrary_test.cpp
    ${PROJECT_SOURCE_DIR}/src/BlockFactorySharedLibrary.cpp
    ${PROJECT_SOURCE_DIR}/src/LoggerInstance.cpp
)
target_include_directories(SharedLibraryTests PRIVATE ${PROJECT_SOURCE_DIR}/src ${PySysLinkBase_INCLUDE_DIRS})
target_compile_definitions(SharedLibraryTests PRIVATE TEST_PLUGIN_PATH="$<TARGET_FILE:SharedLibraryTestPlugin>")
target_link_libraries(SharedLibraryTests PRIVATE
    PySysLinkBase::PySysLinkBase gtest_main spdlog::spdlog_header_only Eigen3::Eigen yaml-cpp fmt::fmt ${CMAKE_DL_LIBS})
add_dependencies(SharedLibraryTests SharedLibraryTestPlugin)

include(GoogleTest)
gtest_discover_tests(SharedLibraryTests PROPERTIES TIMEOUT 60)

find_package(Python3 COMPONENTS Interpreter)
execute_process(COMMAND ${Python3_EXECUTABLE} -c "import pytest, pysyslink_toolkit" RESULT_VARIABLE PYTHON_TESTS_ERROR ERROR_QUIET)
if(PYTHON_TESTS_ERROR EQUAL 0)
    # The plugin builds libraries that need this package, so it is installed in the build directory
    set(TEST_INSTALL_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/install")
    add_test(NAME install_package COMMAND ${CMAKE_COMMAND} --install ${PROJECT_BINARY_DIR} --prefix ${TEST_INSTALL_PREFIX})
    set_tests_properties(install_package PROPERTIES FIXTURES_SETUP installed_package)

    add_test(NAME toolkit_plugin COMMAND ${Python3_EXECUTABLE} -m pytest -q -p no:cacheprovider ${CMAKE_CURRENT_SOURCE_DIR})
    list(JOIN CMAKE_PREFIX_PATH ":" TEST_PREFIX_PATH)
    set_tests_properties(toolkit_plugin PROPERTIES
        FIXTURES_REQUIRED installed_package
        ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1;CMAKE_PREFIX_PATH=${TEST_INSTALL_PREFIX}:${TEST_PREFIX_PATH}")
else()
    message(STATUS "The tests of the toolkit plugin will not run, they need the Python packages pytest and pysyslink_toolkit")
endif()
