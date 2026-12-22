// The one FFT (task ONE, 22 Dec 2026): analysis, stems, spectral editing, warp and pitch jobs, spectrum displays, the
// spectral devices and Cortex. Only Chromium's ported nodes keep theirs (engine/core/webnodes.h). Backed by the signalsmith
// FFT in third_party (MIT). Sizes: powers of two are fastest, any product of small factors works.
// RealFft for real samples (even sizes):
//   RealFft<double> f(4096);  f.forward(x, X);  f.inverse(X, x);
// X has n / 2 + 1 bins, 0 = DC, n / 2 = Nyquist (both with a zero imaginary part); forward is not scaled, inverse divides
// by n. The object holds its tables and its work space: make one per job or thread and keep it, never share it between two.
// ComplexFft for two real signals in one transform, or a complex one:
//   ComplexFft<double> c(2048);  c.run(re, im, false);  c.run(re, im, true);    in place, the inverse divides by n
// Nothing allocates after the constructor (or init).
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

template <class T = double> class ComplexFft {
public:
    using Cpx = std::complex<T>;
    ComplexFft() = default;
    explicit ComplexFft(size_t n) { init(n); }
    void init(size_t n) { n_ = n; fft_.resize(n); re_.resize(n); im_.resize(n); }
    size_t size() const { return n_; }
    void run(T* re, T* im, bool inverse) {
        if (inverse) fft_.ifft(re, im, re_.data(), im_.data()); else fft_.fft(re, im, re_.data(), im_.data());
        const T g = inverse ? T(1) / (T)n_ : T(1);
        for (size_t i = 0; i < n_; i++) { re[i] = re_[i] * g; im[i] = im_[i] * g; }
    }
    void forward(const Cpx* x, Cpx* X) { fft_.fft(x, X); }   // x and X are two buffers

private:
    size_t n_ = 0;
    signalsmith::linear::SplitFFT<T> fft_{0};
    std::vector<T> re_, im_;
};

// |z|^2 without std::norm's / std::abs's special cases
template <class T> inline T power(const std::complex<T>& z) { return z.real() * z.real() + z.imag() * z.imag(); }

}  // namespace dsp
}  // namespace al
