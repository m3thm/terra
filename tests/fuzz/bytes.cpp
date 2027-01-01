#include "terra/core/bytes.h"
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    terra::ByteReader r(std::as_bytes(std::span(data, size)));
    while (r.remaining()) {
        const auto op = r.get_u8().value();
        const auto before = r.remaining();
        bool ok = false;
        switch (op % 10) {
        case 0:
            ok = r.get_varint().has_value();
            break;
        case 1:
            ok = r.get_zigzag().has_value();
            break;
        case 2:
            ok = r.get_string().has_value();
            break;
        case 3:
            ok = r.get_u16().has_value();
            break;
        case 4:
            ok = r.get_u32().has_value();
            break;
        case 5:
            ok = r.get_u64().has_value();
            break;
        case 6:
            ok = r.get_i64().has_value();
            break;
        case 7:
            ok = r.get_f32().has_value();
            break;
        case 8:
            ok = r.get_f64().has_value();
            break;
        default:
            ok = r.get_bytes(op).has_value();
            break;
        }
        if (ok ? r.remaining() >= before : r.remaining() != before)
            std::abort();
    }
    return 0;
}
