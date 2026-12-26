#!/usr/bin/env bash
set -euo pipefail

# Reproduces Laminar Sort v2 functionality/safety tests, scanner ablation,
# and multi-type/multi-size benchmarks inside Voultapher/sort-research-rs.
#
# Usage:
#   ./reproduce.sh [workdir] [--test-only | --ablation | --multi | --all]
#
# Defaults: workdir=./.work-sort-research-rs, mode=--all

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
WORKDIR="${1:-$SCRIPT_DIR/.work-sort-research-rs}"
MODE="${2:---all}"
PINNED_REV="09d4de4d9d840a28d6b36456dc2b9a54838ffdcc"

if [ ! -d "$WORKDIR/.git" ]; then
    echo "==> Cloning Voultapher/sort-research-rs @ $PINNED_REV into $WORKDIR"
    git clone https://github.com/Voultapher/sort-research-rs.git "$WORKDIR"
    git -C "$WORKDIR" checkout "$PINNED_REV"
fi

# Remove pinned nightly toolchain file and update abort_immediate() for modern Rust.
rm -f "$WORKDIR/rust-toolchain.toml"
python3 - "$WORKDIR" "$REPO_ROOT" "$SCRIPT_DIR" <<'PYEOF'
import os, pathlib, shutil, sys

work = pathlib.Path(sys.argv[1])
repo = pathlib.Path(sys.argv[2])
kit = pathlib.Path(sys.argv[3])

# 1. Patch intrinsics::abort_immediate() / intrinsics::abort() -> std::process::abort() in local ipnsort copy for Rust >= 1.85.
for p in (work / "ipnsort" / "src").rglob("*.rs"):
    txt = p.read_text()
    new_txt = txt.replace("intrinsics::abort_immediate()", "std::process::abort()").replace(
        "intrinsics::abort()", "std::process::abort()"
    )
    if new_txt != txt:
        p.write_text(new_txt)

# 1b. If clang++ is unavailable, fall back CLANG_PATH in build.rs to g++ (or $CXX).
if shutil.which("clang++") is None:
    fallback_cxx = os.environ.get("CXX") or shutil.which("g++") or "c++"
    brs = work / "build.rs"
    txt = brs.read_text()
    if 'const CLANG_PATH: &str = "clang++";' in txt:
        brs.write_text(txt.replace('const CLANG_PATH: &str = "clang++";', f'const CLANG_PATH: &str = "{fallback_cxx}";', 1))

# 1c. Vendor glidesort-0.1.2 with std::process::abort() when present in cargo cache (for Rust >= 1.101).
glidesort_dir = work / "vendor-glidesort"
if not glidesort_dir.exists():
    cargo_home = pathlib.Path(os.environ.get("CARGO_HOME", pathlib.Path.home() / ".cargo"))
    matches = sorted(cargo_home.glob("registry/src/*/glidesort-0.1.2"))
    if matches:
        shutil.copytree(matches[0], glidesort_dir)
        util_rs = glidesort_dir / "src" / "util.rs"
        util_rs.write_text(util_rs.read_text().replace("core::intrinsics::abort();", "std::process::abort();"))
        ct = work / "Cargo.toml"
        if "vendor-glidesort" not in ct.read_text():
            ct.write_text(ct.read_text() + '\n[patch.crates-io]\nglidesort = { path = "vendor-glidesort" }\n')

# 2. Copy C++ FFI wrappers and point #include to this repo's laminar_sort.hpp.
header = str(repo / "cpp" / "include" / "laminar_sort.hpp")
for name in ("cpp_laminar.cpp", "cpp_laminar_no_heap.cpp"):
    src = (kit / name).read_text().replace('#include "laminar_sort.hpp"', f'#include "{header}"')
    (work / "src" / "cpp" / name).write_text(src)

# 3. Copy Rust FFI module wrappers.
(work / "src" / "unstable" / "cpp_laminar.rs").write_text(
    'ffi_sort_impl!("cpp_laminar_unstable", laminar_unstable);\n'
)
(work / "src" / "unstable" / "cpp_laminar_no_heap.rs").write_text(
    'ffi_sort_impl!("cpp_laminar_no_heap_unstable", laminar_no_heap_unstable);\n'
)

# 4. Wire into Cargo.toml, build.rs, src/unstable/mod.rs, benches/modules/sort.rs, tests/main.rs.
def ensure_after(path, anchor, block, sentinel):
    txt = path.read_text()
    if sentinel in txt:
        return
    assert anchor in txt, f"anchor not found in {path}: {anchor!r}"
    path.write_text(txt.replace(anchor, anchor + "\n" + block, 1))

ensure_after(
    work / "Cargo.toml",
    "cpp_pdqsort = []",
    "cpp_laminar = []\ncpp_laminar_no_heap = []",
    "cpp_laminar = []",
)

ensure_after(
    work / "build.rs",
    'fn build_and_link_cpp_pdqsort() {}',
    f'''
#[cfg(feature = "cpp_laminar")]
fn build_and_link_cpp_laminar() {{
    println!("cargo:rerun-if-changed={header}");
    build_and_link_cpp_sort("cpp_laminar", None);
}}

#[cfg(not(feature = "cpp_laminar"))]
fn build_and_link_cpp_laminar() {{}}

#[cfg(feature = "cpp_laminar_no_heap")]
fn build_and_link_cpp_laminar_no_heap() {{
    println!("cargo:rerun-if-changed={header}");
    build_and_link_cpp_sort("cpp_laminar_no_heap", None);
}}

#[cfg(not(feature = "cpp_laminar_no_heap"))]
fn build_and_link_cpp_laminar_no_heap() {{}}''',
    "fn build_and_link_cpp_laminar()",
)

ensure_after(
    work / "build.rs",
    "    build_and_link_cpp_pdqsort();",
    "    build_and_link_cpp_laminar();\n    build_and_link_cpp_laminar_no_heap();",
    "    build_and_link_cpp_laminar();",
)

ensure_after(
    work / "src" / "unstable" / "mod.rs",
    "pub mod cpp_pdqsort;",
    '''
#[cfg(feature = "cpp_laminar")]
pub mod cpp_laminar;

#[cfg(feature = "cpp_laminar_no_heap")]
pub mod cpp_laminar_no_heap;''',
    "pub mod cpp_laminar;",
)

ensure_after(
    work / "benches" / "modules" / "sort.rs",
    "    bench_inst!(unstable::cpp_pdqsort);",
    '''
    #[cfg(feature = "cpp_laminar")]
    bench_inst!(unstable::cpp_laminar);

    #[cfg(feature = "cpp_laminar_no_heap")]
    bench_inst!(unstable::cpp_laminar_no_heap);''',
    "bench_inst!(unstable::cpp_laminar);",
)

(work / "tests" / "cpp_laminar.rs").write_text(
    '#[cfg(feature = "cpp_laminar")]\n'
    'sort_test_tools::instantiate_sort_tests!(sort_research_rs::unstable::cpp_laminar::SortImpl);\n'
)
(work / "tests" / "cpp_laminar_no_heap.rs").write_text(
    '#[cfg(feature = "cpp_laminar_no_heap")]\n'
    'sort_test_tools::instantiate_sort_tests!(sort_research_rs::unstable::cpp_laminar_no_heap::SortImpl);\n'
)

# 5. Copy example harnesses.
(work / "examples").mkdir(exist_ok=True)
shutil.copy2(kit / "ablation.rs", work / "examples" / "ablation.rs")
shutil.copy2(kit / "multi_type_size.rs", work / "examples" / "multi_type_size.rs")
PYEOF

cd "$WORKDIR"
export RUSTC_BOOTSTRAP=1

if [ "$MODE" = "--test-only" ] || [ "$MODE" = "--all" ]; then
    echo "==> Running sort-research-rs functionality & safety tests (FFI-supported types)"
    cargo test --release --test cpp_laminar --test cpp_laminar_no_heap --features cpp_laminar,cpp_laminar_no_heap -- --skip cell_i32 --skip correct_string_ --skip stability_string_ --skip panic_retain_orig_set_string_ --skip deterministic_string_ --skip self_cmp_string_ --skip violate_ord_retain_orig_set_string_ --skip u128 --skip observable_is_less --skip dyn_val --skip basic
fi

if [ "$MODE" = "--ablation" ] || [ "$MODE" = "--all" ]; then
    echo "==> Running scanner ablation & ipnsort composability study (u64, n=1M)"
    cargo run --release --example ablation --features cpp_laminar,cpp_laminar_no_heap,rust_dmsort,rust_glidesort
fi

if [ "$MODE" = "--multi" ] || [ "$MODE" = "--all" ]; then
    echo "==> Running multi-type & size-scaling SOTA matrix"
    cargo run --release --example multi_type_size --features cpp_laminar,cpp_laminar_no_heap,rust_dmsort,rust_glidesort,c_crumsort,cpp_pdqsort,cpp_std_sys
fi
