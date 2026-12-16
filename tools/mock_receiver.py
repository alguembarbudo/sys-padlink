#!/usr/bin/env python3
"""Host-side UDP test receiver for the 3DSWITCH Azahar client.

This is only a protocol/network diagnostic. It does not emulate hiddbg or a
Nintendo Switch controller.
"""
import socket
import struct

HOST = "0.0.0.0"
PORT = 6000
DISCOVERY_REQUEST = b"3DSWITCH_DISCOVER_V1"
DISCOVERY_RESPONSE = b"3DSWITCH_READY_V1"
DISCOVERY_ACK = b"3DSWITCH_ACK_V1"
MAGIC = 0x3276
PACKET_SIZE = 25


def main() -> None:
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.settimeout(1.0)
    sock.bind((HOST, PORT))
    print(f"Mock receiver ouvindo em UDP/{PORT}. Ctrl+C para sair.", flush=True)

    packets = 0
    client = None
    last_state = None
    try:
        while True:
            try:
                data, address = sock.recvfrom(256)
            except socket.timeout:
                print(f"Sem datagramas por 1 s; total de pacotes validos={packets}.", flush=True)
                continue

            if data == DISCOVERY_REQUEST:
                if client != address:
                    client = address
                    print(f"Pedido de descoberta recebido de {address[0]}:{address[1]}", flush=True)
                sock.sendto(DISCOVERY_RESPONSE, address)
                continue

            if len(data) != PACKET_SIZE:
                continue

            magic, size = struct.unpack_from("<HH", data, 0)
            if magic != MAGIC or size != PACKET_SIZE:
                continue

            packet_type = data[4]
            buttons, right_x, right_y, left_x, left_y = struct.unpack_from("<Iiiii", data, 5)
            packets += 1

            state = (packet_type, buttons, right_x, right_y, left_x, left_y)
            if state != last_state or packets % 12 == 0:
                print(
                    f"Pacotes={packets} tipo=0x{packet_type:02X} "
                    f"botoes=0x{buttons:08X} "
                    f"R=({right_x},{right_y}) L=({left_x},{left_y})",
                    flush=True,
                )
                last_state = state

            if packets % 12 == 0:
                sock.sendto(DISCOVERY_ACK, address)
                print(
                    f"ACK enviado #{packets} para {address[0]}:{address[1]}",
                    flush=True,
                )
    except KeyboardInterrupt:
        print("\nMock receiver encerrado.", flush=True)
    finally:
        sock.close()


if __name__ == "__main__":
    main()
