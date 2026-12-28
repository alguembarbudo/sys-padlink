#![no_std]
#![no_main]

extern crate alloc;

use alloc::alloc::{alloc, dealloc};
use core::alloc::Layout;
use core::fmt::Write;
use core::mem::{align_of, size_of};
use core::net::Ipv4Addr;
use core::panic;
use core::ptr;

use nx::diag::abort;
use nx::diag::log::lm::LmLogger;
use nx::fs::{self, FileOpenOption};
use nx::ipc::sf::Buffer;
use nx::service::set::{FirmwareVersion, ISystemSettingsClient, SystemSettingsService};
use nx::{svc, util};

use dswitch_protocol::{
    DISCOVERY_ACK, DISCOVERY_REQUEST, DISCOVERY_RESPONSE, HAS_BUTTONS, HAS_LEFT_ANALOG,
    InputPacket, PORT,
};

// libnx's default allocator hooks are weak and delegate to newlib malloc/free.
// The nx Rust runtime initializes its global allocator before calling main(), so
// provide strong hooks backed by that heap instead of pulling in newlib/libsysbase.
#[repr(C)]
struct LibnxAllocationHeader {
    base: *mut u8,
    allocation_size: usize,
    allocation_align: usize,
}

fn libnx_allocate(alignment: usize, size: usize) -> *mut u8 {
    if alignment == 0 || !alignment.is_power_of_two() {
        return ptr::null_mut();
    }

    let alignment = alignment.max(align_of::<LibnxAllocationHeader>());
    let size = size.max(1);

    let Some(prefix_size) = size_of::<LibnxAllocationHeader>().checked_add(alignment - 1) else {
        return ptr::null_mut();
    };
    let Some(allocation_size) = size.checked_add(prefix_size) else {
        return ptr::null_mut();
    };
    let Ok(layout) = Layout::from_size_align(allocation_size, alignment) else {
        return ptr::null_mut();
    };

    let base = unsafe { alloc(layout) };
    if base.is_null() {
        return ptr::null_mut();
    }

    let start = unsafe { base.add(size_of::<LibnxAllocationHeader>()) };
    let offset = start.align_offset(alignment);
    if offset == usize::MAX {
        unsafe { dealloc(base, layout) };
        return ptr::null_mut();
    }

    let user_ptr = unsafe { start.add(offset) };
    let header_ptr = unsafe {
        user_ptr
            .sub(size_of::<LibnxAllocationHeader>())
            .cast::<LibnxAllocationHeader>()
    };
    unsafe {
        header_ptr.write(LibnxAllocationHeader {
            base,
            allocation_size,
            allocation_align: alignment,
        });
    }

    user_ptr
}

unsafe fn libnx_deallocate(address: *mut u8) {
    if address.is_null() {
        return;
    }

    let header_ptr = unsafe {
        address
            .sub(size_of::<LibnxAllocationHeader>())
            .cast::<LibnxAllocationHeader>()
    };
    let header = unsafe { header_ptr.read() };

    if let Ok(layout) =
        Layout::from_size_align(header.allocation_size, header.allocation_align)
    {
        unsafe { dealloc(header.base, layout) };
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn __libnx_alloc(size: usize) -> *mut u8 {
    libnx_allocate(align_of::<u128>(), size)
}

#[unsafe(no_mangle)]
pub extern "C" fn __libnx_aligned_alloc(alignment: usize, size: usize) -> *mut u8 {
    libnx_allocate(alignment, size)
}

#[unsafe(no_mangle)]
pub extern "C" fn __libnx_free(address: *mut u8) {
    unsafe { libnx_deallocate(address) };
}

unsafe extern "C" {
    fn switch_services_init() -> i32;
    fn hiddbg_bridge_init() -> i32;
    fn hiddbg_bridge_init_stage() -> i32;
    fn hiddbg_bridge_apply(buttons: u32, left_x: i32, left_y: i32) -> i32;
    fn hiddbg_bridge_release() -> i32;
    fn hiddbg_bridge_shutdown();

    fn switch_net_init() -> i32;
    fn switch_net_recv(
        buffer: *mut u8,
        capacity: usize,
        source_ip: *mut u32,
        source_port: *mut u16,
    ) -> i32;
    fn switch_net_send(
        data: *const u8,
        length: usize,
        destination_ip: u32,
        destination_port: u16,
    ) -> i32;
    fn switch_net_shutdown();
}

nx::rrt0_define_module_name!("3dswitch-switch");

// Atmosphere sysmodules allocate from PoolPartition_System, not the much
// larger application heap. Keep this within the known sysmodule budget and
// aligned to the 2 MiB granularity required by svcSetHeapSize.
const SYSTEM_MODULE_HEAP_SIZE: usize = 0x0080_0000;
const _: () = assert!(SYSTEM_MODULE_HEAP_SIZE.is_multiple_of(0x20_0000));

// Use nx's complete heap initializer: SetHeapSize, QueryMemory, and (when
// needed) SetMemoryPermission before the global allocator is enabled.
nx::alloc_set_default_heap_size!(SYSTEM_MODULE_HEAP_SIZE);
nx::rrt0_initialize_heap!();

// nx 0.6.0's default initializer unwraps set:sys once, before main(). A
// boot2 sysmodule can start before that service is ready, so retry here
// instead of panicking before the receiver has a chance to initialize.
#[unsafe(export_name = "__nx__rrt0_initialize_version")]
pub fn initialize_version(hbl_hos_version_opt: Option<nx::hbl::Version>) {
    if let Some(hbl_hos_version) = hbl_hos_version_opt {
        unsafe { nx::version::set_version(hbl_hos_version.to_version()) };
        return;
    }

    loop {
        if let Ok(set_sys) = nx::service::new_service_object::<SystemSettingsService>() {
            let mut firmware = FirmwareVersion::default();
            if set_sys
                .get_firmware_version(Buffer::from_mut_var(&mut firmware))
                .is_ok()
            {
                unsafe {
                    nx::version::set_version(nx::version::Version::new(
                        firmware.major,
                        firmware.minor,
                        firmware.micro,
                    ));
                }
                break;
            }
        }

        let _ = svc::sleep_thread(1_000_000_000);
    }
}

fn open_diagnostic_log(sd_mounted: &mut bool) -> Option<nx::fs::FileAccessor> {
    // boot2 can start before fsp-srv is ready. Retry initialization without
    // triggering nx's double-initialization debug assertion.
    if !fs::is_fspsrv_session_initialized() {
        fs::initialize_fspsrv_session().ok()?;
    }

    // Keep one mounted SD filesystem; only retry the mount if it failed.
    if !*sd_mounted {
        fs::mount_sd_card("sdmc").ok()?;
        *sd_mounted = true;
    }

    fs::open_file(
        "sdmc:/3dswitch-rust.log",
        FileOpenOption::Append() | FileOpenOption::Create() | FileOpenOption::Write(),
    )
    .ok()
}

macro_rules! log_line {
    ($log_file:expr, $($arg:tt)*) => {
        if let Some(file) = $log_file.as_mut() {
            let _ = writeln!(file, $($arg)*);
            let _ = file.flush();
        }
    };
}

#[unsafe(no_mangle)]
pub fn main() {
    // Keep UDP discovery available even if hid:dbg is not ready yet.
    // The virtual controller is attached only after the first valid input packet.
    let mut sd_mounted = false;
    let mut log_file: Option<nx::fs::FileAccessor> = None;
    let mut service_attempt = 0u32;
    let mut network_attempt = 0u32;

    // libnx's BSD service lookup uses the process-wide SM session. Initialize
    // it before opening bsd:s, then keep it alive while Hiddbg is retried.
    loop {
        let service_result = unsafe { switch_services_init() };
        if service_result == 0 {
            break;
        }

        service_attempt = service_attempt.saturating_add(1);
        if log_file.is_none() {
            log_file = open_diagnostic_log(&mut sd_mounted);
        }
        if service_attempt == 1 || service_attempt % 5 == 0 {
            log_line!(
                log_file,
                "Service Manager ainda indisponível: tentativa={} resultado={:#010x}.",
                service_attempt,
                service_result
            );
        }
        svc::sleep_thread(1_000_000_000).unwrap();
    }

    loop {
        let network_result = unsafe { switch_net_init() };
        if network_result == 0 {
            break;
        }

        network_attempt = network_attempt.saturating_add(1);
        if log_file.is_none() {
            log_file = open_diagnostic_log(&mut sd_mounted);
        }
        if network_attempt == 1 || network_attempt % 5 == 0 {
            log_line!(
                log_file,
                "Rede UDP ainda indisponivel: tentativa={} resultado={:#010x}.",
                network_attempt,
                network_result
            );
        }
        unsafe { switch_net_shutdown() };
        svc::sleep_thread(1_000_000_000).unwrap();
    }

    if log_file.is_none() {
        log_file = open_diagnostic_log(&mut sd_mounted);
    }
    log_line!(log_file, "Receiver UDP iniciado na porta {}.", PORT);
    log_line!(log_file, "Aguardando o 3DS; Hiddbg será inicializado em paralelo.");

    let mut buffer = [0u8; 128];
    let mut diagnostic_retry_ticks: u32 = 0;
    let mut hiddbg_retry_ticks: u32 = 200; // Attempt immediately, then retry every ~1 second.
    let mut hiddbg_ready = false;
    let mut hiddbg_attempts = 0u32;
    let mut waiting_for_hiddbg_logged = false;
    let mut apply_errors = 0u32;
    let mut idle_ticks = 0u32;
    let mut controller_active = false;
    let mut packet_count: u32 = 0;
    let mut receive_errors = 0u32;
    let mut invalid_packets = 0u32;

    loop {
        // Keep the receiver alive while Horizon services become available.
        // A failed Hiddbg attempt never takes the UDP listener down.
        if !hiddbg_ready && hiddbg_retry_ticks >= 200 {
            hiddbg_retry_ticks = 0;
            hiddbg_attempts = hiddbg_attempts.saturating_add(1);

            let result = unsafe { hiddbg_bridge_init() };
            if result == 0 {
                hiddbg_ready = true;
                waiting_for_hiddbg_logged = false;
                log_line!(
                    log_file,
                    "Hiddbg inicializado após {} tentativa(s); controlador será anexado sob demanda.",
                    hiddbg_attempts
                );
            } else {
                let stage = unsafe { hiddbg_bridge_init_stage() };
                unsafe { hiddbg_bridge_shutdown() };
                if hiddbg_attempts == 1 || hiddbg_attempts % 5 == 0 {
                    log_line!(
                        log_file,
                        "Hiddbg ainda indisponível: tentativa={} etapa={} resultado={:#010x}; UDP mantido.",
                        hiddbg_attempts,
                        stage,
                        result
                    );
                }
            }
        }

        let mut source_ip = 0u32;
        let mut source_port = 0u16;
        let received = unsafe {
            switch_net_recv(
                buffer.as_mut_ptr(),
                buffer.len(),
                &mut source_ip,
                &mut source_port,
            )
        };

        if received > 0 {
            let datagram = &buffer[..received as usize];

            if datagram == DISCOVERY_REQUEST {
                let result = unsafe {
                    switch_net_send(
                        DISCOVERY_RESPONSE.as_ptr(),
                        DISCOVERY_RESPONSE.len(),
                        source_ip,
                        source_port,
                    )
                };
                if result != 0 {
                    log_line!(log_file, "Falha ao responder descoberta: {:#010x}", result);
                }
            } else if let Some(packet) = InputPacket::decode(datagram) {
                idle_ticks = 0;

                if hiddbg_ready {
                    let buttons = if packet.packet_type & HAS_BUTTONS != 0 {
                        packet.buttons
                    } else {
                        0
                    };
                    let (left_x, left_y) = if packet.packet_type & HAS_LEFT_ANALOG != 0 {
                        (packet.left_x, packet.left_y)
                    } else {
                        (0, 0)
                    };

                    let result = unsafe { hiddbg_bridge_apply(buttons, left_x, left_y) };
                    if result == 0 {
                        if !controller_active {
                            let address = Ipv4Addr::from(source_ip.to_be_bytes());
                            log_line!(
                                log_file,
                                "Controle virtual anexado sob demanda; 3DS conectado: {}:{}",
                                address,
                                source_port
                            );
                            controller_active = true;
                        }
                        apply_errors = 0;
                    } else {
                        apply_errors = apply_errors.saturating_add(1);
                        if apply_errors == 1 || apply_errors % 60 == 0 {
                            let stage = unsafe { hiddbg_bridge_init_stage() };
                            log_line!(
                                log_file,
                                "Falha ao anexar/atualizar controle: etapa={} resultado={:#010x} ocorrências={}.",
                                stage,
                                result,
                                apply_errors
                            );
                        }
                        if apply_errors == 1 || apply_errors % 60 == 0 {
                            // An initial apply can fail after the C bridge has
                            // already attached HDLS. Always attempt cleanup,
                            // even before controller_active becomes true.
                            let release_result = unsafe { hiddbg_bridge_release() };
                            if release_result == 0 {
                                controller_active = false;
                                idle_ticks = 0;
                            } else {
                                // Keep cleanup pending and retry instead of
                                // claiming the virtual device was detached.
                                controller_active = true;
                                idle_ticks = 200;
                            }
                            log_line!(
                                log_file,
                                "Tentativa de liberação após falha de atualização: {:#010x}.",
                                release_result
                            );
                        }
                    }
                } else if !waiting_for_hiddbg_logged {
                    log_line!(
                        log_file,
                        "Pacote de entrada recebido; aguardando hid:dbg antes de anexar o controle."
                    );
                    waiting_for_hiddbg_logged = true;
                }

                packet_count = packet_count.wrapping_add(1);
                if packet_count % 12 == 0 {
                    let result = unsafe {
                        switch_net_send(
                            DISCOVERY_ACK.as_ptr(),
                            DISCOVERY_ACK.len(),
                            source_ip,
                            source_port,
                        )
                    };
                    if result != 0 {
                        log_line!(log_file, "Falha ao enviar ACK: {:#010x}", result);
                    }
                }
            } else {
                invalid_packets = invalid_packets.saturating_add(1);
                if invalid_packets == 1 || invalid_packets % 100 == 0 {
                    log_line!(
                        log_file,
                        "Datagrama inválido ignorado: tamanho={} ocorrências={}.",
                        received,
                        invalid_packets
                    );
                }
            }
        } else if received < 0 {
            receive_errors = receive_errors.saturating_add(1);
            if receive_errors == 1 || receive_errors % 200 == 0 {
                log_line!(
                    log_file,
                    "Erro UDP ao receber: {} ocorrências={}.",
                    received,
                    receive_errors
                );
            }
        }

        // 400 * 5 ms = 2 seconds without valid input. Release both the
        // virtual device and HDLS work buffer, but keep hid:dbg initialized.
        if controller_active {
            idle_ticks = idle_ticks.saturating_add(1);
            if idle_ticks >= 400 {
                let result = unsafe { hiddbg_bridge_release() };
                if result == 0 {
                    controller_active = false;
                    idle_ticks = 0;
                } else {
                    // Retry in roughly one second while keeping the receiver alive.
                    idle_ticks = 200;
                }
                log_line!(
                    log_file,
                    "Tentativa de liberação após 2 s sem entrada: resultado={:#010x}.",
                    result
                );
            }
        } else {
            idle_ticks = 0;
        }

        if !hiddbg_ready {
            hiddbg_retry_ticks = hiddbg_retry_ticks.saturating_add(1);
        }

        diagnostic_retry_ticks = diagnostic_retry_ticks.saturating_add(1);
        if log_file.is_none() && diagnostic_retry_ticks >= 200 {
            log_file = open_diagnostic_log(&mut sd_mounted);
            if log_file.is_some() {
                log_line!(log_file, "Log SD ficou disponível durante o loop UDP.");
            }
            diagnostic_retry_ticks = 0;
        }

        svc::sleep_thread(5_000_000).unwrap();
    }
}

#[panic_handler]
fn panic_handler(info: &panic::PanicInfo) -> ! {
    util::simple_panic_handler::<LmLogger>(info, abort::AbortLevel::FatalThrow())
}
