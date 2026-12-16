use std::env;
use std::path::PathBuf;

fn find_tool(root: &PathBuf, relative: &str, fallback: &str) -> PathBuf {
    let path = root.join(relative);
    if path.is_file() {
        return path;
    }

    let with_exe = PathBuf::from(format!("{}.exe", path.display()));
    if with_exe.is_file() {
        return with_exe;
    }

    PathBuf::from(fallback)
}

fn main() {
    let devkitpro = env::var("DEVKITPRO")
        .expect("DEVKITPRO precisa apontar para a instalação do devkitPro");

    let root = PathBuf::from(&devkitpro);
    let compiler = find_tool(
        &root,
        "devkitA64/bin/aarch64-none-elf-gcc",
        "aarch64-none-elf-gcc",
    );
    let archiver = find_tool(
        &root,
        "devkitA64/bin/aarch64-none-elf-ar",
        "aarch64-none-elf-ar",
    );
    let libnx_include = root.join("libnx/include");
    let libnx_lib = root.join("libnx/lib");

    if !libnx_include.is_dir() || !libnx_lib.is_dir() {
        panic!("Headers ou bibliotecas libnx não encontrados em DEVKITPRO");
    }

    cc::Build::new()
        .compiler(compiler)
        .archiver(archiver)
        .include(libnx_include)
        .file("src/hiddbg_bridge.c")
        .flag("-D__SWITCH__")
        .flag("-march=armv8-a+crc+crypto")
        .flag("-mtune=cortex-a57")
        .warnings(true)
        .compile("3dswitch_hiddbg_bridge");

    println!("cargo:rustc-link-search=native={}", libnx_lib.display());
    // Link libnx after Rust dependencies so nx's Rust _start is already defined.
    // Otherwise libnx.a pulls switch_crt0.o and defines a duplicate _start.
    println!("cargo:rustc-link-arg=-lnx");
    println!("cargo:rerun-if-changed=src/hiddbg_bridge.c");
    println!("cargo:rerun-if-env-changed=DEVKITPRO");
}
