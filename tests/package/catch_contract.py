"""Exercise the test-only Catch2 version boundary without downloading Catch2."""
from pathlib import Path
import subprocess
import tempfile


def main():
    source = Path(__file__).resolve().parents[2]
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        package = root / "prefix" / "lib" / "cmake" / "Catch2"
        package.mkdir(parents=True)
        subprocess.run([
            "cmake", "-S", str(source), "-B", str(root / "library"), "-G", "Ninja",
            "-DTERRA_CORE_BUILD_TESTS=OFF", "-DCMAKE_DISABLE_FIND_PACKAGE_Catch2=ON",
            "--no-warn-unused-cli",
        ], check=True)
        print("PASS ordinary library configuration without Catch2")
        # Stop on package selection, before any Catch2 targets are needed.
        marker = "TERRA_CATCH_PACKAGE_SELECTED"
        (package / "Catch2Config.cmake").write_text(
            f'message(FATAL_ERROR "{marker}")\n', encoding="utf-8")
        for version in ("3.7.0", "3.7.1"):
            (package / "Catch2ConfigVersion.cmake").write_text(
                f'set(PACKAGE_VERSION "{version}")\n'
                'if(NOT PACKAGE_VERSION VERSION_LESS PACKAGE_FIND_VERSION)\n'
                '  set(PACKAGE_VERSION_COMPATIBLE TRUE)\n'
                'endif()\n', encoding="utf-8")
            result = subprocess.run([
                "cmake", "-S", str(source), "-B", str(root / version), "-G", "Ninja",
                "-DTERRA_CORE_BUILD_TESTS=ON",
                f"-DCatch2_DIR={package.as_posix()}",
                f"-DCMAKE_FIND_ROOT_PATH={root.as_posix()}",
                "-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY",
            ], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            selected = marker in result.stdout
            rejected = all(word in result.stdout for word in
                           ("Catch2Config.cmake", "3.7.0", "3.7.1"))
            if (not result.returncode or selected != (version == "3.7.1")
                    or (not selected and not rejected)):
                raise SystemExit(result.stdout)
            print(f"PASS Catch2 {version} {'selected' if selected else 'rejected'}")


if __name__ == "__main__":
    main()
