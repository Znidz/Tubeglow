#pragma once
#include <cstdio>
#define ANDROID_LOG_WARN 5
#define __android_log_print(p,t,...) (std::printf(__VA_ARGS__),std::puts(""))
