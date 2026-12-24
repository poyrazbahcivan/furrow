// Minimal fixed-size matrix for small filters. No heap, no exceptions; works on MCUs.
#pragma once
#include <cmath>
#include <cstddef>

namespace furrow {

#if defined(FURROW_REAL_FLOAT)
using real = float;
#else
using real = double;
#endif

template <size_t R, size_t C, typename T = real>
struct Mat {
  T a[R][C] = {};
  T& operator()(size_t r, size_t c) { return a[r][c]; }
  const T& operator()(size_t r, size_t c) const { return a[r][c]; }

  static Mat identity() {
    Mat m;
    for (size_t i = 0; i < (R < C ? R : C); ++i) m.a[i][i] = T(1);
    return m;
  }
  Mat<C, R, T> t() const {
    Mat<C, R, T> m;
    for (size_t i = 0; i < R; ++i)
      for (size_t j = 0; j < C; ++j) m.a[j][i] = a[i][j];
    return m;
  }
  Mat operator+(const Mat& o) const {
    Mat m;
    for (size_t i = 0; i < R; ++i)
      for (size_t j = 0; j < C; ++j) m.a[i][j] = a[i][j] + o.a[i][j];
    return m;
  }
  Mat operator-(const Mat& o) const {
    Mat m;
    for (size_t i = 0; i < R; ++i)
      for (size_t j = 0; j < C; ++j) m.a[i][j] = a[i][j] - o.a[i][j];
    return m;
  }
  Mat operator*(T k) const {
    Mat m;
    for (size_t i = 0; i < R; ++i)
      for (size_t j = 0; j < C; ++j) m.a[i][j] = a[i][j] * k;
    return m;
  }
  template <size_t K>
  Mat<R, K, T> operator*(const Mat<C, K, T>& o) const {
    Mat<R, K, T> m;
    for (size_t i = 0; i < R; ++i)
      for (size_t k = 0; k < C; ++k) {
        const T v = a[i][k];
        if (v == T(0)) continue;
        for (size_t j = 0; j < K; ++j) m.a[i][j] += v * o.a[k][j];
      }
    return m;
  }
  void symmetrise() {
    static_assert(R == C, "square only");
    for (size_t i = 0; i < R; ++i)
      for (size_t j = i + 1; j < C; ++j) {
        const T v = T(0.5) * (a[i][j] + a[j][i]);
        a[i][j] = a[j][i] = v;
      }
  }
};

template <size_t N>
using Vec = Mat<N, 1>;

// Inverse of a symmetric positive-definite matrix by Cholesky. Returns false if not SPD.
template <size_t N, typename T>
bool invertSpd(const Mat<N, N, T>& A, Mat<N, N, T>& inv) {
  Mat<N, N, T> L;
  for (size_t i = 0; i < N; ++i) {
    for (size_t j = 0; j <= i; ++j) {
      T s = A.a[i][j];
      for (size_t k = 0; k < j; ++k) s -= L.a[i][k] * L.a[j][k];
      if (i == j) {
        if (!(s > T(0))) return false;
        L.a[i][i] = std::sqrt(s);
      } else {
        L.a[i][j] = s / L.a[j][j];
      }
    }
  }
  // inv(L)
  Mat<N, N, T> Li;
  for (size_t i = 0; i < N; ++i) {
    Li.a[i][i] = T(1) / L.a[i][i];
    for (size_t j = 0; j < i; ++j) {
      T s = 0;
      for (size_t k = j; k < i; ++k) s -= L.a[i][k] * Li.a[k][j];
      Li.a[i][j] = s / L.a[i][i];
    }
  }
  inv = Li.t() * Li;
  return true;
}

}  // namespace furrow
