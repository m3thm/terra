#!/usr/bin/env python3
"""Disposable-repository checks for Git revision tracking and install guards."""
import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

COPY_FILES = (
    "CMakeLists.txt",
    "README.md",
    "LICENSE",
    "NOTICE",
    "THIRD_PARTY_NOTICES.md",
)
COPY_DIRS = ("include", "src", "third_party")
REVISION = re.compile(r'#define TERRA_CORE_REVISION "([0-9a-f]{40})"')


def fail(message):
    raise SystemExit(f"FAIL: {message}")


def run(cmd, *, cwd=None, check=True):
    cmd = [str(x) for x in cmd]
    result = subprocess.run(
        cmd, cwd=cwd, text=True, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, check=False)
    if check and result.returncode != 0:
        print(result.stdout)
        fail(f"command failed ({result.returncode}): {' '.join(cmd)}")
    return result


class Git:
    def __init__(self, executable):
        self.executable = executable

    def __call__(self, repo, *args, check=True):
        return run([self.executable, "-C", repo, *args], check=check)

    def out(self, repo, *args):
        return self(repo, *args).stdout.strip()


def copy_source(source, destination):
    destination.mkdir(parents=True)
    for name in COPY_FILES:
        path = source / name
        if not path.is_file():
            fail(f"missing source file: {path}")
        shutil.copy2(path, destination / name)
    for name in COPY_DIRS:
        path = source / name
        if not path.is_dir():
            fail(f"missing source directory: {path}")
        shutil.copytree(path, destination / name)


def init_repo(git, source, repo):
    copy_source(source, repo)
    git(repo, "init", "-q")
    git(repo, "config", "user.name", "Terra Revision Test")
    git(repo, "config", "user.email", "revision-test@example.invalid")
    git(repo, "config", "commit.gpgsign", "false")
    git(repo, "config", "core.autocrlf", "false")
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", "Initial revision test tree")
    return git.out(repo, "symbolic-ref", "--short", "HEAD")


def commit_readme(git, repo, message):
    readme = repo / "README.md"
    text = readme.read_text(encoding="utf-8")
    readme.write_text(text + f"\n{message}\n", encoding="utf-8")
    git(repo, "add", "README.md")
    git(repo, "commit", "-q", "-m", message)
    return git.out(repo, "rev-parse", "HEAD")


def configure(cmake, source, build, extra=()):
    return run([
        cmake, "-S", source, "-B", build, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", *extra,
    ], check=False)


def require_configure(cmake, source, build, label, extra=()):
    result = configure(cmake, source, build, extra)
    if result.returncode != 0:
        print(result.stdout)
        fail(f"{label}: configure failed")
    print(f"PASS {label}: configured")


def configured_revision(build, label):
    header = build / "generated/terra/core/build_version.h"
    if not header.is_file():
        fail(f"{label}: generated build_version.h is missing")
    match = REVISION.search(header.read_text(encoding="utf-8"))
    if not match:
        fail(f"{label}: generated build_version.h has no revision")
    return match.group(1)


def require_revision(build, expected, label):
    actual = configured_revision(build, label)
    if actual != expected:
        fail(f"{label}: configured revision {actual}, expected {expected}")
    print(f"PASS {label}: revision {expected}")


def refresh_or_reject(cmake, git, repo, build, expected, label):
    result = run([
        cmake, "--build", build, "--target", "terra_verify_revision",
    ], check=False)
    if result.returncode == 0:
        require_revision(build, expected, label)
        print(f"PASS {label}: automatically refreshed")
        return
    if "Terra Core source revision changed" not in result.stdout:
        print(result.stdout)
        fail(f"{label}: build neither refreshed nor rejected with the expected message")
    require_configure(cmake, repo, build, f"{label} reconfigure")
    require_revision(build, expected, label)
    print(f"PASS {label}: stale build rejected, then refreshed after reconfigure")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--git", default="git")
    args = parser.parse_args()

    cmake = shutil.which(args.cmake)
    if not cmake:
        fail(f"cmake was not found: {args.cmake}")
    git_executable = shutil.which(args.git)
    if not git_executable:
        fail(f"git was not found: {args.git}")
    git = Git(git_executable)

    source = Path(__file__).resolve().parents[2]
    with tempfile.TemporaryDirectory(
            prefix="terra-revision-", ignore_cleanup_errors=True) as temporary:
        root = Path(temporary)
        repo = root / "repo"
        initial_branch = init_repo(git, source, repo)
        initial = git.out(repo, "rev-parse", "HEAD")

        build = root / "build"
        require_configure(cmake, repo, build, "clean checkout")
        require_revision(build, initial, "clean checkout revision")

        commit1 = commit_readme(git, repo, "README-only commit")
        refresh_or_reject(cmake, git, repo, build, commit1, "README-only commit")

        git(repo, "checkout", "-q", "-b", "revision-feature")
        commit2 = commit_readme(git, repo, "Feature branch commit")
        refresh_or_reject(
            cmake, git, repo, build, commit2, "new branch and commit")
        git(repo, "checkout", "-q", initial_branch)
        refresh_or_reject(
            cmake, git, repo, build, commit1, "branch switch")

        git(repo, "checkout", "-q", "--detach", commit2)
        refresh_or_reject(
            cmake, git, repo, build, commit2, "detached HEAD switch")
        git(repo, "checkout", "-q", "--detach", commit1)
        refresh_or_reject(
            cmake, git, repo, build, commit1, "detached HEAD switch back")

        git(repo, "checkout", "-q", initial_branch)
        git(repo, "pack-refs", "--all")
        packed_build = root / "build-packed"
        require_configure(cmake, repo, packed_build, "packed references")
        require_revision(packed_build, commit1, "packed references revision")
        commit3 = commit_readme(git, repo, "Packed reference commit")
        refresh_or_reject(
            cmake, git, repo, packed_build, commit3, "packed references commit")

        install_build = root / "build-install"
        require_configure(cmake, repo, install_build, "stale install setup")
        require_revision(install_build, commit3, "stale install setup revision")
        run([cmake, "--build", install_build, "--target", "terra_core"])
        commit4 = commit_readme(git, repo, "Stale install commit")
        stale_prefix = root / "stale-prefix"
        result = run([
            cmake, "--install", install_build, "--prefix", stale_prefix,
        ], check=False)
        if result.returncode == 0:
            fail("direct install from a stale build succeeded")
        if "Terra Core source revision changed" not in result.stdout:
            print(result.stdout)
            fail("stale install failed without the expected revision message")
        if stale_prefix.exists() and any(stale_prefix.rglob("*")):
            fail("stale install wrote package files before rejecting")
        print("PASS stale install rejected before writing files")

        # Refresh only package metadata. The static archive still belongs to commit3.
        require_configure(cmake, repo, install_build, "configure without rebuild")
        require_revision(install_build, commit4, "new package metadata")
        install = [cmake, "--install", install_build, "--prefix", stale_prefix]

        def expect_rejection(message):
            result = run(install, check=False)
            if result.returncode == 0 or message not in result.stdout:
                print(result.stdout)
                fail(f"expected install rejection: {message}")
            if any(path.is_file() for path in stale_prefix.rglob("*")):
                fail("rejected install wrote package files")

        expect_rejection("Stale Core archive")
        run([cmake, "--build", install_build, "--target", "terra_core"])
        stamp, = (install_build / "src").glob("*.revision")
        saved = stamp.read_bytes()
        stamp.unlink()
        expect_rejection("Missing Core archive or build stamp")
        stamp.write_bytes(saved)
        archive = stamp.with_suffix("")
        original = archive.read_bytes()
        archive.write_bytes(original + b"changed")
        expect_rejection("Stale Core archive")
        archive.write_bytes(original)
        run(install)
        targets, = stale_prefix.rglob("TerraCoreTargets.cmake")
        if commit4 not in targets.read_text(encoding="utf-8"):
            fail("rebuilt install exported the wrong revision")
        installed, = stale_prefix.rglob(archive.name)
        if installed.read_bytes() != original:
            fail("installed library differs from the rebuilt archive")
        print("PASS stale, missing and altered builds rejected, rebuilt install verified")

        archive_source = root / "archive-src"
        copy_source(source, archive_source)
        archive_build = root / "archive-build"
        require_configure(
            cmake, archive_source, archive_build, "Git-free archive with SHA",
            [f"-DTERRA_CORE_SOURCE_REVISION={commit4}"])
        require_revision(
            archive_build, commit4, "Git-free archive supplied revision")
        run([cmake, "--build", archive_build, "--parallel"])
        archive_prefix = root / "archive-prefix"
        run([cmake, "--install", archive_build, "--prefix", archive_prefix])
        if not archive_prefix.is_dir() or not any(archive_prefix.rglob("*")):
            fail("Git-free archive install produced no files")
        print("PASS Git-free archive with supplied SHA built and installed")

        missing_build = root / "archive-missing"
        result = configure(cmake, archive_source, missing_build)
        if result.returncode == 0:
            fail("Git-free archive without source identity configured")
        if "Missing source identity" not in result.stdout:
            print(result.stdout)
            fail("Git-free archive failure lacks the missing-identity diagnostic")
        print("PASS Git-free archive without SHA rejected")

    print("PASS revision checks: clean, commits, branches, detached, packed, stale install, Git-free archive")


if __name__ == "__main__":
    main()
