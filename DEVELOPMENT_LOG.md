# Registro de desenvolvimento — 3DSWITCH Rust

## Objetivo
Criar um protótipo independente em Rust para usar o Nintendo 3DS como controle virtual do Nintendo Switch por Wi-Fi.

## Organização
- Branch remota: `prototype/3dswitch-rust`.
- Árvore raiz própria; a branch `main` do Sys-PadLink permanece intacta.
- `protocol/`: codificação/validação do pacote binário de 25 bytes.
- `3ds/`: leitura HID, descoberta UDP e envio de entradas em Rust.
- `switch/`: receptor, temporização, descoberta e interpretação do pacote em Rust.
- `switch/src/hiddbg_bridge.c`: ponte curta para a API `hiddbg` e sockets BSD do libnx.

## Decisões técnicas
- 3DS: `ctru-rs` + `cargo-3ds`.
- Switch: `nx` + `cargo-nx`.
- UDP broadcast na porta 6000 para descoberta.
- Porta 6001 no cliente 3DS para receber resposta/ACK.
- Layout de pacote com 25 bytes; Circle Pad mapeado para o analógico esquerdo.
- NSP/sysmodule separado, com ID inicial `0x430000000000ACDC`.
- Sockets BSD do Switch são iniciados por libnx na ponte C, sem depender do método `UdpSocket::bind` da crate Rust `nx`.

## Backups / integridade
- Nenhum arquivo da branch `main` foi editado.
- Nenhum commit ou push local foi executado. As alterações desta branch são feitas diretamente no GitHub.

## Testes
- Revisão estática das APIs `ctru-rs`, `nx`, `libnx hiddbg` e do formato do pacote concluída.
- Identificado e evitado o caminho `UdpSocket::bind` da crate `nx`, que não retorna um socket após o bind na versão examinada.
- Compilação cruzada e teste em 3DS/Switch ainda não executados nesta etapa.

## Próxima etapa
1. Compilar o pacote de protocolo e o cliente 3DS.
2. Compilar o NSP do Switch.
3. Corrigir qualquer erro real de compilação antes de iniciar os testes de rede e do controle virtual.

## Revisão estática final — 16/12/2026
- Corrigida a ordem de inicialização: SM permanece ativo enquanto `setsys`, `hiddbg` e BSD sockets estão em uso.
- Corrigida a comparação das mensagens de descoberta no cliente 3DS.
- Corrigido o alias da dependência: pacote `ctru-rs`, biblioteca/import `ctru`.
- O script de build agora procura também os executáveis `.exe` do devkitPro no Windows.
- Compilação cruzada e execução em hardware ainda pendentes; nenhum resultado de build foi presumido.
