#include "golden.h"
#include "terra/core/generator_version.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

namespace fs = std::filesystem;
using Lines = std::map<std::string, std::string>;

namespace terra::test {
bool parallel_capacity_short() noexcept;
} // namespace terra::test

namespace {
constexpr int kCapacityUnavailable = 77;
const std::set<std::string> kReferenceFiles{
    "algebra.txt", "hash.txt", "math.txt", "parallel.txt", "rng.txt"};

std::string mode_from_env() {
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, "TERRA_GOLDEN_MODE") != 0)
        return "invalid";
    std::string mode = value ? value : "check";
    std::free(value);
    return mode;
#else
    const char* value = std::getenv("TERRA_GOLDEN_MODE");
    return value ? value : "check";
#endif
}

bool known_suite(const std::string& suite) {
    return suite == "all" || suite == "algebra" || suite == "hash" ||
           suite == "math" || suite == "parallel" || suite == "rng";
}

bool check(const Lines& lines) {
    const auto dir =
        fs::path(TERRA_GOLDEN_ROOT) / ("generator-v" + std::to_string(terra::kGeneratorVersion));
    Lines files;
    for (const auto& [name, line] : lines)
        files[name.substr(0, name.find('.')) + ".txt"] += line;
    for (const auto& [file, expected] : files) {
        std::ifstream in(dir / file, std::ios::binary);
        if (!in) {
            std::fprintf(stderr, "Missing reference: %s\n", file.c_str());
            return false;
        }
        std::ostringstream buffer;
        buffer << in.rdbuf();
        const auto ref = buffer.str();
        if (in.bad() || ref != expected) {
            std::fprintf(stderr, "Mismatch in %s. Generated:\n%s", file.c_str(), expected.c_str());
            return false;
        }
    }
    std::error_code ec;
    fs::directory_iterator it(dir, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        const auto path = it->path();
        if (path.extension() == ".txt" && !kReferenceFiles.contains(path.filename().string())) {
            std::fprintf(stderr, "Unexpected reference: %s\n", path.filename().string().c_str());
            return false;
        }
    }
    return !ec;
}
} // namespace

int main(int argc, char** argv) {
    const std::string arg = argc >= 2 ? argv[1] : "";
    if (arg == "--generator-version") {
        if (argc != 2)
            return 2;
        std::printf("%u\n", static_cast<unsigned>(terra::kGeneratorVersion));
        return 0;
    }

    std::string mode;
    std::string suite = "all";
    bool nightly = false;
    if (argc == 1) {
        mode = mode_from_env();
    } else if (arg == "--print") {
        if (argc != 2)
            return 2;
        mode = "print";
    } else if (arg == "--nightly") {
        if (argc != 2)
            return 2;
        mode = "print";
        nightly = true;
    } else if (arg == "--check") {
        if (argc > 3)
            return 2;
        mode = "check";
        if (argc == 3)
            suite = argv[2];
        if (!known_suite(suite)) {
            std::fprintf(stderr, "Unknown check suite: %s\n", suite.c_str());
            return 2;
        }
    } else {
        mode = "invalid";
    }
    if (mode != "check" && mode != "print" && mode != "update") {
        std::fprintf(stderr, "Expected --check, --nightly or --print\n");
        return 2;
    }

    const bool printing = mode == "print" || mode == "update";
    const bool all_areas = printing || suite == "all";
    auto wants = [&](const char* area) { return all_areas || suite == area; };

    Lines lines;
    bool failed = false;
    auto add = [&](const std::string& line) {
        const auto pos = line.find("  ");
        if (line.empty() || pos == std::string::npos ||
            !lines.emplace(line.substr(0, pos), line).second) {
            failed = true;
        }
    };

    if (wants("algebra"))
        add(terra::test::algebra_sweep());
    if (wants("hash"))
        add(terra::test::hash_sweep());
    if (wants("math")) {
        for (const auto& line : terra::test::math_sweeps(nightly))
            add(line);
    }
    if (wants("parallel")) {
        const auto line = terra::test::parallel_sweep();
        if (line.empty() && terra::test::parallel_capacity_short()) {
            std::fprintf(stderr,
                         "Golden parallel reference unavailable: worker capacity insufficient\n");
            return kCapacityUnavailable;
        }
        add(line);
    }
    if (wants("rng")) {
        add(terra::test::counter_sweep());
        add(terra::test::helpers_sweep());
        add(terra::test::splitmix_sweep());
        add(terra::test::xoshiro_sweep());
    }
    if (failed) {
        std::fprintf(stderr, "Failed or duplicate golden case\n");
        return 1;
    }

    if (mode == "check")
        return check(lines) ? 0 : 1;
#if defined(_WIN32)
    if (_setmode(_fileno(stdout), _O_BINARY) == -1)
        return 1;
#endif
    for (const auto& [name, line] : lines) {
        if (std::fwrite(line.data(), 1, line.size(), stdout) != line.size())
            return 1;
    }
    return std::fflush(stdout) == 0 ? 0 : 1;
}
