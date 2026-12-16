use std::net::{Ipv4Addr, SocketAddr, SocketAddrV4, UdpSocket};
use std::time::{Duration, Instant};

use ctru::prelude::*;
use ctru::services::hid::{Hid, KeyPad};
use ctru::services::soc::Soc;

use 3dswitch_protocol::{
    CLIENT_PORT, DISCOVERY_ACK, DISCOVERY_REQUEST, DISCOVERY_RESPONSE, InputPacket, KEY_SELECT,
    KEY_START, PORT,
};

fn main() {
    let apt = Apt::new().expect("Falha ao iniciar APT");
    let gfx = Gfx::new().expect("Falha ao iniciar gráficos");
    let _console = Console::new(gfx.top_screen.borrow_mut());
    let mut hid = Hid::new().expect("Falha ao iniciar HID");
    let _soc = Soc::new().expect("Falha ao iniciar rede");

    let socket = UdpSocket::bind(("0.0.0.0", CLIENT_PORT))
        .expect("Não foi possível abrir a porta UDP local");
    socket
        .set_broadcast(true)
        .expect("Não foi possível habilitar broadcast");
    socket
        .set_read_timeout(Some(Duration::from_millis(1)))
        .expect("Não foi possível configurar timeout UDP");

    let mut server: Option<SocketAddrV4> = None;
    let mut last_ack = Instant::now();
    let mut next_discovery = Instant::now();
    let mut receive_buffer = [0u8; 64];

    println!("3DSWITCH Rust");
    println!("Conecte o Switch e o 3DS na mesma rede Wi-Fi.");
    println!("Procurando o receptor na porta {}...", PORT);

    while apt.main_loop() {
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
            let _ = socket.send_to(
                DISCOVERY_REQUEST,
                (Ipv4Addr::BROADCAST, PORT),
            );
            next_discovery = now + Duration::from_millis(700);
        }

        if let Ok((length, source)) = socket.recv_from(&mut receive_buffer) {
            match &receive_buffer[..length] {
                DISCOVERY_RESPONSE => {
                    if let SocketAddr::V4(address) = source {
                        server = Some(SocketAddrV4::new(*address.ip(), PORT));
                        last_ack = now;
                        println!("Switch encontrado: {}", address.ip());
                    }
                }
                DISCOVERY_ACK => {
                    last_ack = now;
                }
                _ => {}
            }
        }

        if server.is_some() && last_ack.elapsed() > Duration::from_secs(3) {
            server = None;
            next_discovery = Instant::now();
            println!("Conexão perdida. Procurando o Switch novamente...");
        }

        if let Some(address) = server {
            let packet = InputPacket::from_3ds_input(
                keys,
                hid.circlepad_position(),
            )
            .encode();
            let _ = socket.send_to(&packet, address);
        }

        gfx.wait_for_vblank();
    }
}
