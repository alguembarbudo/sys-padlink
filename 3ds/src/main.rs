use std::net::{Ipv4Addr, SocketAddr, SocketAddrV4, UdpSocket};
use std::time::{Duration, Instant};

use ctru::prelude::*;
use ctru::services::hid::{Hid, KeyPad};
use ctru::services::soc::Soc;

use dswitch_protocol::{
    DISCOVERY_ACK, DISCOVERY_REQUEST, DISCOVERY_RESPONSE, InputPacket, KEY_SELECT,
    KEY_START, PORT,
};

fn wait_for_home(apt: &Apt, gfx: &Gfx) {
    while apt.main_loop() {
        gfx.wait_for_vblank();
    }
}

fn show_error_and_wait(apt: &Apt, gfx: &Gfx, stage: &str, error: impl std::fmt::Display) {
    println!();
    println!("FALHA: {stage}");
    println!("{error}");
    println!("Pressione HOME para sair.");
    wait_for_home(apt, gfx);
}

fn main() {
    // O panic hook do ctru-rs usa a tela nativa de erro do 3DS.
    ctru::set_panic_hook(true);

    let apt = Apt::new().unwrap_or_else(|error| panic!("Falha ao iniciar APT: {error}"));
    let gfx = Gfx::new().unwrap_or_else(|error| panic!("Falha ao iniciar gráficos: {error}"));
    let _console = Console::new(gfx.top_screen.borrow_mut());

    println!("3DSWITCH Rust");
    println!("Etapa 1/2: inicializando controles...");

    let mut hid = match Hid::new() {
        Ok(hid) => hid,
        Err(error) => {
            show_error_and_wait(&apt, &gfx, "HID", error);
            return;
        }
    };

    println!("Video e HID inicializados.");
    println!("Pressione A para iniciar a rede.");
    println!("(Este teste separa a inicializacao do SOC.)");

    // Checkpoint: antes do botão A, nenhuma API de rede foi chamada.
    let mut start_network = false;
    while apt.main_loop() {
        hid.scan_input();
        if hid.keys_down().contains(KeyPad::A) {
            start_network = true;
            break;
        }
        gfx.wait_for_vblank();
    }

    if !start_network {
        return;
    }

    println!();
    println!("Etapa 2/2: inicializando rede SOC...");
    let _soc = match Soc::new() {
        Ok(soc) => soc,
        Err(error) => {
            show_error_and_wait(&apt, &gfx, "SOC", error);
            return;
        }
    };

    println!("SOC inicializado. Reservando uma porta UDP local livre...");
    let socket = match UdpSocket::bind(("0.0.0.0", 0)) {
        Ok(socket) => socket,
        Err(error) => {
            show_error_and_wait(&apt, &gfx, "UDP bind", error);
            return;
        }
    };

    match socket.local_addr() {
        Ok(address) => println!("Socket UDP local ativo em {address}."),
        Err(error) => println!("Nao foi possivel consultar a porta UDP local: {error}"),
    }

    if let Err(error) = socket.set_broadcast(true) {
        show_error_and_wait(&apt, &gfx, "UDP broadcast", error);
        return;
    }
    // Keep the game loop non-blocking: input packets must continue even
    // when no discovery response or ACK is waiting in the receive queue.
    if let Err(error) = socket.set_nonblocking(true) {
        show_error_and_wait(&apt, &gfx, "UDP non-blocking", error);
        return;
    }

    let mut server: Option<SocketAddrV4> = None;
    let mut last_ack = Instant::now();
    let mut next_discovery = Instant::now();
    let mut receive_buffer = [0u8; 64];

    println!("Rede pronta.");
    println!("Conecte o Switch e o 3DS na mesma rede Wi-Fi.");
    println!("Procurando o receptor na porta {PORT}...");

    let mut frames: u64 = 0;
    let mut discovery_requests: u64 = 0;
    let mut sent_packets: u64 = 0;
    let mut received_acks: u64 = 0;
    let mut receive_errors: u32 = 0;
    let mut send_errors: u32 = 0;
    let mut last_input_state: Option<(u32, i16, i16)> = None;
    let mut last_status = Instant::now();

    while apt.main_loop() {
        frames = frames.saturating_add(1);
        hid.scan_input();
        let keys = hid.keys_held().bits();
        let now = Instant::now();

        if keys & (KEY_START | KEY_SELECT) == (KEY_START | KEY_SELECT) {
            if let Some(address) = server {
                let neutral = InputPacket::from_3ds_input(0, (0, 0)).encode();
                let _ = socket.send_to(&neutral, address);
            }
            println!("Encerrando 3DSWITCH.");
            break;
        }

        if server.is_none() && now >= next_discovery {
            match socket.send_to(DISCOVERY_REQUEST, (Ipv4Addr::BROADCAST, PORT)) {
                Ok(_) => {
                    discovery_requests = discovery_requests.saturating_add(1);
                    if discovery_requests == 1 || discovery_requests % 5 == 0 {
                        println!("Descobertas UDP enviadas={discovery_requests}");
                    }
                }
                Err(error) => println!("ERRO UDP descoberta: {error}"),
            }
            next_discovery = now + Duration::from_millis(700);
        }

        match socket.recv_from(&mut receive_buffer) {
            Ok((length, source)) => {
                let datagram = &receive_buffer[..length];
                if datagram == DISCOVERY_RESPONSE {
                    if let SocketAddr::V4(address) = source {
                        server = Some(SocketAddrV4::new(*address.ip(), PORT));
                        last_ack = now;
                        println!("Receptor encontrado: {}:{}", address.ip(), address.port());
                    }
                } else if datagram == DISCOVERY_ACK {
                    last_ack = now;
                    received_acks = received_acks.saturating_add(1);
                } else {
                    receive_errors = receive_errors.saturating_add(1);
                    println!(
                        "UDP inesperado recebido de {source}: {length} bytes"
                    );
                }
            }
            Err(error)
                if error.kind() == std::io::ErrorKind::WouldBlock
                    || error.kind() == std::io::ErrorKind::TimedOut => {}
            Err(error) => {
                receive_errors = receive_errors.saturating_add(1);
                println!("ERRO UDP recepcao #{receive_errors}: {error}");
            }
        }

        if server.is_some() && last_ack.elapsed() > Duration::from_secs(3) {
            server = None;
            next_discovery = Instant::now();
            println!("Conexao perdida. Procurando novamente...");
        }

        if let Some(address) = server {
            let circle_pad = hid.circlepad_position();
            let state = (keys, circle_pad.0, circle_pad.1);

            if last_input_state != Some(state) {
                println!(
                    "Entrada HID: botoes=0x{:08X} CirclePad=({}, {})",
                    keys, circle_pad.0, circle_pad.1
                );
                last_input_state = Some(state);
            }

            let packet = InputPacket::from_3ds_input(keys, circle_pad).encode();
            match socket.send_to(&packet, address) {
                Ok(_) => sent_packets = sent_packets.saturating_add(1),
                Err(error) => {
                    send_errors = send_errors.saturating_add(1);
                    if send_errors == 1 || send_errors % 30 == 0 {
                        println!("ERRO UDP envio #{send_errors}: {error}");
                    }
                }
            }
        }

        if last_status.elapsed() >= Duration::from_secs(1) {
            let peer = server
                .map(|address| address.to_string())
                .unwrap_or_else(|| "procurando".to_string());
            println!(
                "STATUS UDP: frames={frames} descobertas={discovery_requests} tx={sent_packets} ack={received_acks} erros_tx={send_errors} erros_rx={receive_errors} peer={peer}"
            );
            last_status = Instant::now();
        }

        gfx.wait_for_vblank();
    }
}
