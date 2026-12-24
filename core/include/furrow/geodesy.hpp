// WGS-84 geodetic <-> local East-North-Up about a fixed origin (the RTK base or site datum).
#pragma once

namespace furrow {

struct Geodetic {
  double latDeg = 0, lonDeg = 0, h = 0;
};

class LocalFrame {
 public:
  explicit LocalFrame(const Geodetic& origin);
  // East, North, Up in metres.
  void toEnu(const Geodetic& g, double& e, double& n, double& u) const;
  Geodetic fromEnu(double e, double n, double u) const;
  const Geodetic& origin() const { return origin_; }

 private:
  Geodetic origin_;
  double ox_, oy_, oz_;  // ECEF of origin
  double sl_, cl_, sp_, cp_;
};

void geodeticToEcef(const Geodetic& g, double& x, double& y, double& z);
Geodetic ecefToGeodetic(double x, double y, double z);

}  // namespace furrow
