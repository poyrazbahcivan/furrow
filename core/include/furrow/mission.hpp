// Mission container shared by the planner (ops app / WASM), the mower firmware and the simulator.
// Binary format "FRWM" v1, little-endian, CRC-32 (zlib) trailer:
//   u32 magic 'FRWM' | u16 version | u16 flags | f64 lat0, lon0, h0 (local ENU origin)
//   u32 nPoints | u16 nRings (ring 0 = keep-in fence outer, others = holes) | u16 reserved
//   nRings x u16 vertex count
//   nPoints x {f32 e, n, heading, curvature | u16 speed mm/s | u8 flags | u8 0}
//   all fence vertices x {f32 e, n}
//   u32 crc32 of everything before it
// float32 positions keep < 0.1 mm resolution within 2 km of the origin, far below RTK noise.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "furrow/geodesy.hpp"
#include "furrow/geometry.hpp"
#include "furrow/path.hpp"

namespace furrow {

struct Mission {
  Geodetic origin;
  Path path;
  Region fence;
};

uint32_t crc32(const uint8_t* data, size_t n, uint32_t crc = 0);
std::vector<uint8_t> encodeMission(const Mission& m);
// Validates magic, version, sizes, CRC, finite values and fence geometry. On failure returns false
// and leaves a reason in *err.
bool decodeMission(const uint8_t* data, size_t n, Mission& out, std::string* err = nullptr);

}  // namespace furrow
