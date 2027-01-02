#pragma once
#include <QImage>
#include <QString>
#include <memory>
#include <mutex>
#include <vector>

// How far each pixel of a picture is, guessed by a model that runs on this computer
// (Depth Anything V2 Small through ONNX Runtime). Nothing leaves the machine.
class Depth {
public:
    Depth();
    ~Depth();
    bool open(const QString& model); // false: no model, the caller falls back to a rough guess
    QString note() const { return note_; }
    // near = large, in the model's own units; one value per pixel of img.
    bool estimate(const QImage& img, std::vector<float>& out);

private:
    struct Impl;
    std::unique_ptr<Impl> d_;
    std::recursive_mutex lock_;
    QString note_, model_;
    bool asked_ = false;
};
