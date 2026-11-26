cmake_minimum_required(VERSION 4.0)

find_package(cmake-fetch REQUIRED PATHS node_modules/cmake-fetch)
find_package(cmake-prelude REQUIRED PATHS node_modules/cmake-prelude)
find_package(cmake-test REQUIRED PATHS node_modules/cmake-test)

project(jsi LANGUAGES C CXX VERSION 0.0.0)

fetch_package("github:holepunchto/libjs")

add_library_targets(
  jsi
  HEADERS
    include/jsi.h
    src/jsi/instrumentation.h
    src/jsi/jsi-inl.h
    src/jsi/jsi.h
  BASE_DIRS
    include
    src
  FEATURES
    cxx_std_20
  SOURCES
    NONE
  LINK
    js::headers
)

add_test_subdirectory(test)
