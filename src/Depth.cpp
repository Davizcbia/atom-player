#include "Depth.h"
#include <onnxruntime_cxx_api.h>
#include <QElapsedTimer>
#include <QFileInfo>
#include <thread>

struct Depth::Impl {
    Ort::Env env{ORT_LOGGING_LEVEL_ERROR, "atom"};
    std::unique_ptr<Ort::Session> session;
    std::string in, out;
};

Depth::Depth() = default;
Depth::~Depth() = default;

bool Depth::open(const QString& model)
{
    std::scoped_lock hold(lock_);
    if (!QFileInfo::exists(model)) { note_ = QStringLiteral("no model at %1").arg(model); return false; }
    try {
        if (!asked_) { asked_ = true; model_ = model; note_ = QStringLiteral("model ready"); return true; } // read when it is needed: it weighs nearly 400 MB and is needed once for each cover
        d_ = std::make_unique<Impl>();
        Ort::SessionOptions so;
        so.SetIntraOpNumThreads(int(std::max(2u, std::thread::hardware_concurrency() / 2)));
        so.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        d_->session = std::make_unique<Ort::Session>(d_->env, model.toStdWString().c_str(), so);
        Ort::AllocatorWithDefaultOptions alloc;
        d_->in = d_->session->GetInputNameAllocated(0, alloc).get();
        d_->out = d_->session->GetOutputNameAllocated(0, alloc).get();
        note_ = QStringLiteral("model ready");
        return true;
    } catch (const std::exception& e) {
        note_ = QStringLiteral("model failed: %1").arg(QString::fromUtf8(e.what()));
        d_.reset();
        return false;
    }
}

bool Depth::estimate(const QImage& source, std::vector<float>& out)
{
    std::scoped_lock hold(lock_);
    struct Gone { Depth* d; ~Gone() { d->d_.reset(); } } gone{this}; // and given back at once
    if (!d_ && asked_ && !open(model_)) return false;
    if (!d_ || !d_->session) return false;
    QElapsedTimer timer;
    timer.start();
    constexpr int S = 518; // 37 patches of 14
    const QImage img = source.convertToFormat(QImage::Format_RGB888).scaled(S, S, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    std::vector<float> in(size_t(3) * S * S);
    const float mean[3] = {0.485f, 0.456f, 0.406f}, dev[3] = {0.229f, 0.224f, 0.225f};
    for (int y = 0; y < S; ++y) {
        const uchar* row = img.constScanLine(y);
        for (int x = 0; x < S; ++x)
            for (int c = 0; c < 3; ++c) in[size_t(c) * S * S + size_t(y) * S + x] = (row[x * 3 + c] / 255.f - mean[c]) / dev[c];
    }
    try {
        const int64_t shape[4] = {1, 3, S, S};
        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        Ort::Value tensor = Ort::Value::CreateTensor<float>(mem, in.data(), in.size(), shape, 4);
        const char* ins[] = {d_->in.c_str()};
        const char* outs[] = {d_->out.c_str()};
        auto got = d_->session->Run(Ort::RunOptions{nullptr}, ins, &tensor, 1, outs, 1);
        const auto dims = got[0].GetTensorTypeAndShapeInfo().GetShape();
        const int oh = int(dims[dims.size() - 2]), ow = int(dims[dims.size() - 1]);
        const float* v = got[0].GetTensorData<float>();
        const int W = source.width(), H = source.height();
        out.resize(size_t(W) * H);
        for (int y = 0; y < H; ++y) {
            const float fy = std::clamp((y + 0.5f) * oh / H - 0.5f, 0.f, float(oh - 1));
            const int y0 = int(fy), y1 = std::min(y0 + 1, oh - 1);
            const float ty = fy - y0;
            for (int x = 0; x < W; ++x) {
                const float fx = std::clamp((x + 0.5f) * ow / W - 0.5f, 0.f, float(ow - 1));
                const int x0 = int(fx), x1 = std::min(x0 + 1, ow - 1);
                const float tx = fx - x0;
                const float a = v[y0 * ow + x0] * (1 - tx) + v[y0 * ow + x1] * tx;
                const float b = v[y1 * ow + x0] * (1 - tx) + v[y1 * ow + x1] * tx;
                out[size_t(y) * W + x] = a * (1 - ty) + b * ty;
            }
        }
        note_ = QStringLiteral("depth in %1 ms").arg(timer.elapsed());
        return true;
    } catch (const std::exception& e) {
        note_ = QStringLiteral("depth failed: %1").arg(QString::fromUtf8(e.what()));
        return false;
    }
}
