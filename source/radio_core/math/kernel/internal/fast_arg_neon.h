// Copyright (c) 2023 radio core authors
//
// SPDX-License-Identifier: MIT

// Specialization of FastArg() kernels for Arm Neon platforms.

#pragma once

#include "radio_core/base/build_config.h"

#if ISA_CPU_ARM_NEON

#  include <cassert>
#  include <span>

#  include "radio_core/base/half.h"
#  include "radio_core/math/complex4.h"
#  include "radio_core/math/float4.h"
#  include "radio_core/math/math.h"

#  if RADIO_CORE_HAVE_HALF
#    include "radio_core/math/half4.h"
#    include "radio_core/math/half8.h"
#    include "radio_core/math/half_complex4.h"
#    include "radio_core/math/half_complex8.h"
#  endif

namespace radio_core::kernel::fast_arg_internal {

template <class Real, bool SpecializationMarker>
struct Kernel;

template <>
struct Kernel<float, true> {
  static inline auto Execute(const std::span<const Complex>& samples,
                             const std::span<float>& arg) -> std::span<float> {
    assert(samples.size() <= arg.size());

    const size_t num_samples = samples.size();

    const Complex* __restrict samples_ptr = samples.data();
    float* __restrict arg_ptr = arg.data();

    const Complex* samples_begin = samples_ptr;
    const Complex* samples_end = samples_ptr + num_samples;

    // Handle 16 elements at a time.
    // Accumulate into multiple registers, which more fully utilizes the
    // available resources.
    {
      const size_t num_samples_aligned = num_samples & ~size_t(15);
      const Complex* aligned_samples_end = samples_begin + num_samples_aligned;

      while (samples_ptr < aligned_samples_end) {
        // TODO(sergey): Investigate prefetching.

        const Complex4 samples0(samples_ptr);
        const Complex4 samples1(samples_ptr + 4);
        const Complex4 samples2(samples_ptr + 8);
        const Complex4 samples3(samples_ptr + 12);

        const Float4 abs0 = FastArg(samples0);
        const Float4 abs1 = FastArg(samples1);
        const Float4 abs2 = FastArg(samples2);
        const Float4 abs3 = FastArg(samples3);

        abs0.Store(arg_ptr);
        abs1.Store(arg_ptr + 4);
        abs2.Store(arg_ptr + 8);
        abs3.Store(arg_ptr + 12);

        samples_ptr += 16;
        arg_ptr += 16;
      }
    }

    // Handle up to 15 elements 4 elements at a time.
    {
      const size_t num_samples_aligned = num_samples & ~size_t(3);
      const Complex* aligned_samples_end = samples_begin + num_samples_aligned;

      while (samples_ptr < aligned_samples_end) {
        const Complex4 samples4(samples_ptr);
        const Float4 abs4 = FastArg(samples4);

        abs4.Store(arg_ptr);

        samples_ptr += 4;
        arg_ptr += 4;
      }
    }

    // Handle up to 3 remaining elements.
    while (samples_ptr < samples_end) {
      *arg_ptr = FastArg(*samples_ptr);

      ++samples_ptr;
      ++arg_ptr;
    }

    return arg.subspan(0, num_samples);
  }
};

#  if RADIO_CORE_HAVE_HALF

template <>
struct Kernel<Half, true> {
  static inline auto Execute(const std::span<const HalfComplex>& samples,
                             const std::span<Half>& arg) -> std::span<Half> {
    assert(samples.size() <= arg.size());

    const size_t num_samples = samples.size();

    const HalfComplex* __restrict samples_ptr = samples.data();
    Half* __restrict arg_ptr = arg.data();

    const HalfComplex* samples_begin = samples_ptr;
    const HalfComplex* samples_end = samples_ptr + num_samples;

    // Handle 8 elements at a time.
    {
      const size_t num_samples_aligned = num_samples & ~size_t(7);
      const HalfComplex* aligned_samples_end =
          samples_begin + num_samples_aligned;

      while (samples_ptr < aligned_samples_end) {
        // TODO(sergey): Investigate prefetching.

        const HalfComplex8 samples8(samples_ptr);
        const Half8 abs8 = FastArg(samples8);

        abs8.Store(arg_ptr);

        samples_ptr += 8;
        arg_ptr += 8;
      }
    }

    // Handle the remaining tail.
    while (samples_ptr < samples_end) {
      *arg_ptr = FastArg(*samples_ptr);

      ++samples_ptr;
      ++arg_ptr;
    }

    return arg.subspan(0, num_samples);
  }
};

#  endif  // RADIO_CORE_HAVE_HALF

}  // namespace radio_core::kernel::fast_arg_internal

#endif  // ISA_CPU_ARM_NEON
