#pragma once
// How long the graphics card takes for each step of a picture: only with ATOM_PROBE=1, for --bench (Probe::tell). Off it costs one comparison.
#include <QByteArray>
#include <QString>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#undef near
#undef far
#include <map>
#include <rhi/qrhi.h>
#include <string>
#include <vector>
class Probe {
public:
    static bool on() { static const bool o = qEnvironmentVariableIsSet("ATOM_PROBE"); return o; }
    // Between two passes: what came since the last mark was the step name; nullptr: a picture begins
    static void at(QRhi* rhi, QRhiCommandBuffer* cb, const char* name)
    {
        if (!on()) return;
        auto& me = one();
        const auto* n = static_cast<const QRhiD3D11NativeHandles*>(rhi->nativeHandles());
        auto* d = static_cast<ID3D11Device*>(n->dev); auto* c = static_cast<ID3D11DeviceContext*>(n->context);
        cb->beginExternal();
        if (!name) {
            me.read(c);
            if (!me.whole) { D3D11_QUERY_DESC w{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; d->CreateQuery(&w, &me.whole); }
            c->Begin(me.whole); me.open = true; me.used = 0; me.names.clear();
        }
        if (me.open) {
            if (me.used == me.q.size()) { ID3D11Query* q = nullptr; D3D11_QUERY_DESC w{D3D11_QUERY_TIMESTAMP, 0}; d->CreateQuery(&w, &q); me.q.push_back(q); }
            c->End(me.q[me.used++]); me.names.push_back(name ? name : "");
        }
        cb->endExternal();
    }
    static QString tell()
    {
        auto& me = one(); QString o; double all = 0;
        for (const auto& k : me.order) { const double v = me.sum[k] / std::max(1, me.many); all += v; o += QStringLiteral(" %1 %2").arg(QString::fromStdString(k)).arg(v, 0, 'f', 2); }
        me.sum.clear(); me.order.clear(); me.many = 0;
        return QStringLiteral("card %1 |").arg(all, 0, 'f', 2) + o;
    }
private:
    static Probe& one() { static Probe p; return p; }
    void read(ID3D11DeviceContext* c)
    {
        if (!open) return;
        c->End(whole); open = false;
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT w{}; while (c->GetData(whole, &w, sizeof w, 0) == S_FALSE) {}
        std::vector<UINT64> t(used); for (size_t i = 0; i < used; ++i) while (c->GetData(q[i], &t[i], 8, 0) == S_FALSE) {}
        if (w.Disjoint || !w.Frequency) return;
        for (size_t i = 1; i < used; ++i) { if (!sum.count(names[i])) order.push_back(names[i]); sum[names[i]] += double(t[i] - t[i - 1]) * 1000 / double(w.Frequency); }
        ++many;
    }
    ID3D11Query* whole = nullptr; std::vector<ID3D11Query*> q; size_t used = 0; bool open = false; int many = 0;
    std::vector<std::string> names, order; std::map<std::string, double> sum;
};
