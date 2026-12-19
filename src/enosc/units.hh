#pragma once

#include "parameters.hh"
#include "numtypes.hh"
#include "data.hh"
#include "math.hh"

// Runtime sample rate for MPC host compatibility (44.1 / 48 / 96 kHz).
inline float g_enosc_sample_rate = 48000.0f;

struct Freq : private Float {

  static f semitones_to_ratio(f p) {
    return Math::fast_exp2(p / 12_f);
  }

  explicit Freq(f x) : Float(x / f(g_enosc_sample_rate)) {};
  static Freq of_pitch(f p) {
    return Freq(semitones_to_ratio(p - 69._f) * 440_f);
  }

  constexpr Float const repr() const { return *this; }
  u0_32 to_increment() const { return u0_32(this->repr()); }
};

inline Freq operator "" _Hz(long double x) { return Freq(f(x)); }
