// Copyright (c) 2023 radio core authors
//
// SPDX-License-Identifier: MIT

// Specialization of Abs() kernels for Arm Neon platforms.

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

namespace radio_core::kernel::abs_internal {

template <class T, bool SpecializationMarker>
struct Kernel;

// Specialization for Abs<Complex, float>
template <>
struct Kernel<Complex, Complex4::kIsVectorized> {
  static inline auto Execute(const std::span<const Complex>& samples,
                             const std::span<float>& absolute_values)
      -> std::span<float> {
    assert(samples.size() <= absolute_values.size());

    const size_t num_samples = samples.size();

    const Complex* __restrict samples_ptr = samples.data();
    float* __restrict absolute_values_ptr = absolute_values.data();

    const Complex* samples_begin = samples_ptr;
    const Complex* samples_end = samples_ptr + num_samples;

    // Handle 16 elements at a time.
    {
      const size_t num_samples_aligned = num_samples & ~size_t(15);
      const Complex* aligned_samples_end = samples_begin + num_samples_aligned;

      while (samples_ptr < aligned_samples_end) {
        // TODO(sergey): Investigate prefetching.

        const Complex4 samples4_1(samples_ptr);
        const Complex4 samples4_2(samples_ptr + 4);
        const Complex4 samples4_3(samples_ptr + 8);
        const Complex4 samples4_4(samples_ptr + 12);

        const Float4 abs4_1 = Abs(samples4_1);
        const Float4 abs4_2 = Abs(samples4_2);
        const Float4 abs4_3 = Abs(samples4_3);
        const Float4 abs4_4 = Abs(samples4_4);

        abs4_1.Store(absolute_values_ptr);
        abs4_2.Store(absolute_values_ptr + 4);
        abs4_3.Store(absolute_values_ptr + 8);
        abs4_4.Store(absolute_values_ptr + 12);

        samples_ptr += 16;
        absolute_values_ptr += 16;
      }
    }

    // Handle up to 15 remaining elements, 4 at a time.
    {
      const size_t num_samples_aligned = num_samples & ~size_t(3);
      const Complex* aligned_samples_end = samples_begin + num_samples_aligned;

      while (samples_ptr < aligned_samples_end) {
        const Complex4 samples4(samples_ptr);
        const Float4 abs4 = Abs(samples4);

        abs4.Store(absolute_values_ptr);

        samples_ptr += 4;
        absolute_values_ptr += 4;
      }
    }

    // Handle up to 3 remaining elements.
    while (samples_ptr < samples_end) {
      *absolute_values_ptr = Abs(*samples_ptr);

      ++samples_ptr;
      ++absolute_values_ptr;
    }

    return absolute_values.subspan(0, num_samples);
  }
};

#  if RADIO_CORE_HAVE_HALF

// Specialization for Abs<HalfComplex, float>
template <>
struct Kernel<HalfComplex, HalfComplex8::kIsVectorized> {
  static inline auto Execute(const std::span<const HalfComplex>& samples,
                             const std::span<Half>& absolute_values)
      -> std::span<Half> {
    assert(samples.size() <= absolute_values.size());

    const size_t num_samples = samples.size();

    // TODO(sergey): Investigate performance on 32bit ARM CPU.
    // Those CPUs do not have vsqrt_f16/vsqrtq_f16 which could lead to a
    // different performance gain than what is seen on 64bit ARM CPU.
#    if ARCH_CPU_64_BITS
    const HalfComplex* __restrict samples_ptr = samples.data();
    Half* __restrict absolute_values_ptr = absolute_values.data();

    const HalfComplex* samples_begin = samples_ptr;
    const HalfComplex* samples_end = samples_ptr + num_samples;

    // Handle 32 elements at a time.
    {
      const size_t num_samples_aligned = num_samples & ~size_t(31);
      const HalfComplex* aligned_samples_end =
          samples_begin + num_samples_aligned;

      while (samples_ptr < aligned_samples_end) {
        // TODO(sergey): Investigate prefetching.

        const HalfComplex8 samples8_1(samples_ptr);
        const HalfComplex8 samples8_2(samples_ptr + 8);
        const HalfComplex8 samples8_3(samples_ptr + 16);
        const HalfComplex8 samples8_4(samples_ptr + 24);

        const Half8 abs8_1 = Abs(samples8_1);
        const Half8 abs8_2 = Abs(samples8_2);
        const Half8 abs8_3 = Abs(samples8_3);
        const Half8 abs8_4 = Abs(samples8_4);

        abs8_1.Store(absolute_values_ptr);
        abs8_2.Store(absolute_values_ptr + 8);
        abs8_3.Store(absolute_values_ptr + 16);
        abs8_4.Store(absolute_values_ptr + 24);

        samples_ptr += 32;
        absolute_values_ptr += 32;
      }
    }

    // Handle up to 31 remaining elements, 8 at a time.
    {
      const size_t num_samples_aligned = num_samples & ~size_t(7);
      const HalfComplex* aligned_samples_end =
          samples_begin + num_samples_aligned;

      while (samples_ptr < aligned_samples_end) {
        const HalfComplex8 samples8(samples_ptr);
        const Half8 abs8 = Abs(samples8);

        abs8.Store(absolute_values_ptr);

        samples_ptr += 8;
        absolute_values_ptr += 8;
      }
    }

    // Handle up to 7 remaining elements.
    while (samples_ptr < samples_end) {
      *absolute_values_ptr = Abs(*samples_ptr);

      ++samples_ptr;
      ++absolute_values_ptr;
    }
#    else
    for (size_t i = 0; i < num_samples; ++i) {
      absolute_values[i] = Abs(samples[i]);
    }
#    endif

    return absolute_values.subspan(0, num_samples);
  }
};

#  endif  // RADIO_CORE_HAVE_HALF

}  // namespace radio_core::kernel::abs_internal

#endif  // ISA_CPU_ARM_NEON
