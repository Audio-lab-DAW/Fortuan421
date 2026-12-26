// Fortuan Native (task NUI stage 15): ONNX Runtime loaded at run time through its C API (onnx.h).
#include "ai/onnx.h"

#include <cstring>
#include <mutex>

#include "onnxruntime/onnxruntime_c_api.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace fn::ai {

float halfToFloat(uint16_t h) {
  const uint32_t s = (h & 0x8000u) << 16, e = (h >> 10) & 0x1f, m = h & 0x3ff;
  uint32_t f;
  if (e == 0) {
    if (m == 0) f = s;
    else {  // subnormal
      int k = -1;
      uint32_t mm = m;
      do { mm <<= 1; ++k; } while (!(mm & 0x400));
      f = s | (uint32_t)(127 - 15 - k) << 23 | (mm & 0x3ff) << 13;
    }
  } else if (e == 31) f = s | 0x7f800000u | m << 13;
  else f = s | (e + 112) << 23 | m << 13;
  float r;
  std::memcpy(&r, &f, 4);
  return r;
}
uint16_t floatToHalf(float x) {
  uint32_t f;
  std::memcpy(&f, &x, 4);
  const uint32_t s = (f >> 16) & 0x8000u;
  int e = (int)((f >> 23) & 0xff) - 127 + 15;
  uint32_t m = f & 0x7fffff;
  if (((f >> 23) & 0xff) == 0xff) return (uint16_t)(s | 0x7c00 | (m ? 0x200 : 0));
  if (e >= 31) return (uint16_t)(s | 0x7c00);
  if (e <= 0) {
    if (e < -10) return (uint16_t)s;
    m |= 0x800000;
    const int sh = 14 - e;
    uint32_t r = m >> sh;
    if ((m >> (sh - 1)) & 1) r += 1;
    return (uint16_t)(s | r);
  }
  uint32_t r = s | (uint32_t)e << 10 | m >> 13;
  if (m & 0x1000) r += 1;  // round half up (good enough for audio)
  return (uint16_t)r;
}

namespace {

const OrtApi* gApi = nullptr;

struct SessImpl final : OnnxSession {
  SessImpl(OrtEnv* env, ::OrtSession* s) : fEnv(env), fS(s) {
    OrtAllocator* al = nullptr;
    gApi->GetAllocatorWithDefaultOptions(&al);
    size_t n = 0;
    gApi->SessionGetInputCount(fS, &n);
    for (size_t i = 0; i < n; ++i) {
      char* nm = nullptr;
      gApi->SessionGetInputName(fS, i, al, &nm);
      fIn.push_back(nm ? nm : "");
      ONNXTensorElementDataType t = ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT;
      OrtTypeInfo* ti = nullptr;
      if (!gApi->SessionGetInputTypeInfo(fS, i, &ti) && ti) {
        const OrtTensorTypeAndShapeInfo* tsi = nullptr;
        if (!gApi->CastTypeInfoToTensorInfo(ti, &tsi) && tsi) gApi->GetTensorElementType(tsi, &t);
        gApi->ReleaseTypeInfo(ti);
      }
      fInType.push_back(t);
      if (nm) al->Free(al, nm);
    }
    gApi->SessionGetOutputCount(fS, &n);
    for (size_t i = 0; i < n; ++i) {
      char* nm = nullptr;
      gApi->SessionGetOutputName(fS, i, al, &nm);
      fOut.push_back(nm ? nm : "");
      if (nm) al->Free(al, nm);
    }
  }
  ~SessImpl() override { gApi->ReleaseSession(fS); }
  std::vector<std::string> inputs() const override { return fIn; }
  std::vector<std::string> outputs() const override { return fOut; }

  static bool ok(OrtStatus* st, std::string& err) {
    if (!st) return true;
    err = gApi->GetErrorMessage(st);
    gApi->ReleaseStatus(st);
    return false;
  }

  bool run(const std::vector<std::pair<std::string, const Tensor*>>& in, const std::vector<std::string>& outNames,
           std::vector<Tensor>& out, std::string& err) override {
    OrtMemoryInfo* mi = nullptr;
    if (!ok(gApi->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &mi), err)) return false;
    std::vector<OrtValue*> vals;
    std::vector<std::vector<uint16_t>> halves;  // kept alive during Run
    std::vector<std::vector<int64_t>> whole;
    std::vector<const char*> inNames;
    bool good = true;
    for (auto& [name, t] : in) {
      ONNXTensorElementDataType ty = ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT;
      for (size_t i = 0; i < fIn.size(); ++i) if (fIn[i] == name) ty = fInType[i];
      OrtValue* v = nullptr;
      if (ty == ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64) {
        const std::vector<int64_t>* d = &t->ints;
        if (d->empty()) { whole.emplace_back(t->data.begin(), t->data.end()); d = &whole.back(); }
        if (d->size() != t->count()) { err = "input " + name + " does not have the size of its shape"; good = false; break; }
        good = ok(gApi->CreateTensorWithDataAsOrtValue(mi, (void*)d->data(), d->size() * 8, t->shape.data(), t->shape.size(), ty, &v), err);
      } else if (ty == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16) {
        halves.emplace_back(t->data.size());
        for (size_t i = 0; i < t->data.size(); ++i) halves.back()[i] = floatToHalf(t->data[i]);
        good = ok(gApi->CreateTensorWithDataAsOrtValue(mi, halves.back().data(), halves.back().size() * 2, t->shape.data(),
                                                       t->shape.size(), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16, &v), err);
      } else {
        good = ok(gApi->CreateTensorWithDataAsOrtValue(mi, (void*)t->data.data(), t->data.size() * 4, t->shape.data(),
                                                       t->shape.size(), ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &v), err);
      }
      if (!good) break;
      vals.push_back(v);
      inNames.push_back(name.c_str());
    }
    std::vector<std::string> want = outNames.empty() ? fOut : outNames;
    std::vector<const char*> outN;
    for (auto& s : want) outN.push_back(s.c_str());
    std::vector<OrtValue*> res(want.size(), nullptr);
    if (good) good = ok(gApi->Run(fS, nullptr, inNames.data(), vals.data(), vals.size(), outN.data(), outN.size(), res.data()), err);
    out.clear();
    for (size_t i = 0; good && i < res.size(); ++i) {
      Tensor t;
      OrtTensorTypeAndShapeInfo* info = nullptr;
      good = ok(gApi->GetTensorTypeAndShape(res[i], &info), err);
      if (!good) break;
      size_t dims = 0;
      gApi->GetDimensionsCount(info, &dims);
      t.shape.resize(dims);
      gApi->GetDimensions(info, t.shape.data(), dims);
      ONNXTensorElementDataType ty;
      gApi->GetTensorElementType(info, &ty);
      gApi->ReleaseTensorTypeAndShapeInfo(info);
      void* p = nullptr;
      good = ok(gApi->GetTensorMutableData(res[i], &p), err);
      if (!good) break;
      const size_t n = t.count();
      t.data.resize(n);
      if (ty == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16) {
        const uint16_t* h = (const uint16_t*)p;
        for (size_t k = 0; k < n; ++k) t.data[k] = halfToFloat(h[k]);
      } else if (ty == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT) {
        std::memcpy(t.data.data(), p, n * 4);
      } else {
        err = "output " + want[i] + " is not a float tensor";
        good = false;
      }
      out.push_back(std::move(t));
    }
    for (auto* v : res) if (v) gApi->ReleaseValue(v);
    for (auto* v : vals) gApi->ReleaseValue(v);
    gApi->ReleaseMemoryInfo(mi);
    return good;
  }

  OrtEnv* fEnv;
  ::OrtSession* fS;
  std::vector<std::string> fIn, fOut;
  std::vector<ONNXTensorElementDataType> fInType;
};

struct Runtime final : OnnxRuntime {
  OrtEnv* env = nullptr;
  std::string ver;
  std::string version() const override { return ver; }
  std::unique_ptr<OnnxSession> open(const std::string& modelPath, int threads, std::string& err) override {
    OrtSessionOptions* so = nullptr;
    if (!SessImpl::ok(gApi->CreateSessionOptions(&so), err)) return nullptr;
    if (threads > 0) gApi->SetIntraOpNumThreads(so, threads);
    gApi->SetSessionGraphOptimizationLevel(so, ORT_ENABLE_ALL);
    ::OrtSession* s = nullptr;
#if defined(_WIN32)
    int n = MultiByteToWideChar(CP_UTF8, 0, modelPath.c_str(), -1, nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, modelPath.c_str(), -1, w.data(), n);
    OrtStatus* st = gApi->CreateSession(env, w.c_str(), so, &s);
#else
    OrtStatus* st = gApi->CreateSession(env, modelPath.c_str(), so, &s);
#endif
    gApi->ReleaseSessionOptions(so);
    if (!SessImpl::ok(st, err)) return nullptr;
    return std::make_unique<SessImpl>(env, s);
  }
};

std::mutex gM;
Runtime* gRt = nullptr;

}  // namespace

OnnxRuntime* OnnxRuntime::loaded() { std::lock_guard<std::mutex> l(gM); return gRt; }

OnnxRuntime* OnnxRuntime::load(const std::string& libPath, std::string& err) {
  std::lock_guard<std::mutex> l(gM);
  if (gRt) return gRt;
  using GetBase = const OrtApiBase*(ORT_API_CALL*)();
  GetBase fn = nullptr;
#if defined(_WIN32)
  int n = MultiByteToWideChar(CP_UTF8, 0, libPath.c_str(), -1, nullptr, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, libPath.c_str(), -1, w.data(), n);
  HMODULE h = LoadLibraryExW(w.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
  if (!h) { err = "could not load ONNX Runtime (" + std::to_string(GetLastError()) + ")"; return nullptr; }
  fn = (GetBase)GetProcAddress(h, "OrtGetApiBase");
#else
  void* h = dlopen(libPath.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!h) { const char* e = dlerror(); err = std::string("could not load ONNX Runtime: ") + (e ? e : "?"); return nullptr; }
  fn = (GetBase)dlsym(h, "OrtGetApiBase");
#endif
  if (!fn) { err = "not an ONNX Runtime library"; return nullptr; }
  const OrtApiBase* base = fn();
  gApi = base ? base->GetApi(ORT_API_VERSION) : nullptr;
  if (!gApi) { err = "ONNX Runtime is too old for this app"; return nullptr; }
  auto* rt = new Runtime();
  rt->ver = base->GetVersionString();
  OrtStatus* st = gApi->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "fortuan", &rt->env);
  if (st) { err = gApi->GetErrorMessage(st); gApi->ReleaseStatus(st); delete rt; return nullptr; }
  gRt = rt;
  return gRt;
}

}  // namespace fn::ai
