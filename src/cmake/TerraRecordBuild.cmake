# Keep the stamp private and bind it to the exact archive produced by the linker.
file(SHA256 "${archive}" digest)
file(WRITE "${archive}.revision" "${revision} ${digest}")
