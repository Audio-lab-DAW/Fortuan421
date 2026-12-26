// Fortuan Native (task NUI stage 15): running neural models (stem splitter; later AI voices) with ONNX Runtime (MIT).
// The runtime is NOT linked into the app: like the models, it is downloaded once on first use (ModelStore, the official
// microsoft/onnxruntime release for this platform, SHA-256 checked) and loaded at run time through its C API, so the app
// stays small and a build never depends on it. Header: native/third_party/onnxruntime/onnxruntime_c_api.h (v1.22.0).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace fn::ai {

struct Tensor {
  std::vector<int64_t> shape;
  std::vector<float> data;  // always float here; half-precision graphs are converted at the edge
  std::vector<int64_t> ints;  // inputs a graph takes as whole numbers (token ids): these instead of data
  size_t count() const { size_t n = 1; for (auto d : shape) n *= (size_t)d; return n; }
};

class OnnxSession {
 public:
  virtual ~OnnxSession() = default;
  virtual std::vector<std::string> inputs() const = 0;
  virtual std::vector<std::string> outputs() const = 0;
  // Inputs by name; out gets the named outputs in the same order (empty outNames = all outputs).
  virtual bool run(const std::vector<std::pair<std::string, const Tensor*>>& in, const std::vector<std::string>& outNames,
                   std::vector<Tensor>& out, std::string& err) = 0;
};

class OnnxRuntime {
 public:
  // Loads the runtime library at `libPath` (once per process; later calls return the same runtime).
  static OnnxRuntime* load(const std::string& libPath, std::string& err);
  static OnnxRuntime* loaded();
  virtual ~OnnxRuntime() = default;
  virtual std::string version() const = 0;
  virtual std::unique_ptr<OnnxSession> open(const std::string& modelPath, int threads, std::string& err) = 0;
};

// half <-> float (IEEE 754 binary16)
float halfToFloat(uint16_t h);
uint16_t floatToHalf(float f);

}  // namespace fn::ai
