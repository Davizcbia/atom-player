#pragma once
#include "Screen.h"
#include "SongSound.h"
#include <array>
#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>
#include <future>
#include <memory>
#include <rhi/qrhi.h>
#include <vector>

// The first easter egg (I'll Come Runnin'): the planet, the eclipse, the light tube and the second drop's curtains of light, as at
// the show, all worked out here and in the film_* shaders; no picture of the show is in the program. What is kept from watching it
// are key numbers, as an animator's keyframes: where the planet and the moon are (FilmBall.inc, FilmPre.inc, FilmKeys.inc), where
// the tube of light lies (FilmTube.inc), when it flares. The ground is NASA's Blue Marble map (textures/earth8k.jpg).
// egg/comerunnin.bin: the song's own bass, mids and highs, 100 a second, to keep the picture on the music (match).
class Film : public SongSound {
public:
    static constexpr double kStart = 50.80;  // the song's second where the recording begins
    // The recording's own time for a point of the song (seconds after kStart): its sound is the song's, but 46 ms behind from
    // 0:11.4 to 0:23, 6 ms from there to 0:38.6 and 10 ms from 1:21.5 to 1:47 (cuts in the file); its pictures go with its sound.
    static double recAt(double u);
    static constexpr double kLength = 163.58; // how long the recording is
    bool load(const QString& path);
    bool loaded() const { return ready(); }
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass);
    void resize(const QSize& inner, const QSize& out);
    void setBakeRate(int tiles) { bakeRate_ = tiles; } // squares of the clouds worked out each frame (one picture is 6 x 64 of them)
    bool baked() const { return baked_; }
    // Before the final pass: works out the picture for this second of the recording (t) into its own targets.
    // u: updates to go with the first pass (taken). fade: 0 black .. 1.
    void prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, float fade, const Output& out, float alpha);
    void bake(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u); // only the clouds, a few squares
    void draw(QRhiCommandBuffer* cb); // inside the final pass: over what is there, as much as alpha said
    QString error;

private:
    template <class T> using Own = std::unique_ptr<T>;
    double spinAt(double t);
    std::array<double, 9> turnAt(double t);
    void prelude(float* d, double t, double k, double W, double H, double m0, double m1, double m2, double m3);
    static void roundBall(double* ball, double t);
    void tube(QRhiResourceUpdateBatch* u, double t, double k, double W, double H, const double* ball);
    void arcs(double t, const double* ball, double (*mid)[3], double (*face)[3], double* size);
    void aurora(QRhiResourceUpdateBatch* u, double t, double k, double W, double H, const double* ball);
    float tune_[32]; // for trying numbers (tests only: ATOM_TUNE=v0,v1,...; `_` keeps one): all 1 in use
    float pre_[16] = {2.2f, 0.f, 0.9f, 0.15f, 0.15f, 2.0f, 0.93f, 0.15f, 0.05f, 1.f, 0.4f, 0.75f, 0.1f, 0.5f, 0.35f, 0.6f}; // day, haze, haloB, haloW, wideG, rim, moonB, window, light height, dusk, capH, corBlue, veil, moonFill, cumul, contrast
    void bakeSome(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, int tiles);

    std::vector<double> spin_;
    std::vector<std::array<double, 9>> turn_; // the planet's turning from 1:08 on, sixty a second

    QRhi* rhi_ = nullptr;
    QRhiRenderPassDescriptor* finalPass_ = nullptr;
    QSize inner_, out_;
    bool uploaded_ = false, baked_ = false, mipped_ = false, drawn_ = false;
    int bakeRate_ = 2, tile_ = 0;
    static constexpr int kCloud = 2048, kTile = 256;

    Own<QRhiSampler> linear_, cubeS_, around_;
    Own<QRhiTexture> cloud_, ground_, hdr_, half_;
    std::vector<Own<QRhiTexture>> mip_;
    Own<QRhiTextureRenderTarget> faceRt_[6], hdrRt_, halfRt_;
    std::vector<Own<QRhiTextureRenderTarget>> mipRt_;
    Own<QRhiRenderPassDescriptor> faceRp_, hdrRp_, mipRp_;
    Own<QRhiBuffer> cloudU_[6], bodyU_, tubeU_, auroraU_, finalU_;
    std::vector<Own<QRhiBuffer>> downU_, upU_;
    Own<QRhiShaderResourceBindings> cloudSrb_[6], bodySrb_, tubeSrb_, auroraSrb_, overSrb_, finalSrb_;
    std::vector<Own<QRhiShaderResourceBindings>> downSrb_, upSrb_;
    Own<QRhiGraphicsPipeline> cloudP_, bodyP_, sheetP_, threadP_, auroraP_, overP_, downP_, upP_, finalP_;
    int threads_ = 0; // how many of the tube's threads are drawn now
    bool tubeOn_ = false, auroraOn_ = false, grounded_ = false;
    std::shared_future<QImage> map_; // the ground, being read
};
