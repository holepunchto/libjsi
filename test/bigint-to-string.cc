#include <assert.h>

#include "../include/jsi.h"
#include "helpers.h"

int
main() {
  jsi_platform_t platform;

  jsi_env_t env(platform);

  jsi_runtime_t runtime(env);

  jsi::Scope scope(runtime);

  auto bigint = jsi::BigInt::fromInt64(runtime, 123456);

  assert(bigint.toString(runtime).utf8(runtime) == "123456");
}
