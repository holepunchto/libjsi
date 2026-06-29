#include <assert.h>

#include "../include/jsi.h"
#include "helpers.h"

int
main() {
  jsi_platform_t platform;

  jsi_env_t env(platform);

  jsi_runtime_t runtime(env);

  jsi::Scope scope(runtime);

  auto a = jsi::PropNameID::forAscii(runtime, "hello", 5);

  auto b = std::move(a);
  assert(b.utf8(runtime) == "hello");

  auto c = jsi::PropNameID::forAscii(runtime, "world");
  assert(c.utf8(runtime) == "world");

  auto d = jsi::PropNameID(runtime, c);
  assert(jsi::PropNameID::compare(runtime, c, d));
}
