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
- **16/12/2026: `cargo test -p dswitch-protocol` executado com sucesso no ambiente Windows/MSYS2. 3 testes passaram, 0 falharam.** Testes: escala/limite do Circle Pad, rejeição de magic/tamanho incorretos e round-trip do pacote de 25 bytes.
- Compilação cruzada do cliente 3DS e receptor Switch, assim como testes nos consoles, ainda pendentes.

## Revisão estática final — 16/12/2026
- Corrigida a ordem de inicialização: SM permanece ativo enquanto `setsys`, `hiddbg` e BSD sockets estão em uso.
- Corrigida a comparação das mensagens de descoberta no cliente 3DS.
- Corrigido o alias da dependência: pacote `ctru-rs`, biblioteca/import `ctru`.
- O script de build agora procura também os executáveis `.exe` do devkitPro no Windows.
- Compilação cruzada e execução em hardware ainda pendentes; nenhum resultado de build foi presumido.

## Correção de manifests — 16/12/2026
- O primeiro `cargo test -p 3dswitch-protocol` revelou que nomes de pacotes Cargo não podem começar com dígito.
- Renomeados os pacotes para `dswitch-protocol`, `dswitch-3ds` e `dswitch-switch`.
- Atualizados os aliases de dependência, imports Rust e comandos de compilação no README.

## Correção da origem ctru-rs — 16/12/2026
- O Cargo confirmou que o pacote `ctru-rs` não está disponível no índice crates.io.
- Verificado o manifesto upstream: pacote `ctru-rs` versão `0.7.1`, biblioteca Rust `ctru`.
- Dependência do cliente 3DS alterada para buscar a versão `0.7.1` diretamente do repositório oficial `rust3ds/ctru-rs`.

## Compilação cliente 3DS — 16/12/2026
- Instalado `cargo-3ds` no ambiente Windows/MSYS2.
- Instalados Clang 23.1.7 e `libclang.dll` pelo pacote MSYS2 `mingw-w64-x86_64-clang`; configurado `LIBCLANG_PATH=/mingw64/bin`.
- Corrigido o `PATH` da sessão para incluir `/opt/devkitpro/devkitARM/bin`; confirmado `arm-none-eabi-gcc` devkitARM 16.1.0.
- **Compilação de release do pacote `dswitch-3ds` concluída com sucesso em 16/12/2026.** Artefatos gerados: `target/armv6k-nintendo-3ds/release/dswitch-3ds.3dsx` e `target/armv6k-nintendo-3ds/release/dswitch-3ds.smdh`.
- O cliente ainda não foi executado/testado em hardware 3DS; a compilação do receptor Switch permanece pendente.

## Ferramenta de build do Switch — 16/12/2026
- Instalado `cargo-nx` v0.2.0 e confirmado `aarch64-none-elf-gcc` do devkitA64 v16.1.0.
- A primeira chamada `cargo nx build --path switch --release` foi rejeitada porque essa versão da ferramenta não possui a opção `--path`; o código da versão instalada define `-p/--package` para selecionar o nome do pacote.
- Comando corrigido para `cargo nx build -p dswitch-switch --release`, executado a partir da raiz do workspace.
- **A compilação do receptor Switch ainda não foi executada com o comando corrigido.**

## Configuração de build-std do Switch — 16/12/2026
- A primeira compilação do receptor chegou às dependências do alvo, mas falhou porque `core` e `alloc` não estavam disponíveis para `aarch64-nintendo-switch-freestanding`.
- Confirmado que o receptor é `no_std` e usa `alloc`; o alvo freestanding do Switch exige construir essas bibliotecas a partir de `rust-src`.
- Adicionado `switch/.cargo/config.toml` com `build-std = ["core", "alloc"]` e `build-std-features = ["compiler-builtins-mem"]`.
- A configuração fica restrita ao diretório `switch/`, sem interferir na compilação do cliente 3DS.
- O comando de build documentado agora deve ser executado a partir de `switch/`. **A nova compilação ainda precisa ser validada localmente.**

## Correção de ordem de linkedição do libnx — 16/12/2026
- Com `core` e `alloc` resolvidos, o link final revelou símbolo duplicado `_start`: `switch_crt0.o` do `libnx.a` competia com o entrypoint `_start` fornecido pelo runtime Rust da crate `nx`.
- A crate `nx 0.6.0` define seu próprio `_start` em `src/rrt0.s`; o `libnx.a` também contém `switch_crt0.s`.
- Ajustado `switch/build.rs` para passar `-lnx` como argumento de link do binário final (`cargo:rustc-link-arg`), depois dos objetos/bibliotecas Rust, em vez de `cargo:rustc-link-lib` antecipado.
- Objetivo: quando o linker processar `libnx.a`, o símbolo `_start` Rust já estará definido, evitando extrair o objeto CRT0 duplicado e preservando as demais funções libnx usadas pela ponte C.
- **A compilação com a nova ordem ainda precisa ser validada localmente.**

## Segunda correção do CRT0 duplicado — 16/12/2026
- O link ainda encontrou `_start` duplicado após mover `-lnx` para o fim da linha. O mapa de link mostrou que o linker continua extraindo `switch_crt0.o` de `libnx.a` por causa do símbolo de entrada do alvo.
- A solução anterior de reordenar `-lnx` foi insuficiente e fica substituída.
- `switch/build.rs` agora copia `libnx.a` para o `OUT_DIR` do pacote, remove somente o membro `switch_crt0.o` com `aarch64-none-elf-ar d`, verifica que o membro foi removido e vincula a cópia como `libnx_nocrt0.a`.
- O `libnx.a` instalado pelo devkitPro não é modificado; os demais objetos e APIs libnx permanecem disponíveis para a ponte C.
- **A nova compilação precisa confirmar se a filtragem resolve o conflito de `_start`.**

## Tentativa substituída: bibliotecas de suporte C do devkitA64 — 16/12/2026
- A filtragem de `switch_crt0.o` removeu o conflito `_start`, mas revelou dependências C não resolvidas em `libnx.a`: `__errno`, `close`, `aligned_alloc`, `free`, `devoptab_list`, `AddDevice`, `FindDevice`, `RemoveDevice` e funções relacionadas.
- Verificado o patch do newlib devkitPro: `sysbase.specs` normalmente vincula `-lc` e `-lsysbase` em um grupo com `%G` (libgcc).
- Como o Rust usa `rust-lld` diretamente e não aplica `sysbase.specs`, a primeira tentativa localizou `libc.a`, `libsysbase.a` e `libgcc.a` e tentou vinculá-los em grupo com `libnx_nocrt0.a`. Essa solução foi rejeitada pelo erro de relocation descrito na seção seguinte e foi substituída pela utilização direta da API BSD.
- Mantida a remoção isolada de `switch_crt0.o`; o `libnx.a` original instalado não é alterado e o runtime Rust continua dono de `_start`.
- **A compilação com o grupo de bibliotecas ainda precisa ser validada localmente.**

## Rede BSD sem camada POSIX/devoptab — 16/12/2026
- A vinculação de `libsysbase.a` foi rejeitada pelo `rust-lld` por conter relocations `R_AARCH64_ABS64` incompatíveis com o alvo PIE e por depender do símbolo `__end__`.
- Revisada a API C do libnx: `bsdInitialize`, `bsdSocket`, `bsdBind`, `bsdFcntl`, `bsdRecvFrom`, `bsdSendTo`, `bsdClose` e `bsdExit` chamam o serviço BSD diretamente, sem criar o dispositivo POSIX `soc:` nem depender de `devoptab_list`, `AddDevice`/ `FindDevice`/ `RemoveDevice`.
- `switch/src/hiddbg_bridge.c` foi alterado para usar essas chamadas BSD de baixo nível. A inicialização configura a versão do protocolo com a versão de firmware já lida pelo caminho `setsys`, fornece um buffer de transfer memory estático e alinhado a página, e usa operações não bloqueantes via `bsdFcntl`.
- `switch/build.rs` agora omite `libsysbase.a`; mantém `libnx` sem `switch_crt0.o`, `libc.a` e `libgcc.a`.
- O arquivo original `libnx.a` no devkitPro continua sem modificações.
- **A compilação deve ser repetida para verificar se o link deixa de puxar sysbase/devoptab e gera o NSP.**
