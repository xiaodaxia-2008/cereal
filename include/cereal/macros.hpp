/**
 * @file macros.hpp
 * @brief Preprocessor configuration macros for CBOR-only C++23 cereal.
 */
#pragma once

#ifndef CEREAL_THREAD_SAFE
//! Whether cereal protects global polymorphic/version registries with a
//! std::shared_mutex. Defaults to 1 for safe cross-DLL plugin loading.
#define CEREAL_THREAD_SAFE 1
#endif

#ifndef CEREAL_SIZE_TYPE
//! Fixed-width container size type used in serialization.
#define CEREAL_SIZE_TYPE uint64_t
#endif

#ifndef CEREAL_SERIALIZE_FUNCTION_NAME
#define CEREAL_SERIALIZE_FUNCTION_NAME serialize
#endif

#ifndef CEREAL_LOAD_FUNCTION_NAME
#define CEREAL_LOAD_FUNCTION_NAME load
#endif

#ifndef CEREAL_SAVE_FUNCTION_NAME
#define CEREAL_SAVE_FUNCTION_NAME save
#endif

#ifndef CEREAL_LOAD_MINIMAL_FUNCTION_NAME
#define CEREAL_LOAD_MINIMAL_FUNCTION_NAME load_minimal
#endif

#ifndef CEREAL_SAVE_MINIMAL_FUNCTION_NAME
#define CEREAL_SAVE_MINIMAL_FUNCTION_NAME save_minimal
#endif
