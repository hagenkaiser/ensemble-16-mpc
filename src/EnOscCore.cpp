// EnOscCore.cpp - Single translation unit compiling the vendored 4ms/enosc DSP core.
//
// Ensemble Oscillator source code is Copyright (c) 2020, Matthias Puech and Dan Green
// (BSD 2-Clause License, see src/enosc/LICENSE-4ms-enosc.txt).

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wall"
#pragma clang diagnostic ignored "-Wextra"
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wdeprecated-literal-operator"
#pragma clang diagnostic ignored "-Wimplicit-const-int-float-conversion"
#pragma clang diagnostic ignored "-Wshift-negative-value"

#include "enosc/dsp.cc"
#include "enosc/math.cc"
#include "enosc/numtypes.cc"
#include "enosc/dynamic_data.cc"

#pragma clang diagnostic pop
