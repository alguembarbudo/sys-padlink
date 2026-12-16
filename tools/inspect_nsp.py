#!/usr/bin/env python3
"""Inspect the PFS0/NSO/NPDM structure generated for the 3DSWITCH prototype.

This is a read-only structural validator. It does not install, modify, or sign
Nintendo Switch packages.
"""
from __future__ import annotations

import argparse
import hashlib
import struct
import sys
from pathlib import Path

EXPECTED_PROGRAM_ID = 0x430000000000ACDC
APPLICATION_ID_MIN = 0x0100000000010000
APPLICATION_ID_MAX = 0x01FFFFFFFFFFFFFF
EXPECTED_POOL_PARTITION = 2  # Atmosphere PoolPartition_System
EXPECTED_FS_FLAGS = 0x0000000000200000  # FsAccessFlag SdCard (bit 21)
EXPECTED_ACID_FAC_OFFSET = 0x240  # signature + complete Linkle Acid struct
EXPECTED_ACID_FAC_SIZE = 0x2C
EXPECTED_NAME = "3DSWITCH"
EXPECTED_SERVICES = {"bsd:s", "hid:dbg", "fsp-srv", "set:sys"}
EXPECTED_SYSCALLS = {
    0x01: "SetHeapSize",
    0x02: "SetMemoryPermission",
    0x06: "QueryMemory",
    0x07: "ExitProcess",
    0x08: "CreateThread",
    0x09: "StartThread",
    0x0A: "ExitThread",
    0x0B: "SleepThread",
    0x15: "CreateTransferMemory",
    0x16: "CloseHandle",
    0x18: "WaitSynchronization",
    0x1E: "GetSystemTick",
    0x1F: "ConnectToNamedPort",
    0x21: "SendSyncRequest",
    0x29: "GetInfo",
    0x45: "CreateEvent",
    0x51: "MapTransferMemory",
    0x52: "UnmapTransferMemory",
}


class InspectionError(Exception):
    pass


def need(condition: bool, message: str) -> None:
    if not condition:
        raise InspectionError(message)


def u32(data: bytes, offset: int) -> int:
    need(offset >= 0 and offset + 4 <= len(data), f"u32 fora dos limites em 0x{offset:X}")
    return struct.unpack_from("<I", data, offset)[0]


def u64(data: bytes, offset: int) -> int:
    need(offset >= 0 and offset + 8 <= len(data), f"u64 fora dos limites em 0x{offset:X}")
    return struct.unpack_from("<Q", data, offset)[0]


def c_string(data: bytes) -> str:
    return data.split(b"\0", 1)[0].decode("utf-8", errors="replace")


def parse_pfs0(blob: bytes) -> dict[str, bytes]:
    need(len(blob) >= 0x10, "PFS0 menor que o cabeçalho mínimo")
    need(blob[:4] == b"PFS0", "magic PFS0 ausente")
    count, string_size, reserved = struct.unpack_from("<III", blob, 4)
    need(count <= 128, f"quantidade suspeita de arquivos: {count}")

    table_end = 0x10 + count * 0x18
    string_start = (table_end + 0x1F) & ~0x1F
    string_end = string_start + string_size
    data_start = string_end

    need(table_end <= len(blob), "tabela PFS0 ultrapassa o arquivo")
    need(string_end <= len(blob), "tabela de nomes PFS0 ultrapassa o arquivo")

    print(f"PFS0: arquivos={count}, string_table=0x{string_size:X}, reserved=0x{reserved:X}")
    print(f"PFS0: início dos dados=0x{data_start:X}, tamanho total=0x{len(blob):X}")

    files: dict[str, bytes] = {}
    ranges: list[tuple[int, int, str]] = []

    for index in range(count):
        entry = 0x10 + index * 0x18
        offset, size, name_offset = struct.unpack_from("<QQQ", blob, entry)
        name_pos = string_start + name_offset
        need(name_pos < string_end, f"nome #{index} fora da string table")
        end_name = blob.find(b"\0", name_pos, string_end)
        need(end_name >= 0, f"nome #{index} sem terminador NUL")
        name = blob[name_pos:end_name].decode("utf-8", errors="strict")

        start_data = data_start + offset
        end_data = start_data + size
        need(start_data >= data_start and end_data <= len(blob),
             f"entrada {name!r} ultrapassa os limites do PFS0")
        need(name not in files, f"nome duplicado no PFS0: {name}")
        ranges.append((start_data, end_data, name))
        files[name] = blob[start_data:end_data]
        print(f"  [{index}] {name:<12} offset=0x{start_data:X} size={size:,} (0x{size:X})")

    ranges.sort()
    for previous, current in zip(ranges, ranges[1:]):
        need(previous[1] <= current[0],
             f"entradas PFS0 sobrepostas: {previous[2]} / {current[2]}")
    return files


def parse_services(aci: bytes, offset: int, size: int) -> tuple[set[str], set[str]]:
    need(offset + size <= len(aci), "lista de serviços ACI0 fora dos limites")
    raw = aci[offset:offset + size]
    accessed: set[str] = set()
    hosted: set[str] = set()
    cursor = 0

    while cursor < len(raw):
        descriptor = raw[cursor]
        cursor += 1
        length = (descriptor & 0x7F) + 1
        need(cursor + length <= len(raw), "descritor de serviço truncado")
        name = raw[cursor:cursor + length].decode("ascii", errors="strict")
        cursor += length
        (hosted if descriptor & 0x80 else accessed).add(name)

    return accessed, hosted


def parse_npdm(npdm: bytes) -> None:
    need(len(npdm) >= 0x80, "NPDM menor que o cabeçalho META")
    need(npdm[:4] == b"META", "magic META ausente")

    signature_generation = u32(npdm, 4)
    flags = npdm[12]
    priority = npdm[14]
    core = npdm[15]
    stack_size = u32(npdm, 28)
    name = c_string(npdm[32:48])
    aci_offset, aci_size, acid_offset, acid_size = struct.unpack_from("<IIII", npdm, 112)

    need(aci_offset + aci_size <= len(npdm), "região ACI0 fora do NPDM")
    need(acid_offset + acid_size <= len(npdm), "região ACID fora do NPDM")
    need(aci_offset >= acid_offset + acid_size, "regiões ACID/ACI0 sobrepostas")

    print("\nNPDM / META")
    print(f"  Nome: {name!r}")
    print(f"  Signature key generation: {signature_generation}")
    print(f"  Flags: 0x{flags:02X} (64-bit={bool(flags & 1)}, address_space={(flags >> 1) & 3})")
    print(f"  Main thread: prioridade={priority}, core={core}, stack=0x{stack_size:X}")
    print(f"  ACID: offset=0x{acid_offset:X}, size=0x{acid_size:X}")
    print(f"  ACI0: offset=0x{aci_offset:X}, size=0x{aci_size:X}")

    # cargo-nx/linkle emits the ACID signature (0x100 bytes), then the ACID body.
    need(acid_offset + 0x240 <= len(npdm), "bloco ACID curto demais")
    acid_signature = npdm[acid_offset:acid_offset + 0x100]
    acid_body = acid_offset + 0x100
    acid_magic = npdm[acid_body + 0x100:acid_body + 0x104]
    need(acid_magic == b"ACID", f"magic ACID inválido: {acid_magic!r}")
    acid_signed_size = u32(npdm, acid_body + 0x104)
    acid_flags = u32(npdm, acid_body + 0x10C)
    acid_min = u64(npdm, acid_body + 0x110)
    acid_max = u64(npdm, acid_body + 0x118)
    print(f"  ACID magic: {acid_magic.decode('ascii')}, signed_size=0x{acid_signed_size:X}")
    need(acid_signed_size == acid_size - 0x100,
         "ACID signed_size não corresponde ao tamanho do bloco após a assinatura")
    print(f"  ACID flags: 0x{acid_flags:08X}, program_id_range={acid_min:016X}..{acid_max:016X}")
    if not any(acid_signature):
        print("  ACID signature: vazia (cargo-nx AcidBehavior::Empty).")
    else:
        print("  ACID signature: contém dados (validade criptográfica não verificada).")

    pool_partition = (acid_flags >> 2) & 0xF
    print(
        f"  Perfil ACID: production={bool(acid_flags & 1)}, "
        f"unqualified_approval={bool(acid_flags & 2)}, "
        f"pool_partition={pool_partition}"
    )

    # ACID FAC is relative to the start of the ACID section, including signature.
    acid_fac_offset = u32(npdm, acid_body + 0x120)
    acid_fac_size = u32(npdm, acid_body + 0x124)
    need(acid_fac_offset == EXPECTED_ACID_FAC_OFFSET,
         f"ACID FAC offset deveria ser 0x{EXPECTED_ACID_FAC_OFFSET:X}, "
         f"recebido 0x{acid_fac_offset:X}")
    need(acid_fac_size == EXPECTED_ACID_FAC_SIZE,
         f"ACID FAC size deveria ser 0x{EXPECTED_ACID_FAC_SIZE:X}, "
         f"recebido 0x{acid_fac_size:X}")
    need(acid_fac_offset + acid_fac_size <= acid_size,
         "ACID FAC ultrapassa o bloco ACID")
    acid_fac = npdm[
        acid_offset + acid_fac_offset:acid_offset + acid_fac_offset + acid_fac_size
    ]
    acid_fs_version = acid_fac[0]
    acid_fs_flags = int.from_bytes(acid_fac[4:12], "little")
    print(
        f"  ACID FAC: version={acid_fs_version}, "
        f"flags=0x{acid_fs_flags:016X}"
    )

    acid_sac_offset = u32(npdm, acid_body + 0x128)
    acid_sac_size = u32(npdm, acid_body + 0x12C)
    acid_kac_offset = u32(npdm, acid_body + 0x130)
    acid_kac_size = u32(npdm, acid_body + 0x134)
    need(acid_sac_offset + acid_sac_size <= acid_size,
         "ACID SAC ultrapassa o bloco ACID")
    need(acid_kac_offset + acid_kac_size <= acid_size,
         "ACID KAC ultrapassa o bloco ACID")
    need(acid_kac_size % 4 == 0, "tamanho KAC ACID não é múltiplo de 4")
    acid_block = npdm[acid_offset:acid_offset + acid_size]
    acid_kac = acid_block[acid_kac_offset:acid_kac_offset + acid_kac_size]

    aci = npdm[aci_offset:aci_offset + aci_size]
    need(len(aci) >= 0x40, "ACI0 menor que seu cabeçalho")
    need(aci[:4] == b"ACI0", f"magic ACI0 inválido: {aci[:4]!r}")
    program_id = u64(aci, 0x10)
    fs_offset, fs_size, svc_offset, svc_size, kac_offset, kac_size = struct.unpack_from(
        "<IIIIII", aci, 0x20
    )
    print(f"  ACI0 magic: ACI0, Program ID: 0x{program_id:016X}")

    need(fs_offset + fs_size <= len(aci), "controle de filesystem ACI0 fora dos limites")
    need(fs_size >= 0x1C, "controle de filesystem ACI0 menor que 0x1C")
    fs_block = aci[fs_offset:fs_offset + fs_size]
    fs_version = fs_block[0]
    fs_flags = int.from_bytes(fs_block[4:12], "little")
    print(f"  ACI0 FAC: version={fs_version}, flags=0x{fs_flags:016X}")

    accessed, hosted = parse_services(aci, svc_offset, svc_size)
    acid_accessed, acid_hosted = parse_services(
        acid_block, acid_sac_offset, acid_sac_size
    )
    print(f"  Serviços acessados: {', '.join(sorted(accessed)) or '(nenhum)'}")
    print(f"  Serviços hospedados: {', '.join(sorted(hosted)) or '(nenhum)'}")
    need(acid_accessed == accessed and acid_hosted == hosted,
         "ACID SAC e ACI0 SAC divergem nos serviços")

    need(kac_offset + kac_size <= len(aci), "kernel access control ACI0 fora dos limites")
    need(kac_size % 4 == 0, "tamanho KAC não é múltiplo de 4")
    aci_kac = aci[kac_offset:kac_offset + kac_size]
    need(acid_kac == aci_kac, "ACID KAC e ACI0 KAC divergem")
    words = [u32(aci, kac_offset + pos) for pos in range(0, kac_size, 4)]
    syscall_ids: set[int] = set()
    kernel_versions: list[str] = []
    thread_info = None
    program_types: list[int] = []

    for word in words:
        # Atmosphere KAC capability IDs are encoded as a run of low bits set
        # to one; the ID is the trailing-zero count of ~word.
        inverted = (~word) & 0xFFFFFFFF
        capability_id = (
            (inverted & -inverted).bit_length() - 1 if inverted else 32
        )

        if capability_id == 3 and thread_info is None:  # KernelFlags
            thread_info = {
                "highest": (word >> 4) & 0x3F,
                "lowest": (word >> 10) & 0x3F,
                "min_core": (word >> 16) & 0xFF,
                "max_core": (word >> 24) & 0xFF,
            }
        elif capability_id == 4:  # SyscallMask
            group = (word >> 29) & 0x7
            mask = (word >> 5) & 0xFFFFFF
            for bit in range(24):
                if mask & (1 << bit):
                    syscall_ids.add(group * 24 + bit)
        elif capability_id == 13:  # ApplicationType / MiscParams
            program_types.append((word >> 14) & 0x7)
        elif capability_id == 14:  # KernelVersion
            value = word >> 15
            kernel_versions.append(f"{value >> 4}.{value & 0xF}")

    print(f"  KAC words ({len(words)}): " + " ".join(f"{word:08X}" for word in words))
    type_names = {0: "system", 1: "application", 2: "applet", 3: "invalid"}
    print(
        "  ApplicationType capabilities: "
        + (", ".join(type_names.get(value, f"unknown({value})") for value in program_types)
           or "(ausente; default do loader)")
    )
    if thread_info:
        print("  Thread limits: "
              f"priority={thread_info['highest']}..{thread_info['lowest']}, "
              f"core={thread_info['min_core']}..{thread_info['max_core']}")
    named_syscalls = [
        f"{EXPECTED_SYSCALLS.get(svc, 'SVC_' + format(svc, '02X'))}(0x{svc:02X})"
        for svc in sorted(syscall_ids)
    ]
    print(f"  SVCs habilitadas ({len(syscall_ids)}): " + ", ".join(named_syscalls))
    print(f"  Kernel version capability: {', '.join(kernel_versions) or '(não encontrada)'}")

    # Expected profile for this repository's current switch/Cargo.toml.
    need(name == EXPECTED_NAME, f"nome NPDM inesperado: {name!r}")
    need(program_id == EXPECTED_PROGRAM_ID,
         f"Program ID inesperado: 0x{program_id:016X}")
    need(acid_min == EXPECTED_PROGRAM_ID and acid_max == EXPECTED_PROGRAM_ID,
         "intervalo de Program ID ACID não corresponde ao ID configurado")
    is_application_id = APPLICATION_ID_MIN <= program_id <= APPLICATION_ID_MAX
    need(
        not is_application_id,
        "Program ID está na faixa de aplicações; o fluxo de sysmodule customizado "
        "com assinatura ACID vazia não se aplica",
    )
    print(
        "  Launch profile: custom sysmodule (Program ID fora da faixa de aplicações; "
        "usar Atmosphère boot2.flag / StorageId::None)"
    )
    need(bool(acid_flags & 1), "ACID não está marcado como Production")
    need(pool_partition == EXPECTED_POOL_PARTITION,
         "ACID PoolPartition não é System (2)")
    need(acid_fs_version == 1, "ACID FAC com versão diferente de 1")
    need(fs_version == 1, "ACI0 FAC com versão diferente de 1")
    need(acid_fs_flags == EXPECTED_FS_FLAGS,
         f"ACID FAC deve solicitar somente SdCard: 0x{acid_fs_flags:016X}")
    need(fs_flags == EXPECTED_FS_FLAGS,
         f"ACI0 FAC deve solicitar somente SdCard: 0x{fs_flags:016X}")
    need(acid_fs_flags == fs_flags,
         "ACID FAC e ACI0 FAC divergem nas permissões de filesystem")
    missing = EXPECTED_SERVICES - accessed
    need(not missing, "serviços obrigatórios ausentes: " + ", ".join(sorted(missing)))
    missing_svcs = set(EXPECTED_SYSCALLS) - syscall_ids
    need(not missing_svcs, "SVCs obrigatórias ausentes: " +
         ", ".join(f"{EXPECTED_SYSCALLS[x]}(0x{x:02X})" for x in sorted(missing_svcs)))
    need(bool(flags & 1), "NPDM não está marcado como 64-bit")
    need(program_types == [0],
         f"KAC deve declarar exatamente um ApplicationType=system (0), encontrado: {program_types}")
    need(thread_info is not None, "KAC não contém ThreadInfo")
    need(thread_info["highest"] == 63 and thread_info["lowest"] == 24,
         "limites de prioridade do NPDM divergem do manifesto")
    need(thread_info["min_core"] == 3 and thread_info["max_core"] == 3,
         "core do NPDM diverge do manifesto")

    print("\nResultado estrutural do NPDM: OK")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "nsp",
        nargs="?",
        default="target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp",
        help="arquivo NSP (padrão: artefato release do receptor)",
    )
    args = parser.parse_args()
    path = Path(args.nsp)

    try:
        need(path.is_file(), f"arquivo não encontrado: {path}")
        blob = path.read_bytes()
        print(f"Arquivo: {path}")
        print(f"Tamanho: {len(blob):,} bytes")
        print(f"SHA-256: {hashlib.sha256(blob).hexdigest()}")

        files = parse_pfs0(blob)
        need(set(files) == {"main", "main.npdm"},
             "arquivos PFS0 inesperados; esperado exatamente 'main' e 'main.npdm'")
        main_exe = files["main"]
        npdm = files["main.npdm"]
        need(main_exe[:4] == b"NSO0", f"main não é NSO0: magic={main_exe[:4]!r}")
        print(f"\nmain: NSO0 confirmado, {len(main_exe):,} bytes")
        print(f"main.npdm: {len(npdm):,} bytes")
        parse_npdm(npdm)
        print("\nVALIDAÇÃO: PFS0, NSO0 e NPDM passaram nas verificações estruturais.")
        if not any(npdm[struct.unpack_from("<I", npdm, 120)[0]:
                       struct.unpack_from("<I", npdm, 120)[0] + 0x100]):
            print(
                "NOTA ACID: assinatura vazia é compatível com este perfil de sysmodule "
                "Atmosphère quando lançado por boot2 como StorageId::None; "
                "não reutilize este NPDM para um Program ID de aplicação."
            )
        print(
            "NOTA: a ferramenta não testa boot2, validação do loader, montagem de SD "
            "ou execução no console."
        )
        return 0
    except (OSError, UnicodeError, struct.error, InspectionError) as exc:
        print(f"\nFALHA DE VALIDAÇÃO: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
