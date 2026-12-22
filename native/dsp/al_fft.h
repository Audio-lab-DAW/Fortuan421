// The one FFT for everything that is not a ported device (task ONE, 22 Dec 2026): analysis, stems, spectral editing,
// warp and pitch jobs, the scrolling spectrum. A real transform (every caller has real samples), backed by the
// signalsmith FFT in third_party (MIT). Sizes: powers of two (2^a * 3^b * 5^c works too, even only).
//   RealFft<double> f(4096);  f.forward(x, X);  f.inverse(X, x);
// X has n / 2 + 1 bins, 0 = DC, n / 2 = Nyquist (both with a zero imaginary part); forward is not scaled, inverse divides
// by n. The object holds its tables and its work space: make one per job or thread and keep it, never share it between two.
// Nothing allocates after the constructor.
#pragma once
#include <complex>
#include <cstddef>
#include <vector>
#include "../third_party/signalsmith/signalsmith-linear/fft.h"

namespace al {
namespace dsp {

template <class T = double> class RealFft {
public:
    using Cpx = std::complex<T>;
    explicit RealFft(size_t n) : n_(n), fft_(n), tmp_(n / 2 + 1) {}
    size_t size() const { return n_; }
    size_t bins() const { return n_ / 2 + 1; }
    void forward(const T* x, Cpx* X) {
        fft_.fft(x, X);                                      // packs the Nyquist bin into X[0]'s imaginary part
        X[n_ / 2] = {X[0].imag(), 0}; X[0] = {X[0].real(), 0};
    }
    // the imaginary parts of DC and Nyquist are ignored; X stays as it is
    void inverse(const Cpx* X, T* x) {
        for (size_t k = 1; k < n_ / 2; k++) tmp_[k] = X[k];
        tmp_[0] = {X[0].real(), X[n_ / 2].real()};
        fft_.ifft(tmp_.data(), x);
        const T g = T(1) / (T)n_;
        for (size_t i = 0; i < n_; i++) x[i] *= g;
    }

private:
    size_t n_;
    signalsmith::linear::RealFFT<T> fft_;
    std::vector<Cpx> tmp_;
};

// |z|^2 without std::norm's / std::abs's special cases
template <class T> inline T power(const std::complex<T>& z) { return z.real() * z.real() + z.imag() * z.imag(); }

}  // namespace dsp
}  // namespace al
