#pragma once

#if defined(_WIN32)
#if defined(cereal_EXPORTS)
#define CEREAL_EXPORT __declspec(dllexport)
#else
#define CEREAL_EXPORT __declspec(dllimport)
#endif
#else
#define CEREAL_EXPORT __attribute__((visibility("default")))
#endif
