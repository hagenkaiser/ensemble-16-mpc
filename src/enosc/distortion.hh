#pragma once

#include "dsp.hh"
#include "dynamic_data.hh"
#include "bitfield.hh"

namespace Distortion {

  template<WarpMode> inline f warp(s1_15, f);
  template<TwistMode> inline u0_32 twist(u0_32, f);

  template<>
  inline u0_32 twist<FEEDBACK>(u0_32 phase, f amount) {
    return phase;
  }

  template<>
  inline u0_32 twist<PULSAR>(u0_32 phase, f amount) {
    // amount: 1..64
    float a = amount.repr();
    if (!(a >= 1.0f)) a = 1.0f;
    else if (a > 64.0f) a = 64.0f;
    u7_9 p = u7_9(f(a));
    return u0_32::wrap((u0_16::narrow(phase) * p).min(1._u7_25));
  }

  template<>
  inline u0_32 twist<CRUSH>(u0_32 phase, f amount) {
    float a = amount.repr();
    if (!(a >= 0.0f)) a = 0.0f;
    else if (a > 1.0f) a = 1.0f;
    u0_16 am = u0_16(f(a));
    Bitfield<32> x {phase};
    x ^= Bitfield<32>(u0_16::narrow(phase)*am);
    x ^= Bitfield<32>(0.25_u0_16 * am);
    return u0_32::of_repr(x.repr());
  }

  template<>
  inline f warp<FOLD>(s1_15 x, f amount) {
    if (!(amount.repr() > 0.005f))
      return(f::inclusive(x));
    if (amount.repr() > 1.0f)
      amount = 1_f;
    s1_31 sample = x * s1_15(amount);
    u0_32 phase = sample.to_unsigned_scale();
    f res = DynamicData::fold.interpolateDiff<f>(phase);
    res *= DynamicData::fold_max.interpolate(amount);
    return res;
  }

  template<>
  inline f warp<CHEBY>(s1_15 x, f amount) {
    float a = amount.repr();
    if (!(a >= 0.0f)) a = 0.0f;
    u0_32 phase = u0_32(x.to_unsigned_scale());
    if (a >= 1.0f)
      return DynamicData::cheby[DynamicData::cheby.size() - 1].interpolate(phase);
    constexpr f const fact = f(DynamicData::cheby.size() - 2);
    f scaled = f(a) * fact;
    auto [idx, frac] = scaled.integral_fractional();
    const int maxIdx = DynamicData::cheby.size() - 2;
    if (idx < 0) idx = 0;
    else if (idx > maxIdx) idx = maxIdx;
    f s1 = DynamicData::cheby[idx].interpolate(phase);
    f s2 = DynamicData::cheby[idx+1].interpolate(phase);
    return Signal::crossfade(s1, s2, frac);
  }

  template<>
  inline f warp<SEGMENT>(s1_15 x, f amount) {
    float a = amount.repr();
    if (!(a >= 0.0f)) a = 0.0f;
    u0_32 phase = u0_32(x.to_unsigned_scale());
    if (a >= 1.0f)
      return DynamicData::triangles[DynamicData::triangles.size() - 1].interpolate(phase);
    constexpr f const fact = f(DynamicData::triangles.size() - 1);
    f scaled = f(a) * fact;
    auto [idx, frac] = scaled.integral_fractional();
    const int maxIdx = DynamicData::triangles.size() - 2;
    if (idx < 0) idx = 0;
    else if (idx > maxIdx) idx = maxIdx;
    f s1 = DynamicData::triangles[idx].interpolate(phase);
    f s2 = DynamicData::triangles[idx+1].interpolate(phase);
    return Signal::crossfade(s1, s2, frac);
  }
};

namespace Antialias {

  // simple linear piecewise function: 0->1, 0.25->1, 0.5->0
  static f freq(f freq, f fade) {
    return fade * (1_f - 4_f * freq * freq).max(0_f);
  }

  static f modulation(f freq, f mod) {
    return mod * (1_f - 2_f * freq).max(0_f).square();
  }

  template<TwistMode> f twist(f freq, f amount);
  template<WarpMode> f warp(f freq, f amount);

  template<> f twist<FEEDBACK>(f freq, f amount) {
    return amount * (1_f - 2_f * freq).max(0_f).square();
  }

  template<> f twist<PULSAR>(f freq, f amount) {
    return (amount - 1_f) * (1_f - 2_f * freq).max(0_f).square().square().square().square() + 1_f;
  }

  template<> f twist<CRUSH>(f freq, f amount) {
    return amount; // no antialiasing here
  }

  template<> f warp<FOLD>(f freq, f amount) {
    return (amount * (1_f - 8_f * freq).max(0_f).square().square()).max(0.004_f);
  }

  template<> f warp<CHEBY>(f freq, f amount) {
    return amount * (1_f - 6_f * freq).max(0_f);
  }

  template<> f warp<SEGMENT>(f freq, f amount) {
    return amount * (1_f - 4_f * freq).cube().max(0_f);
  }
};
