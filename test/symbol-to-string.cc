#include <assert.h>

#include "../include/jsi.h"
#include "helpers.h"

int
main() {
  jsi_platform_t platform;

  jsi_env_t env(platform);

  jsi_runtime_t runtime(env);

  jsi::Scope scope(runtime);

  auto symbol = runtime
                  .evaluateJavaScript(std::make_shared<jsi::StringBuffer>("Symbol('foo')"), "test.js")
                  .asSymbol(runtime);

  assert(symbol.toString(runtime) == "Symbol(foo)");
}
