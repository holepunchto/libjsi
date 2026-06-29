#pragma once

#include <assert.h>
#include <js.h>
#include <uv.h>

#include "../include/jsi.h"

struct jsi_platform_t {
  uv_loop_t *loop;
  js_platform_t *platform;

  jsi_platform_t(const js_platform_options_t *options = nullptr) {
    int e;

    loop = uv_default_loop();

    e = js_create_platform(loop, options, &platform);
    assert(e == 0);
  }

  jsi_platform_t(const jsi_platform_t &) = delete;

  ~jsi_platform_t() {
    int e;

    e = js_destroy_platform(platform);
    assert(e == 0);

    e = uv_run(loop, UV_RUN_DEFAULT);
    assert(e == 0);
  }

  jsi_platform_t &
  operator=(const jsi_platform_t &) = delete;

  operator js_platform_t *() const {
    return platform;
  }
};

struct jsi_env_t {
  uv_loop_t *loop;
  js_env_t *env;

  jsi_env_t(jsi_platform_t &platform)
      : loop(platform.loop) {
    int e;

    e = js_create_env(loop, platform, nullptr, &env);
    assert(e == 0);
  }

  jsi_env_t(const jsi_env_t &) = delete;

  ~jsi_env_t() {
    int e;

    e = js_destroy_env(env);
    assert(e == 0);
  }

  jsi_env_t &
  operator=(const jsi_env_t &) = delete;

  operator js_env_t *() const {
    return env;
  }
};
