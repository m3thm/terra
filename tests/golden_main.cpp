#include "golden.h"
#include "terra/core/generator_version.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

namespace fs = std::filesystem;
using Lines = std::map<std::string, std::string>;

namespace {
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
        if (path.extension() == ".txt" && !files.contains(path.filename().string())) {
            std::fprintf(stderr, "Unexpected reference: %s\n", path.filename().string().c_str());
            return false;
        }
    }
    return !ec;
}
} // namespace

int main(int argc, char** argv) {
    if (argc > 2)
        return 2;
    const std::string arg = argc == 2 ? argv[1] : "";
    if (arg == "--generator-version") {
        std::printf("%u\n", static_cast<unsigned>(terra::kGeneratorVersion));
        return 0;
    }
    const auto mode = argc == 1                                  ? mode_from_env()
                      : (arg == "--print" || arg == "--nightly") ? "print"
                      : arg == "--check"                         ? "check"
                                                                 : "invalid";
    if (mode != "check" && mode != "print" && mode != "update") {
        std::fprintf(stderr, "Expected --check, --nightly or --print\n");
        return 2;
    }
    Lines lines;
    for (const auto run :
         {terra::test::algebra_sweep, terra::test::decimal_sweep, terra::test::config_sweep,
          terra::test::hash_sweep, terra::test::counter_sweep, terra::test::helpers_sweep,
          terra::test::parallel_sweep, terra::test::splitmix_sweep, terra::test::xoshiro_sweep}) {
        auto line = run();
        const auto pos = line.find("  ");
        if (line.empty() || pos == std::string::npos ||
            !lines.emplace(line.substr(0, pos), line).second) {
            std::fprintf(stderr, "Failed or duplicate golden case\n");
            return 1;
        }
    }
    for (const auto& line : terra::test::math_sweeps(arg == "--nightly")) {
        const auto pos = line.find("  ");
        if (pos == std::string::npos || !lines.emplace(line.substr(0, pos), line).second)
            return 1;
    }

    for (const auto& line : terra::test::noise_sweeps()) {
        const auto pos = line.find("  ");
        if (pos == std::string::npos || !lines.emplace(line.substr(0, pos), line).second)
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
