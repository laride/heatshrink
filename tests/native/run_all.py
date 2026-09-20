#!/usr/bin/env python3
"""Native host test suite for heatshrink.

Runs the full matrix of sanitised GCC builds, exercising every Kconfig-visible
option on the host.  Replaces the former run.sh.

Usage:
    python3 run_all.py              # run every test category
    python3 run_all.py -k roundtrip # run only matching categories
    python3 run_all.py -l           # list available categories
"""

from __future__ import annotations

import argparse
import itertools
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
NATIVE = ROOT / "tests" / "native"
CC = os.environ.get("CC", "gcc")
SANITIZER_FLAGS = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]

def _sanitizer_env(**extra: str) -> dict[str, str]:
    env = {k: v for k, v in os.environ.items() if k != "LD_PRELOAD"}
    env["ASAN_OPTIONS"] = "detect_leaks=0"
    env.update(extra)
    return env

ASAN_ENV = _sanitizer_env()


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def _compile(
    build_dir: Path,
    sources: list[Path | str],
    output: str,
    *,
    opt: str = "-O2",
    extra_flags: list[str] | None = None,
    includes: list[Path] | None = None,
) -> Path:
    out = build_dir / output
    cmd = [CC, opt, "-g"] + SANITIZER_FLAGS
    if extra_flags:
        cmd += extra_flags
    for inc in includes or [ROOT / "include"]:
        cmd += ["-I", str(inc)]
    cmd += [str(s) for s in sources]
    cmd += ["-o", str(out)]
    subprocess.check_call(cmd)
    return out


def _run(binary: Path, *, env: dict[str, str] | None = None) -> str:
    r = subprocess.run(
        [str(binary)], capture_output=True, text=True,
        env=env if env is not None else ASAN_ENV,
    )
    if r.returncode != 0:
        sys.stderr.write(r.stderr)
        r.check_returncode()
    return r.stdout


def _expect_fail(cmd: list[str | Path], *, pattern: str,
                 env: dict[str, str] | None = None) -> None:
    r = subprocess.run(
        [str(c) for c in cmd], capture_output=True, text=True,
        env=env if env is not None else ASAN_ENV,
    )
    combined = r.stdout + r.stderr
    assert r.returncode != 0, f"expected failure: {cmd}"
    assert re.search(pattern, combined), (
        f"expected /{pattern}/ in:\n{combined}"
    )


def _static_flags(alloc: str) -> list[str]:
    return ["-DHEATSHRINK_DYNAMIC_ALLOC=0"] if alloc == "static" else []


# ---------------------------------------------------------------------------
# Test categories
# ---------------------------------------------------------------------------

def test_decoder(bd: Path) -> None:
    """Decoder boundary streams: allocation × fast_copy × simd_layout."""
    for alloc, fc, sl in itertools.product(("dynamic", "static"), (0, 1), (0, 1)):
        b = _compile(bd,
            [ROOT / "heatshrink_decoder.c", NATIVE / "decoder_boundary.c"],
            "test_decoder",
            extra_flags=["-Wall", "-Wextra", "-Werror",
                         f"-DHEATSHRINK_FAST_BACKREF_COPY={fc}",
                         f"-DHEATSHRINK_SIMD_BACKREF_COPY={sl}"]
                        + _static_flags(alloc))
        _run(b)
    print("  decoder boundary streams passed")


def test_roundtrip(bd: Path) -> dict[str, str]:
    """Roundtrip encode/decode: allocation × bit_writer × bulk_copy × fast_match."""
    sources = [ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c",
               NATIVE / "roundtrip.c"]
    indexed_digest: dict[str, str] = {}
    for alloc in ("dynamic", "static"):
        baseline = ""
        for bw, fc, fm in itertools.product((0, 1), (0, 1), (0, 1)):
            b = _compile(bd, sources, "test_roundtrip",
                extra_flags=[f"-DHEATSHRINK_FAST_BACKREF_COPY={fc}",
                             f"-DHEATSHRINK_FAST_MATCH={fm}",
                             f"-DHEATSHRINK_FAST_BIT_WRITER={bw}"]
                            + _static_flags(alloc))
            result = _run(b).strip()
            digest = result.split(": ")[-1]
            print(f"  {alloc} writer={bw} bulk={fc} match={fm} {result}")
            if not baseline:
                baseline = digest
            elif digest != baseline:
                raise RuntimeError(f"compressed output changed: {result}")
        indexed_digest[alloc] = baseline
    return indexed_digest


def test_simd_layout(bd: Path) -> None:
    """SIMD-aligned window layout with both allocation modes."""
    sources = [ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c",
               NATIVE / "roundtrip.c"]
    for alloc in ("dynamic", "static"):
        b = _compile(bd, sources, "test_simd_layout",
            extra_flags=["-DHEATSHRINK_SIMD_BACKREF_COPY=1",
                         "-DHEATSHRINK_FAST_BACKREF_COPY=1"]
                        + _static_flags(alloc))
        _run(b)
    print("  SIMD layout roundtrips passed")


def test_no_index(bd: Path, indexed_digest: dict[str, str]) -> None:
    """Index-disabled roundtrip must match indexed output byte-for-byte."""
    sources = [ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c",
               NATIVE / "roundtrip.c"]
    for alloc in ("dynamic", "static"):
        b = _compile(bd, sources, "test_no_index",
            extra_flags=["-DHEATSHRINK_USE_INDEX=0",
                         "-DHEATSHRINK_FAST_BACKREF_COPY=1"]
                        + _static_flags(alloc))
        result = _run(b).strip()
        digest = result.split(": ")[-1]
        print(f"  {alloc} no-index {result}")
        if digest != indexed_digest[alloc]:
            raise RuntimeError(
                f"indexed/linear-scan output differ ({alloc})")


def test_search_limit(bd: Path) -> None:
    """Bounded match search with and without the index."""
    sources = [ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c",
               NATIVE / "roundtrip.c"]
    for index in (0, 1):
        b = _compile(bd, sources, "test_limited",
            extra_flags=[f"-DHEATSHRINK_USE_INDEX={index}",
                         "-DHEATSHRINK_MATCH_SEARCH_LIMIT=4",
                         "-DHEATSHRINK_FAST_BACKREF_COPY=1"])
        _run(b)
    print("  search-limit roundtrips passed")


def test_max_window(bd: Path) -> None:
    """Largest window (W=15) with dynamic and static allocation."""
    sources = [ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c",
               NATIVE / "roundtrip.c"]
    b = _compile(bd, sources, "test_w15",
        extra_flags=["-DHEATSHRINK_TEST_W15",
                     "-DHEATSHRINK_TEST_LEN=40000",
                     "-DHEATSHRINK_FAST_BACKREF_COPY=1"])
    _run(b)

    cfg = bd / "config"
    cfg.mkdir(exist_ok=True)
    (cfg / "sdkconfig.h").write_text(
        "#define CONFIG_HEATSHRINK_DYNAMIC_ALLOC 0\n"
        "#define CONFIG_HEATSHRINK_STATIC_INPUT_BUFFER_SIZE 32\n"
        "#define CONFIG_HEATSHRINK_STATIC_WINDOW_BITS 15\n"
        "#define CONFIG_HEATSHRINK_STATIC_LOOKAHEAD_BITS 4\n"
        "#define CONFIG_HEATSHRINK_USE_INDEX 1\n")
    b = _compile(bd, sources, "test_static_w15",
        extra_flags=["-DHEATSHRINK_TEST_LEN=40000",
                     "-DHEATSHRINK_FAST_BACKREF_COPY=1"],
        includes=[cfg, ROOT / "include"])
    _run(b)
    print("  max-window (W=15) tests passed")


def test_config_validation(bd: Path) -> None:
    """Invalid static window/lookahead combination must be rejected."""
    cfg = bd / "config_invalid"
    cfg.mkdir(exist_ok=True)
    (cfg / "sdkconfig.h").write_text(
        "#define CONFIG_HEATSHRINK_DYNAMIC_ALLOC 0\n"
        "#define CONFIG_HEATSHRINK_STATIC_INPUT_BUFFER_SIZE 32\n"
        "#define CONFIG_HEATSHRINK_STATIC_WINDOW_BITS 4\n"
        "#define CONFIG_HEATSHRINK_STATIC_LOOKAHEAD_BITS 4\n")
    r = subprocess.run(
        [CC, "-x", "c", "-fsyntax-only",
         f"-I{cfg}", f"-I{ROOT / 'include'}", "-"],
        input='#include "heatshrink_config.h"\n',
        capture_output=True, text=True)
    assert r.returncode != 0, "invalid static config was accepted"
    assert "lookahead bits must be" in r.stderr, f"unexpected: {r.stderr}"
    print("  config validation passed")


def test_cli_io(bd: Path) -> None:
    """CLI short-write buffer overflow and EINTR handling."""
    b = _compile(bd,
        [NATIVE / "cli_io.c",
         ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c"],
        "test_cli_io", opt="-O1")
    _run(b)
    print("  CLI I/O tests passed")


def test_malformed(bd: Path) -> None:
    """Malformed/truncated decoder input must not crash."""
    for fc in (0, 1):
        b = _compile(bd,
            [NATIVE / "malformed.c", ROOT / "heatshrink_decoder.c"],
            "test_malformed",
            extra_flags=[f"-DHEATSHRINK_FAST_BACKREF_COPY={fc}"])
        _run(b)
    print("  malformed-input decoder tests passed")


def test_cli_validation(bd: Path) -> None:
    """CLI rejects invalid parameters and round-trips files correctly."""
    cli = _compile(bd,
        [ROOT / "heatshrink.c",
         ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c"],
        "cli", opt="-O1")

    ubsan_env = _sanitizer_env(UBSAN_OPTIONS="halt_on_error=1")
    for op in ("-e", "-d"):
        _expect_fail(
            [cli, op, "-w", "32", "/dev/null", str(bd / "output")],
            pattern="failed to init", env=ubsan_env)

    for ibs in ("0", "65536", "70000", "-1", "12x"):
        _expect_fail(
            [cli, "-d", "-i", ibs, "/dev/null", str(bd / "output")],
            pattern="-i must be")

    plain = bd / "plain"
    packed = bd / "packed"
    unpacked = bd / "unpacked"
    plain.write_bytes((ROOT / "heatshrink_encoder.c").read_bytes()[:100_000])
    subprocess.check_call([str(cli), "-e", str(plain), str(packed)],
                          env=ASAN_ENV)
    subprocess.check_call([str(cli), "-d", "-i", "65535",
                           str(packed), str(unpacked)], env=ASAN_ENV)
    assert plain.read_bytes() == unpacked.read_bytes(), "CLI roundtrip mismatch"
    print("  CLI validation and roundtrip passed")


def test_alloc_hooks(bd: Path) -> None:
    """Custom allocator hooks receive matching sizes on free."""
    b = _compile(bd,
        [NATIVE / "alloc.c",
         ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c"],
        "test_alloc", opt="-O1",
        extra_flags=["-include", str(NATIVE / "alloc_hooks.h")])
    env = {k: v for k, v in os.environ.items() if k != "LD_PRELOAD"}
    _run(b, env=env)
    print("  allocator hook tests passed")


def test_static_override(bd: Path) -> None:
    """Static parameters set via -D flags without sdkconfig.h."""
    b = _compile(bd,
        [ROOT / "heatshrink_encoder.c", ROOT / "heatshrink_decoder.c",
         NATIVE / "roundtrip.c"],
        "test_static_override",
        extra_flags=["-DHEATSHRINK_DYNAMIC_ALLOC=0",
                     "-DHEATSHRINK_STATIC_WINDOW_BITS=10",
                     "-DHEATSHRINK_STATIC_LOOKAHEAD_BITS=5",
                     "-DHEATSHRINK_STATIC_INPUT_BUFFER_SIZE=3",
                     "-DHEATSHRINK_FAST_BACKREF_COPY=1"])
    _run(b)
    print("  static-override roundtrip passed")


def test_warnings(bd: Path) -> None:
    """Encoder and decoder compile warning-free, with and without debug logs."""
    for logs in (0, 1):
        for src in ("heatshrink_encoder.c", "heatshrink_decoder.c"):
            subprocess.check_call([
                CC, "-fsyntax-only",
                "-Wall", "-Wextra", "-Wimplicit-fallthrough", "-Werror",
                f"-DHEATSHRINK_DEBUGGING_LOGS={logs}",
                f"-I{ROOT / 'include'}", str(ROOT / src)])
    print("  warning-free compilation check passed")


# ---------------------------------------------------------------------------
# Registry — insertion order = execution order
# ---------------------------------------------------------------------------

CATEGORIES: dict[str, object] = {
    "decoder":           test_decoder,
    "roundtrip":         test_roundtrip,
    "simd_layout":       test_simd_layout,
    "no_index":          test_no_index,
    "search_limit":      test_search_limit,
    "max_window":        test_max_window,
    "config_validation": test_config_validation,
    "cli_io":            test_cli_io,
    "malformed":         test_malformed,
    "cli_validation":    test_cli_validation,
    "alloc_hooks":       test_alloc_hooks,
    "static_override":   test_static_override,
    "warnings":          test_warnings,
}

_NEEDS_DIGEST = {"no_index"}


def main() -> None:
    ap = argparse.ArgumentParser(description="Heatshrink native host tests")
    ap.add_argument("-k", "--filter",
                    help="run only categories whose name contains FILTER")
    ap.add_argument("-l", "--list", action="store_true",
                    help="list categories and exit")
    args = ap.parse_args()

    if args.list:
        for name, fn in CATEGORIES.items():
            print(f"  {name:20s} {(fn.__doc__ or '').split(chr(10))[0]}")
        return

    selected = {n: f for n, f in CATEGORIES.items()
                if args.filter is None or args.filter in n}
    if not selected:
        sys.exit(f"no categories match {args.filter!r}")

    bd = Path(tempfile.mkdtemp())
    try:
        indexed_digest: dict[str, str] = {}
        passed = 0
        for name, fn in selected.items():
            print(f"[{name}]")
            if name == "roundtrip":
                indexed_digest = fn(bd)
            elif name in _NEEDS_DIGEST:
                if not indexed_digest:
                    print("[roundtrip] (dependency)")
                    indexed_digest = test_roundtrip(bd)
                    passed += 1
                fn(bd, indexed_digest)
            else:
                fn(bd)
            passed += 1
        print(f"\nAll {passed} categories passed.")
    finally:
        shutil.rmtree(bd, ignore_errors=True)


if __name__ == "__main__":
    main()
