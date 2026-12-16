use std::env;
use std::path::PathBuf;

fn main() {
    let devkitpro = env::var("DEVKITPRO")
        .expect("DEVKITPRO precisa apontar para a instalação do devkitPro");

    let root = PathBuf::from(&devkitpro);
    let compiler = root.join("devkitA64/bin/aarch64-none-elf-gcc");
    let archiver = root.join("devkitA64/bin/aarch64-none-elf-ar");
    let libnx_include = root.join("libnx/include");
    let libnx_lib = root.join("libnx/lib");

    if !compiler.is_file() {
        panic!("Compilador do Switch não encontrado: {}", compiler.display());
    }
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
    println!("cargo:rustc-link-lib=static=nx");
    println!("cargo:rerun-if-changed=src/hiddbg_bridge.c");
    println!("cargo:rerun-if-env-changed=DEVKITPRO");
}
