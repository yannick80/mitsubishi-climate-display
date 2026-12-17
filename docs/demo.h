#pragma once
// Made-up states for the desktop preview (docs/preview.yaml).
#include "esphome/components/mhi_aircon/protocol.h"

namespace demo {

inline mhi::State base() {
  mhi::State s;
  s.s.power = false;
  s.s.mode = mhi::Mode::AUTO;
  s.s.setpoint = 23.0f;
  s.s.fan = 0;
  s.s.vane_ud = 1;
  s.s.vane_lr = 4;
  s.indoor = 25.7f;
  s.outdoor = 10.0f;
  s.energy = 0.0f;
  s.model_raw = s.model = 1;
  return s;
}
inline mhi::State heating() {
  auto s = base();
  s.s.power = true;
  s.s.mode = mhi::Mode::HEAT;
  s.s.setpoint = 21.5f;
  s.s.fan = 2;
  s.indoor = 20.0f;
  s.outdoor = 3.5f;
  s.energy = 1.25f;
  s.compressor = true;
  return s;
}
inline mhi::State cooling() {
  auto s = base();
  s.s.power = true;
  s.s.mode = mhi::Mode::COOL;
  s.s.setpoint = 24.0f;
  s.s.fan = 0;
  s.s.vane_ud = 0;
  s.s.entrust = true;
  s.indoor = 27.2f;
  s.outdoor = 31.0f;
  s.compressor = true;
  return s;
}
inline mhi::State fault() {
  auto s = heating();
  s.error = "E9";
  s.compressor = false;
  return s;
}

}  // namespace demo
