use std::env;
use std::fs;
use std::path::PathBuf;
use std::process::Command;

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
        .archiver(archiver.clone())
        .include(libnx_include)
        .file("src/hiddbg_bridge.c")
        .flag("-D__SWITCH__")
        .flag("-march=armv8-a+crc+crypto")
        .flag("-mtune=cortex-a57")
        .warnings(true)
        .compile("3dswitch_hiddbg_bridge");

    // The Rust nx runtime already defines the Switch entrypoint (_start).
    // libnx.a also contains switch_crt0.o, which defines a second _start.
    // Build a private copy without that one CRT object, leaving all libnx APIs
    // used by the C bridge available to the final linker.
    let out_dir = PathBuf::from(
        env::var_os("OUT_DIR").expect("Cargo não definiu OUT_DIR"),
    );
    let libnx_archive = libnx_lib.join("libnx.a");
    if !libnx_archive.is_file() {
        panic!("Arquivo libnx.a não encontrado: {}", libnx_archive.display());
    }

    let filtered_archive = out_dir.join("libnx_nocrt0.a");
    fs::copy(&libnx_archive, &filtered_archive)
        .expect("Não foi possível copiar libnx.a para OUT_DIR");

    let remove_crt0 = Command::new(&archiver)
        .arg("d")
        .arg(&filtered_archive)
        .arg("switch_crt0.o")
        .status()
        .expect("Não foi possível executar aarch64-none-elf-ar");
    if !remove_crt0.success() {
        panic!("Falha ao remover switch_crt0.o da cópia privada de libnx.a");
    }

    let members = Command::new(&archiver)
        .arg("t")
        .arg(&filtered_archive)
        .output()
        .expect("Não foi possível verificar a cópia filtrada de libnx.a");
    if !members.status.success() {
        panic!("Não foi possível listar os objetos da cópia filtrada de libnx.a");
    }
    let member_list = String::from_utf8_lossy(&members.stdout);
    if member_list.lines().any(|member| member.trim() == "switch_crt0.o") {
        panic!("switch_crt0.o ainda está presente na cópia filtrada de libnx.a");
    }

    println!("cargo:rustc-link-search=native={}", out_dir.display());
    println!("cargo:rustc-link-search=native={}", libnx_lib.display());
    println!("cargo:rustc-link-arg=-lnx_nocrt0");
    println!("cargo:rerun-if-changed=src/hiddbg_bridge.c");
    println!("cargo:rerun-if-changed={}", libnx_archive.display());
    println!("cargo:rerun-if-env-changed=DEVKITPRO");
}
