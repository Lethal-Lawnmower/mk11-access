// SPDX-License-Identifier: GPL-3.0-only
// Compares the mod's reader with tools/krypt_scene.py: prints what both count. krypt_scene_test ISLAND.xxx LAIR.xxx (unpacked)
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "../src/krypt/scene.h"

int main(int argc, char** argv) {
    using namespace mka::krypt;
    std::vector<Package> packages;
    for (int i = 1; i < argc; ++i) {
        std::ifstream in(argv[i], std::ios::binary | std::ios::ate);
        std::vector<uint8_t> d(in.tellg());
        in.seekg(0);
        in.read(reinterpret_cast<char*>(d.data()), d.size());
        packages.emplace_back(std::move(d));
        std::printf("%s: %d objects\n", argv[i], packages.back().good() ? packages.back().count() : -1);
    }
    std::vector<const Package*> all;
    for (const Package& p : packages) all.push_back(&p);
    for (const std::vector<std::string>& areas : {std::vector<std::string>{"CY", "CS", "GT", "PT", "PB", "TR", "VI", "Gl"}, {"GL", "GC", "GT", "Gl"}}) {
        const auto before = std::chrono::steady_clock::now();
        const auto bodies = read_scene(all, areas);
        size_t fixed = 0, moving = 0, triangles = 0, moving_triangles = 0;
        double sum = 0;
        for (const Body& b : bodies) {
            (b.moves ? moving : fixed)++;
            (b.moves ? moving_triangles : triangles) += b.triangles.size() / 9;
            for (float v : b.triangles) sum += v;
        }
        std::printf("%s: %zu fixed bodies with %zu triangles, %zu that move with %zu, sum %.0f, %.1f s\n", areas[0].c_str(), fixed, triangles, moving, moving_triangles, sum,
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - before).count());
    }
}
