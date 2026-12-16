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

fn find_library_dir(compiler: &PathBuf, library: &str) -> PathBuf {
    let output = Command::new(compiler)
        .arg(format!("-print-file-name={library}"))
        .output()
        .unwrap_or_else(|error| panic!("Não foi possível localizar {library}: {error}"));

    if !output.status.success() {
        panic!("O compilador falhou ao localizar {library}");
    }

    let resolved = String::from_utf8_lossy(&output.stdout).trim().to_owned();
    let path = PathBuf::from(&resolved);
    if resolved == library || !path.is_file() {
        panic!("Biblioteca {library} não encontrada pelo compilador (resposta: {resolved})");
    }

    path.parent()
        .expect("Caminho da biblioteca sem diretório pai")
        .to_path_buf()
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

    let libgcc_lib = find_library_dir(&compiler, "libgcc.a");

    cc::Build::new()
        .compiler(compiler.clone())
        .archiver(archiver.clone())
        .include(&libnx_include)
        // libnx BSD headers are also included as <kernel/...> and <sf/...>.
        .include(libnx_include.join("switch"))
        .file("src/hiddbg_bridge.c")
        .file("src/bsd_freestanding.c")
        // The freestanding target has no PT_TLS segment. The local BSD module
        // uses process-global status values and is confined to the main thread.
        .flag("-D__SWITCH__")
        .flag("-march=armv8-a+crc+crypto")
        .flag("-mtune=cortex-a57")
        .flag("-mtp=soft")
        .flag("-fPIC")
        .flag("-ffunction-sections")
        .flag("-fdata-sections")
        .warnings(true)
        .compile("3dswitch_hiddbg_bridge");

    // The Rust nx runtime already defines _start, so remove switch_crt0.o.
    // libnx's bsd.o has STT_TLS status values but this target has no PT_TLS;
    // bsd_freestanding.c provides the same service wrapper without TLS.
    // Only this private copy is filtered; the devkitPro installation is untouched.
    let out_dir = PathBuf::from(
        env::var_os("OUT_DIR").expect("Cargo não definiu OUT_DIR"),
    );
    let libnx_archive = libnx_lib.join("libnx.a");
    if !libnx_archive.is_file() {
        panic!("Arquivo libnx.a não encontrado: {}", libnx_archive.display());
    }

    let filtered_archive = out_dir.join("libnx_rust_runtime.a");
    fs::copy(&libnx_archive, &filtered_archive)
        .expect("Não foi possível copiar libnx.a para OUT_DIR");

    for member in ["switch_crt0.o", "bsd.o"] {
        let removed = Command::new(&archiver)
            .arg("d")
            .arg(&filtered_archive)
            .arg(member)
            .status()
            .expect("Não foi possível executar aarch64-none-elf-ar");
        if !removed.success() {
            panic!("Falha ao remover {member} da cópia privada de libnx.a");
        }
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
    if member_list.lines().any(|member| {
        ["switch_crt0.o", "bsd.o"].contains(&member.trim())
    }) {
        panic!("switch_crt0.o ou bsd.o ainda está presente na cópia privada de libnx.a");
    }

    // The default libnx allocator delegates to newlib malloc/free. The Rust nx
    // runtime provides strong __libnx_* hooks backed by its initialized heap,
    // so neither libc nor libsysbase needs to be linked for this raw-BSD bridge.
    println!("cargo:rustc-link-search=native={}", out_dir.display());
    println!("cargo:rustc-link-search=native={}", libnx_lib.display());
    println!("cargo:rustc-link-search=native={}", libgcc_lib.display());
    println!("cargo:rustc-link-arg=--start-group");
    println!("cargo:rustc-link-arg=-lnx_rust_runtime");
    println!("cargo:rustc-link-arg=-lgcc");
    println!("cargo:rustc-link-arg=--end-group");
    println!("cargo:rerun-if-changed=src/hiddbg_bridge.c");
    println!("cargo:rerun-if-changed=src/bsd_freestanding.c");
    println!("cargo:rerun-if-changed=src/main.rs");
    println!("cargo:rerun-if-changed={}", libnx_archive.display());
    println!("cargo:rerun-if-env-changed=DEVKITPRO");
}
