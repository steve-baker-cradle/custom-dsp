// Logarithms and powers of four floats at a time, for modules in this repository.
//
// WebAssembly has no log, exp or pow instructions, and libm's logf / expf / powf are
// scalar, table-driven code that the compiler doesn't vectorise. These work on f32x4
// lanes instead, using only SIMD arithmetic and integer bit operations: a float's
// exponent field gives the whole-number part of log2 (or builds 2^n), and a short
// polynomial does the rest. Any base is then a constant scale, so a base is chosen by
// making a LogBase or PowBase once (e.g. in setParameter), not per sample.
//
// Accuracy is within a few ULP of the exact result (the module tests measure it
// against libm in double precision). The results are always finite: see log and pow.

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <wasm_simd128.h>

namespace dsp::simd
{
    inline constexpr double ln2 = 0.693147180559945309417232121458176568;
    inline constexpr double ln10 = 2.302585092994045684017760364860;

    //==============================================================================
    /** The constants for log_base(x) = ln(m) / ln(base) + e * ln(2) / ln(base),
     *  where x = m * 2^e.
     */
    struct LogBase
    {
        float lnScale;       // 1 / ln(base)
        float exponentScale; // ln(2) / ln(base)

        /** lnBase is ln(base): ln2 for base 2, 1 for e, ln10 for 10. */
        static constexpr LogBase fromLn (double lnBase) noexcept
        {
            return {float (1.0 / lnBase), float (ln2 / lnBase)};
        }
    };

    /** log_base(x) in each lane. Inputs below the smallest normal float (0,
     *  negatives, denormals, -inf) and NaN are treated as the smallest normal
     *  float, and +inf as the largest float, so the result is always finite.
     */
    inline v128_t log (v128_t x, const LogBase& base) noexcept
    {
        // pmax (c, x) is c < x ? x : c, so NaN (which compares false) becomes c too
        x = wasm_f32x4_pmax (wasm_f32x4_splat (0x1p-126f), x);
        x = wasm_f32x4_pmin (wasm_f32x4_splat (0x1.fffffep127f), x);

        // x = m * 2^e with m in [sqrt(1/2), sqrt(2)): offsetting the bits by sqrt(1/2)'s
        // before taking the exponent field moves m into that range, centred on 1
        const auto offset = wasm_i32x4_sub (x, wasm_i32x4_splat (0x3f3504f3));
        const auto e = wasm_i32x4_shr (offset, 23);
        const auto m = wasm_i32x4_sub (x, wasm_i32x4_shl (e, 23));

        // ln(1 + f) for f in [sqrt(1/2) - 1, sqrt(2) - 1] (Cephes logf's polynomial).
        // f = m - 1 is exact.
        const auto f = wasm_f32x4_sub (m, wasm_f32x4_splat (1.0f));
        const auto f2 = wasm_f32x4_mul (f, f);

        auto p = wasm_f32x4_splat (7.0376836292e-2f);
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (-1.1514610310e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (1.1676998740e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (-1.2420140846e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (1.4249322787e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (-1.6668057665e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (2.0000714765e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (-2.4999993993e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, f), wasm_f32x4_splat (3.3333331174e-1f));

        // ln(1 + f) = f - f^2 / 2 + f^3 * p
        auto lnM = wasm_f32x4_mul (wasm_f32x4_mul (p, f), f2);
        lnM = wasm_f32x4_sub (lnM, wasm_f32x4_mul (wasm_f32x4_splat (0.5f), f2));
        lnM = wasm_f32x4_add (f, lnM);

        return wasm_f32x4_add (wasm_f32x4_mul (lnM, wasm_f32x4_splat (base.lnScale)),
                               wasm_f32x4_mul (wasm_f32x4_convert_i32x4 (e), wasm_f32x4_splat (base.exponentScale)));
    }

    //==============================================================================
    /** The constants for base^x = 2^n * e^(r * ln(base)), where n = round(x * log2(base))
     *  and r = x - n / log2(base), so |r * ln(base)| <= ln(2) / 2.
     */
    struct PowBase
    {
        float log2Base;
        float invLog2BaseHigh; // 1 / log2(base), split so that n * high is exact
        float invLog2BaseLow;
        float lnBase;
        float minInput; // the input range that keeps the result a finite, normal float
        float maxInput;

        // The range of x * log2(base): 2^-125.5 is normal, and with n <= 127 the
        // result can't overflow
        static constexpr double minExponent = -125.5;
        static constexpr double maxExponent = 127.49;

        /** lnBase is ln(base): ln2 for base 2, 1 for e, ln10 for 10. */
        static constexpr PowBase fromLn (double lnBase) noexcept
        {
            const auto log2Base = lnBase / ln2;
            const auto invLog2Base = ln2 / lnBase;

            // 12 bits after the point: n has at most 8 bits, so n * high fits a float exactly
            const auto high = double (std::int64_t (invLog2Base * 4096.0)) / 4096.0;

            return {float (log2Base),
                    float (high),
                    float (invLog2Base - high),
                    float (lnBase),
                    float (minExponent / log2Base),
                    float (maxExponent / log2Base)};
        }
    };

    /** base^x in each lane. NaN is treated as 0 (so gives 1), and x is clamped so
     *  that the result is a finite, normal float: from base^(minInput) (about
     *  2^-125.5) to base^(maxInput) (about 2^127.5).
     */
    inline v128_t pow (v128_t x, const PowBase& base) noexcept
    {
        x = wasm_v128_bitselect (x, wasm_f32x4_splat (0.0f), wasm_f32x4_eq (x, x));
        x = wasm_f32x4_pmax (wasm_f32x4_splat (base.minInput), x);
        x = wasm_f32x4_pmin (wasm_f32x4_splat (base.maxInput), x);

        const auto n = wasm_f32x4_nearest (wasm_f32x4_mul (x, wasm_f32x4_splat (base.log2Base)));

        // r = x - n / log2(base), in two steps so the first is exact (Cody-Waite)
        auto r = wasm_f32x4_sub (x, wasm_f32x4_mul (n, wasm_f32x4_splat (base.invLog2BaseHigh)));
        r = wasm_f32x4_sub (r, wasm_f32x4_mul (n, wasm_f32x4_splat (base.invLog2BaseLow)));

        // e^y for |y| <= ln(2) / 2 (Cephes expf's polynomial)
        const auto y = wasm_f32x4_mul (r, wasm_f32x4_splat (base.lnBase));
        const auto y2 = wasm_f32x4_mul (y, y);

        auto p = wasm_f32x4_splat (1.9875691500e-4f);
        p = wasm_f32x4_add (wasm_f32x4_mul (p, y), wasm_f32x4_splat (1.3981999507e-3f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, y), wasm_f32x4_splat (8.3334519073e-3f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, y), wasm_f32x4_splat (4.1665795894e-2f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, y), wasm_f32x4_splat (1.6666665459e-1f));
        p = wasm_f32x4_add (wasm_f32x4_mul (p, y), wasm_f32x4_splat (5.0000001201e-1f));

        const auto expY = wasm_f32x4_add (wasm_f32x4_add (wasm_f32x4_mul (p, y2), y), wasm_f32x4_splat (1.0f));

        // 2^n, built in the exponent field: n is in [-126, 127]
        const auto twoToN = wasm_i32x4_shl (wasm_i32x4_add (wasm_i32x4_trunc_sat_f32x4 (n), wasm_i32x4_splat (127)), 23);

        return wasm_f32x4_mul (expY, twoToN);
    }

    //==============================================================================
    /** Replaces every sample with fn (4 samples as a v128_t), working 4 at a time.
     *  A last group of fewer than 4 goes through a padded copy, so nothing outside
     *  the span is read or written.
     */
    template <typename Fn>
    inline void transform (std::span<float> samples, Fn&& fn) noexcept
    {
        const auto size = samples.size();
        auto* data = samples.data();
        std::size_t i = 0;

        for (; i + 4 <= size; i += 4)
            wasm_v128_store (data + i, fn (wasm_v128_load (data + i)));

        if (i < size)
        {
            alignas (16) float tail[4] {};

            for (std::size_t j = 0; i + j < size; ++j)
                tail[j] = data[i + j];

            wasm_v128_store (tail, fn (wasm_v128_load (tail)));

            for (std::size_t j = 0; i + j < size; ++j)
                data[i + j] = tail[j];
        }
    }
} // namespace dsp::simd
