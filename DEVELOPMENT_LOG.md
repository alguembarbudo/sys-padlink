# Registro de desenvolvimento — 3DSWITCH Rust

## Objetivo
Criar um protótipo independente em Rust para usar o Nintendo 3DS como controle virtual do Nintendo Switch por Wi-Fi.

## Organização
- Branch remota: `prototype/3dswitch-rust`.
- Árvore raiz própria; a branch `main` do Sys-PadLink permanece intacta.
- `protocol/`: codificação/validação do pacote binário de 25 bytes.
- `3ds/`: leitura HID, descoberta UDP e envio de entradas.
- `switch/`: receptor UDP em Rust e ponte C/libnx somente para `hiddbg`.

## Decisões técnicas
- 3DS: `ctru-rs` + `cargo-3ds`.
- Switch: `nx` + `cargo-nx`.
- UDP broadcast na porta 6000 para descoberta.
- Porta 6001 no cliente 3DS para receber resposta/ACK.
- Layout de pacote compatível em tamanho e assinatura com o protótipo anterior; Circle Pad mapeado corretamente para o analógico esquerdo.
- NSP/sysmodule separado, com ID inicial `0x430000000000ACDC`.

## Backups / integridade
- Nenhum arquivo da branch `main` foi editado.
- Nenhum commit ou push local foi executado. As alterações desta branch são feitas diretamente no GitHub.

## Testes
- Revisão estática das APIs `ctru-rs`, `nx`, `libnx hiddbg` e do formato do pacote concluída.
- Compilação cruzada e teste em 3DS/Switch ainda não executados nesta etapa.

## Próxima etapa
1. Compilar o pacote de protocolo e o cliente 3DS.
2. Compilar o NSP do Switch.
3. Corrigir qualquer erro real de compilação antes de iniciar os testes de rede e do controle virtual.
