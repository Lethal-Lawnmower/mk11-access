// SPDX-License-Identifier: GPL-3.0-only
// Finds where the Krypt player can stand and which places are connected.
// krypt_walkable IN OUT RADIUS HEIGHT STEP SLOPE CELL: IN = triangles as 9 floats each (cm). OUT = records of
// int32 x, int32 y, float z, int32 area; a point is (x * CELL, y * CELL, z). Areas are numbered from 0, largest first.
// A place is standable if the surface is not steeper than SLOPE degrees and nothing solid lies between STEP and HEIGHT
// above it within RADIUS. Two neighbours are connected if their heights differ by at most STEP.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
struct Span { float low, high; bool flat; };
struct Place { int x, y; float z; int area; };
int main(int argc, char** argv) {
    if (argc != 8) { std::fprintf(stderr, "krypt_walkable IN OUT RADIUS HEIGHT STEP SLOPE CELL\n"); return 2; }
    const float radius = std::atof(argv[3]), height = std::atof(argv[4]), step = std::atof(argv[5]), flat = std::cos(std::atof(argv[6]) * M_PI / 180), cell = std::atof(argv[7]);
    std::FILE* f = std::fopen(argv[1], "rb"); if (!f) return 1;
    std::fseek(f, 0, SEEK_END); std::vector<float> t(std::ftell(f) / 4); std::rewind(f);
    if (std::fread(t.data(), 4, t.size(), f) != t.size()) return 1;
    std::fclose(f);
    float low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
    for (size_t i = 0; i < t.size(); i += 3) for (int k = 0; k < 2; ++k) { low[k] = std::min(low[k], t[i + k]); high[k] = std::max(high[k], t[i + k]); }
    const int x0 = std::floor(low[0] / cell) - 2, y0 = std::floor(low[1] / cell) - 2, w = std::ceil(high[0] / cell) + 3 - x0, h = std::ceil(high[1] / cell) + 3 - y0;
    std::vector<std::vector<Span>> spans(size_t(w) * h);
    // Cuts a polygon to the side of a line on axis k where sign * (p[k] - at) >= 0.
    auto cut = [](const std::vector<float>& in, std::vector<float>& out, int k, float at, float sign) {
        out.clear(); const size_t n = in.size() / 3;
        for (size_t i = 0; i < n; ++i) {
            const float *a = &in[i * 3], *b = &in[(i + 1) % n * 3]; const float da = sign * (a[k] - at), db = sign * (b[k] - at);
            if (da >= 0) out.insert(out.end(), a, a + 3);
            if ((da >= 0) != (db >= 0)) { const float s = da / (da - db); for (int j = 0; j < 3; ++j) out.push_back(a[j] + s * (b[j] - a[j])); }
        }
    };
    std::vector<float> p, a, b, c;
    for (size_t i = 0; i < t.size(); i += 9) {
        p.assign(&t[i], &t[i] + 9);
        const float u[3] = {p[3] - p[0], p[4] - p[1], p[5] - p[2]}, v[3] = {p[6] - p[0], p[7] - p[1], p[8] - p[2]};
        const float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]}, len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f) continue;
        const bool isFlat = std::fabs(n[2]) / len >= flat;
        const int xa = std::floor(std::min({p[0], p[3], p[6]}) / cell), xb = std::floor(std::max({p[0], p[3], p[6]}) / cell);
        for (int x = xa; x <= xb; ++x) {
            cut(p, a, 0, x * cell, 1); cut(a, b, 0, (x + 1) * cell, -1); if (b.empty()) continue;
            float ya = 1e9f, yb = -1e9f; for (size_t j = 1; j < b.size(); j += 3) { ya = std::min(ya, b[j]); yb = std::max(yb, b[j]); }
            for (int y = std::floor(ya / cell); y <= int(std::floor(yb / cell)); ++y) {
                cut(b, a, 1, y * cell, 1); cut(a, c, 1, (y + 1) * cell, -1); if (c.empty()) continue;
                Span s{1e9f, -1e9f, isFlat}; for (size_t j = 2; j < c.size(); j += 3) { s.low = std::min(s.low, c[j]); s.high = std::max(s.high, c[j]); }
                spans[size_t(y - y0) * w + x - x0].push_back(s);
            }
        }
    }
    std::vector<Place> places; std::vector<std::vector<int>> at(size_t(w) * h);
    for (auto& s : spans) std::sort(s.begin(), s.end(), [](const Span& l, const Span& r) { return l.high < r.high; });
    const int reach = std::ceil(radius / cell);
    for (int y = reach; y < h - reach; ++y) for (int x = reach; x < w - reach; ++x) {
        float last = -1e9f;
        for (const Span& s : spans[size_t(y) * w + x]) {
            if (!s.flat) continue;
            bool free = true;
            for (int dy = -reach; dy <= reach && free; ++dy) for (int dx = -reach; dx <= reach && free; ++dx) {
                const float ex = std::max(0, std::abs(dx) * 2 - 1) * cell / 2, ey = std::max(0, std::abs(dy) * 2 - 1) * cell / 2;
                if (ex * ex + ey * ey >= radius * radius) continue;
                for (const Span& o : spans[size_t(y + dy) * w + x + dx]) if (o.high > s.high + step && o.low < s.high + height) { free = false; break; }
            }
            if (!free) continue;
            auto& here = at[size_t(y) * w + x];
            if (!here.empty() && s.high - last < step) { places[here.back()].z = last = s.high; continue; }   // same floor, higher layer
            here.push_back(places.size()); places.push_back({x + x0, y + y0, last = s.high, -1});
        }
    }
    std::vector<int> size, stack;
    for (size_t i = 0; i < places.size(); ++i) {
        if (places[i].area >= 0) continue;
        const int area = size.size(); size.push_back(0); places[i].area = area; stack.push_back(i);
        while (!stack.empty()) {
            const Place q = places[stack.back()]; stack.pop_back(); ++size[area];
            for (int d = 0; d < 4; ++d)
                for (int j : at[size_t(q.y - y0 + (d == 2) - (d == 3)) * w + q.x - x0 + (d == 0) - (d == 1)])
                    if (places[j].area < 0 && std::fabs(places[j].z - q.z) <= step) { places[j].area = area; stack.push_back(j); }
        }
    }
    std::vector<int> order(size.size()), rank(size.size()); for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](int l, int r) { return size[l] > size[r]; });
    for (size_t i = 0; i < order.size(); ++i) rank[order[i]] = i;
    for (Place& q : places) q.area = rank[q.area];
    if (!(f = std::fopen(argv[2], "wb")) || std::fwrite(places.data(), sizeof(Place), places.size(), f) != places.size() || std::fclose(f)) return 1;
    std::printf("%zu places, %zu areas, largest:", places.size(), size.size());
    for (size_t i = 0; i < std::min<size_t>(order.size(), 25); ++i) std::printf(" %d", size[order[i]]);
    std::printf("\n");
}
