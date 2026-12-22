#include "terra/config/config.h"
#include <fstream>

namespace {
bool save(const char* path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    return file.good();
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3)
        return 2;
    const auto md = terra::config::describe_schema_markdown();
    const auto schema = terra::config::export_json_schema();
    if (!md || !schema)
        return 1;
    return save(argv[1], md.value()) && save(argv[2], schema.value()) ? 0 : 1;
}
