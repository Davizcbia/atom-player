#include "Solid.h"
#include "Wall.h"
#include <QFile>
#include <cmath>
#include <cstring>
#include <map>
#include <random>

namespace {
constexpr int kCover = 1024, kMostRocks = 96;
QShader shader(const char* name)
{
    QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}

// Stones: a ball of 1280 triangles that planes have cut pieces off, then roughened. Place and normal, 6 numbers.
void stones(std::vector<float>& points, std::vector<quint16>& triangles, quint32& perForm)
{
    const float g = 1.618034f;
    std::vector<QVector3D> p{{-1, g, 0}, {1, g, 0}, {-1, -g, 0}, {1, -g, 0}, {0, -1, g}, {0, 1, g}, {0, -1, -g}, {0, 1, -g}, {g, 0, -1}, {g, 0, 1}, {-g, 0, -1}, {-g, 0, 1}};
    for (auto& v : p) v.normalize();
    triangles = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (int round = 0; round < 3; ++round) {
        std::map<std::pair<quint16, quint16>, quint16> half;
        auto mid = [&](quint16 a, quint16 b) {
            const std::pair<quint16, quint16> key(std::min(a, b), std::max(a, b));
            if (auto it = half.find(key); it != half.end()) return it->second;
            p.push_back((p[a] + p[b]).normalized());
            return half[key] = quint16(p.size() - 1);
        };
        std::vector<quint16> finer;
        for (size_t k = 0; k < triangles.size(); k += 3) {
            const quint16 a = triangles[k], b = triangles[k + 1], c = triangles[k + 2], ab = mid(a, b), bc = mid(b, c), ca = mid(c, a);
            for (quint16 x : {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca}) finer.push_back(x);
        }
        triangles.swap(finer);
    }
    perForm = quint32(p.size());
    std::mt19937 rng(5);
    std::uniform_real_distribution<float> uni(-1.f, 1.f);
    auto any = [&] { const float x = uni(rng), y = uni(rng), z = uni(rng); return QVector3D(x, y, z); };
    for (int form = 0; form < kRockForms; ++form) {
        std::vector<QVector3D> q = p, n(p.size());
        QVector3D cut[14], wave[5];
        float at[14];
        for (int k = 0; k < 14; ++k) { cut[k] = any().normalized(); at[k] = 0.62f + 0.22f * uni(rng); }
        for (auto& w : wave) w = any() * 9;
        for (auto& v : q) {
            for (int k = 0; k < 14; ++k) { const float over = QVector3D::dotProduct(v, cut[k]) - at[k]; if (over > 0) v -= cut[k] * over; }
            float rough = 0;
            for (int k = 0; k < 5; ++k) rough += std::sin(QVector3D::dotProduct(v, wave[k]) + float(k));
            v *= 1 + 0.022f * rough;
        }
        for (size_t k = 0; k < triangles.size(); k += 3) {
            const QVector3D face = QVector3D::crossProduct(q[triangles[k + 1]] - q[triangles[k]], q[triangles[k + 2]] - q[triangles[k]]);
            for (int c = 0; c < 3; ++c) n[triangles[k + c]] += face;
        }
        for (size_t k = 0; k < q.size(); ++k) { n[k].normalize(); for (float x : {q[k].x(), q[k].y(), q[k].z(), n[k].x(), n[k].y(), n[k].z()}) points.push_back(x); }
    }
}
}

bool Solid::init(QRhi* rhi)
{
    rhi_ = rhi;
    black_.reset(rhi->newTexture(QRhiTexture::RGBA8, QSize(1, 1)));
    cover_.reset(rhi->newTexture(QRhiTexture::RGBA8, QSize(kCover, kCover), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips | QRhiTexture::sRGB));
    signs_.reset(rhi->newTexture(QRhiTexture::RG8, QSize(kSheet, kSheet), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
    sampler_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    u_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 192));
    screens_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer, kMostScreens * sizeof(Screen)));
    rocks_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer, kMostRocks * sizeof(Rock)));
    return black_->create() && cover_->create() && signs_->create() && sampler_->create() && u_->create() && screens_->create() && rocks_->create();
}

void Solid::setSigns(const QByteArray& sheet) { pendingSigns_ = sheet; }

void Solid::setCover(const QImage& picture)
{
    if (picture.isNull()) return;
    const int side = std::min(picture.width(), picture.height());
    pending_ = picture.copy((picture.width() - side) / 2, (picture.height() - side) / 2, side, side)
                   .scaled(kCover, kCover, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888);
    // A cover that is mostly white, all over a wall, would blind: turned down by how bright it is.
    double sum = 0;
    int n = 0;
    for (int y = 0; y < kCover; y += 8) {
        const uchar* l = pending_.constScanLine(y);
        for (int x = 0; x < kCover; x += 8, ++n) sum += std::pow((0.21 * l[x * 4] + 0.72 * l[x * 4 + 1] + 0.07 * l[x * 4 + 2]) / 255, 2.2);
    }
    exposure_ = float(std::clamp(0.17 / (sum / n + 0.01), 0.28, 1.15));
}

bool Solid::build(const QSize& size)
{
    int samples = 1;
    for (int n : rhi_->supportedSampleCounts()) if (n <= wanted_) samples = std::max(samples, n);
    rt_.reset();
    many_.reset();
    out_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, size, 1, QRhiTexture::RenderTarget));
    depth_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::DepthStencil, size, samples));
    if (!out_->create() || !depth_->create()) return false;
    QRhiColorAttachment into(out_.get());
    if (samples > 1) {
        many_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, size, samples, QRhiTexture::RenderTarget));
        if (!many_->create()) return false;
        into = QRhiColorAttachment(many_.get());
        into.setResolveTexture(out_.get());
    }
    QRhiTextureRenderTargetDescription d(into);
    d.setDepthStencilBuffer(depth_.get());
    rt_.reset(rhi_->newTextureRenderTarget(d));
    pass_.reset(rt_->newCompatibleRenderPassDescriptor());
    rt_->setRenderPassDescriptor(pass_.get());
    if (!rt_->create()) return false;

    using B = QRhiShaderResourceBinding;
    srb_.reset(rhi_->newShaderResourceBindings());
    srb_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, u_.get()), B::sampledTexture(1, B::FragmentStage, cover_.get(), sampler_.get()),
                       B::sampledTexture(2, B::FragmentStage, signs_.get(), sampler_.get())});
    srb_->create();
    auto make = [&](Own<QRhiGraphicsPipeline>& p, const char* vert, const char* frag, const QRhiVertexInputLayout& in, bool deep, QRhiGraphicsPipeline::Topology how) {
        p.reset(rhi_->newGraphicsPipeline());
        p->setShaderStages({{QRhiShaderStage::Vertex, shader(vert)}, {QRhiShaderStage::Fragment, shader(frag)}});
        p->setVertexInputLayout(in);
        p->setTopology(how);
        p->setSampleCount(samples);
        p->setDepthTest(deep);
        p->setDepthWrite(deep);
        p->setDepthOp(QRhiGraphicsPipeline::Less);
        p->setShaderResourceBindings(srb_.get());
        p->setRenderPassDescriptor(pass_.get());
        return p->create();
    };
    using A = QRhiVertexInputAttribute;
    QRhiVertexInputLayout none, tile, stone;
    tile.setBindings({{quint32(sizeof(Screen)), QRhiVertexInputBinding::PerInstance}});
    tile.setAttributes({{0, 0, A::Float4, 0}, {0, 1, A::Float4, 16}, {0, 2, A::Float4, 32}, {0, 3, A::Float4, 48}, {0, 4, A::Float4, 64}});
    stone.setBindings({{24}, {quint32(sizeof(Rock)), QRhiVertexInputBinding::PerInstance}});
    stone.setAttributes({{0, 0, A::Float3, 0}, {0, 1, A::Float3, 12}, {1, 2, A::Float4, 0}, {1, 3, A::Float4, 16}, {1, 4, A::Float4, 32}});
    return make(room_, "full.vert", "room.frag", none, false, QRhiGraphicsPipeline::Triangles)
        && make(screen_, "screen.vert", "screen.frag", tile, true, QRhiGraphicsPipeline::TriangleStrip)
        && make(rock_, "rock.vert", "rock.frag", stone, true, QRhiGraphicsPipeline::Triangles);
}

bool Solid::frame(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, const QSize& size, const Look& look, const QMatrix4x4& camera, const QVector3D& eye, float time)
{
    bool changed = false;
    if (fresh_) {
        fresh_ = false;
        QImage k(1, 1, QImage::Format_RGBA8888);
        k.fill(Qt::black);
        u->uploadTexture(black_.get(), k);
        changed = true;
    }
    if (!pending_.isNull()) { u->uploadTexture(cover_.get(), pending_); u->generateMips(cover_.get()); pending_ = {}; }
    if (!pendingSigns_.isEmpty()) {
        QRhiTextureSubresourceUploadDescription all(pendingSigns_);
        u->uploadTexture(signs_.get(), QRhiTextureUploadDescription({0, 0, all}));
        u->generateMips(signs_.get());
        pendingSigns_ = {};
    }
    const bool want = look.wall && look.solid > 0.002f;
    idle_ = want ? 0 : idle_ + std::max(0.f, time - last_);
    last_ = time;
    if (!want) {
        if (on_) { on_ = false; changed = true; } // what it draws into stays for a while, in case the place comes back
        if (idle_ > 20 && !changed && out_) { room_.reset(); screen_.reset(); rock_.reset(); rt_.reset(); pass_.reset(); many_.reset(); depth_.reset(); out_.reset(); }
        return changed;
    }
    if (!mesh_) {
        std::vector<float> points;
        std::vector<quint16> triangles;
        stones(points, triangles, vertices_);
        indices_ = quint32(triangles.size());
        mesh_.reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(points.size() * 4)));
        index_.reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, quint32(triangles.size() * 2)));
        mesh_->create();
        index_->create();
        u->uploadStaticBuffer(mesh_.get(), points.data());
        u->uploadStaticBuffer(index_.get(), triangles.data());
    }
    if (!out_ || out_->pixelSize() != size || again_) {
        again_ = false;
        changed = true;
        if (!build(size)) { out_.reset(); on_ = false; return true; }
    }
    if (!on_) { on_ = true; changed = true; }

    const Wall& wall = *look.wall;
    float data[48] = {};
    memcpy(data, camera.constData(), 64);
    const float rest[20] = {eye.x(), eye.y(), eye.z(), time,
                            look.palette[0].x(), look.palette[0].y(), look.palette[0].z(), look.solid,
                            look.palette[1].x(), look.palette[1].y(), look.palette[1].z(), exposure_,
                            look.palette[2].x(), look.palette[2].y(), look.palette[2].z(), 0,
                            wall.haze, wall.beam, wall.flare, float(size.width()) / float(size.height())};
    memcpy(data + 16, rest, sizeof rest);
    u->updateDynamicBuffer(u_.get(), 0, sizeof data, data);
    const quint32 tiles = quint32(wall.screens.size());
    if (tiles) u->updateDynamicBuffer(screens_.get(), 0, tiles * quint32(sizeof(Screen)), wall.screens.data());
    quint32 from[kRockForms], many[kRockForms], sum = 0;
    for (int k = 0; k < kRockForms; ++k) {
        from[k] = sum;
        many[k] = std::min<quint32>(quint32(wall.rocks[k].size()), kMostRocks - sum);
        if (many[k]) u->updateDynamicBuffer(rocks_.get(), sum * quint32(sizeof(Rock)), many[k] * quint32(sizeof(Rock)), wall.rocks[k].data());
        sum += many[k];
    }

    cb->beginPass(rt_.get(), Qt::black, {1.f, 0}, u);
    u = nullptr;
    cb->setViewport(QRhiViewport(0, 0, float(size.width()), float(size.height())));
    cb->setGraphicsPipeline(room_.get());
    cb->setShaderResources(srb_.get());
    cb->draw(3);
    cb->setGraphicsPipeline(rock_.get()); // first: they hide what is behind them
    cb->setShaderResources(srb_.get());
    for (int k = 0; k < kRockForms; ++k) {
        if (!many[k]) continue;
        const QRhiCommandBuffer::VertexInput in[] = {{mesh_.get(), k * vertices_ * 24}, {rocks_.get(), from[k] * quint32(sizeof(Rock))}};
        cb->setVertexInput(0, 2, in, index_.get(), 0, QRhiCommandBuffer::IndexUInt16);
        cb->drawIndexed(indices_, many[k]);
    }
    if (tiles) {
        const QRhiCommandBuffer::VertexInput in(screens_.get(), 0);
        cb->setGraphicsPipeline(screen_.get());
        cb->setShaderResources(srb_.get());
        cb->setVertexInput(0, 1, &in);
        cb->draw(18, tiles);
    }
    cb->endPass();
    return changed;
}
