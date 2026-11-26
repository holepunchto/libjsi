add_library(jsi_test_runtime OBJECT jsi/jsi.cc)

target_link_libraries(
  jsi_test_runtime
  PUBLIC
    jsi::headers
)

add_test_executables(
  bigint-to-string.cc
  host-function.cc
  host-function-throw.cc
  host-object.cc
  host-object-throw.cc
  prepared-script.cc
  prop-name.cc
  symbol-to-string.cc
  LINK
    jsi_test_runtime
    js::<TYPE>
)
