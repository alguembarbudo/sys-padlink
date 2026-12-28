# 3DSWITCH Rust — protótipo independente

Protótipo separado para usar o Nintendo 3DS como controle virtual do Nintendo Switch, pela mesma rede Wi-Fi.

> Este projeto está na branch `prototype/3dswitch-rust`. Ela tem uma árvore de arquivos própria. A branch `main` do Sys-PadLink não é alterada.

## Componentes

- `3ds/`: cliente homebrew Rust para Nintendo 3DS, usando `ctru-rs`.
- `switch/`: receptor e lógica de controle em Rust (`nx`); a ponte C/libnx fica limitada às chamadas nativas de rede BSD e à API `hiddbg` para criar/atualizar o controle virtual.
- `protocol/`: protocolo binário compartilhado pelos dois consoles, sem dependências externas.

O cliente 3DS localiza o receptor por broadcast UDP na porta 6000 e usa uma porta local dinâmica. Depois envia os botões e o Circle Pad; o receptor responde para o endereço e a porta de origem observados. Confirmações periódicas permitem ao 3DS detectar perda de conexão.

## Requisitos

- devkitPro instalado, com `devkitARM`, `libctru`, `devkitA64` e `libnx`.
- Rust instalado.
- Para o 3DS: `cargo-3ds` e suporte de compilação Rust para `armv6k-nintendo-3ds`.
- Para o Switch: `rust-src`, toolchain nightly e `cargo-nx`.
- Os dois consoles na mesma rede local Wi-Fi.

## Obter o projeto

Clone diretamente a branch do protótipo:

```bash
git clone --branch prototype/3dswitch-rust https://github.com/alguembarbudo/sys-padlink.git 3dswitch-rust
cd 3dswitch-rust
```

## Testar o protocolo compartilhado

```bash
cargo test -p dswitch-protocol
```

## Compilar o cliente 3DS

```bash
cargo install cargo-3ds --git https://github.com/rust3ds/cargo-3ds
cargo 3ds build -p dswitch-3ds --release
```

O artefato gerado pelo `cargo-3ds` é o homebrew do 3DS.

## Compilar o receptor do Switch

A pasta `switch/.cargo` habilita `build-std` apenas para o receptor: o alvo freestanding do Switch não fornece bibliotecas pré-compiladas `core`/`alloc`. O cliente 3DS não recebe essa configuração.

```bash
rustup component add rust-src
cargo install cargo-nx --git https://github.com/aarch64-switch-rs/cargo-nx
cd switch
cargo nx build -p dswitch-switch --release
```

O receptor gera um PFS0 de ExeFS com `main` e `main.npdm` (o `cargo-nx` dá ao arquivo a extensão `.nsp`). Isso **não é um NSP instalável como título por um instalador comum**: é um pacote de substituição de ExeFS para o loader do Atmosphère. O ID exclusivo deste protótipo é `0x430000000000ACDC`.

### Validar o NPDM

O verificador é somente leitura: lista as entradas PFS0, confirma o executável NSO e valida META, ACID e ACI0. Também compara FAC, SAC e KAC do ACID (limites) e ACI0 (solicitação), verifica `PoolPartition_System`, exige a capacidade KAC `ApplicationType=system` e rejeita Program IDs dentro da faixa de aplicações.

```bash
python tools/inspect_nsp.py target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp
```

### Carregar como sysmodule personalizado no Atmosphère

O pacote deve ser usado como substituição de ExeFS e iniciado pelo boot2 do Atmosphère, não instalado como título:

- PFS0 de ExeFS: `sdmc:/atmosphere/contents/430000000000ACDC/exefs.nsp`
- Crie um arquivo vazio de sinalização: `sdmc:/atmosphere/contents/430000000000ACDC/flags/boot2.flag`

O Atmosphère documenta `flags/boot2.flag` para iniciar um programa durante o boot2. Esse fluxo inicia o módulo personalizado com `StorageId::None`. O ID `0x430000000000ACDC` está fora da faixa de aplicações (`0x0100000000010000..0x01FFFFFFFFFFFFFF`). Nessa combinação — sysmodule personalizado, ID não-aplicação e `StorageId::None` — o loader atual não faz a verificação de assinatura ACID usada para aplicações/conteúdo instalado. Portanto, a assinatura ACID vazia gerada pelo `cargo-nx` **não é, por si só, um bloqueio para este fluxo específico**; isso não autoriza reutilizar esse NPDM para um ID de aplicação ou outro modo de lançamento.

Antes de habilitar `boot2.flag`, confira que `tools/inspect_nsp.py` passou. O teste de carregamento no Switch físico ainda está pendente. Para desativar o autostart, remova `flags/boot2.flag` do SD.

## Controles

| 3DS | Switch |
|---|---|
| A / B / X / Y | A / B / X / Y |
| D-Pad | D-Pad |
| L / R | ZL / ZR |
| Start / Select | + / - |
| Circle Pad | Analógico esquerdo |

Segurar Start + Select encerra o cliente 3DS. Se os pacotes deixarem de chegar por aproximadamente dois segundos, o receptor zera os botões e o analógico para evitar entrada presa.

## Protocolo

- UDP porta 6000 no receptor; o cliente 3DS usa uma porta local dinâmica escolhida pelo sistema. O receptor responde ao endereço/porta de origem do datagrama.
- Assinatura `0x3276`, little-endian.
- Pacote fixo de 25 bytes, com o layout do protótipo C anterior.
- O analógico esquerdo usa os campos `analog_left_x/y` e o bit `HAS_LEFT_ANALOG`.

## Estado da implementação

Primeira base Rust enviada ao GitHub. A descoberta, o protocolo e o mapeamento são Rust; a ponte C usa libnx para os sockets BSD e o serviço `hiddbg`. O cliente 3DS e o receptor Switch já tiveram builds release concluídos; o receptor gerou `dswitch-switch.nsp`. Os testes de instalação e execução nos consoles ainda estão pendentes. Não é uma reescrita do Sys-PadLink e não altera a branch `main`.

Na etapa de build do receptor, o script cria uma cópia privada de `libnx.a` sem `switch_crt0.o` e `bsd.o`. O runtime Rust `nx` já fornece `_start`, e o alvo freestanding não possui segmento `PT_TLS`; por isso, o módulo BSD é compilado a partir de `switch/src/bsd_freestanding.c`, uma adaptação da implementação libnx com estado de erro global. O arquivo original instalado pelo devkitPro não é modificado.

A adaptação BSD é deliberadamente de thread única: a inicialização, as chamadas de socket e a finalização permanecem na thread principal do receptor. A ponte consulta o último erro por uma função auxiliar, sem gerar referências TLS. O runtime Rust fornece os hooks fortes `__libnx_alloc`, `__libnx_aligned_alloc` e `__libnx_free`, usando seu heap já inicializado; por isso o receptor não vincula `libsysbase.a` nem `libc.a`. Apenas `libgcc.a` permanece no grupo auxiliar de link.

## Testar a rede do cliente sem o Switch

Para isolar a descoberta UDP do cliente 3DS/Azahar, existe um receptor de teste para PC. Ele responde ao broadcast de descoberta, valida os pacotes de 25 bytes e envia ACKs. Ele **não** emula o controle virtual nem substitui o teste no Switch.

Em outro terminal no PC, execute na raiz do repositório. O cliente agora mostra primeiro um checkpoint de vídeo/HID; pressione A nessa tela para iniciar a etapa de rede:

```bash
python tools/mock_receiver.py
```

Mantenha o programa ativo e abra o cliente `.3dsx` no Azahar. Se a comunicação UDP do emulador alcançar a rede do host, o cliente deverá exibir o receptor encontrado e o terminal mostrará os pacotes de entrada. Se o Windows Firewall perguntar, permita a comunicação UDP na rede privada. Encerre o mock com Ctrl+C.

## Evolução do receptor Rust: anexação sob demanda

A branch de trabalho `rust/on-demand-hiddbg-20261228` separa o ciclo de vida da rede do ciclo de vida do controle virtual:

- O processo inicializa o Service Manager antes do serviço BSD e mantém a sessão SM ativa enquanto o listener UDP estiver em uso.
- O listener UDP permanece ativo mesmo quando `hid:dbg` ainda não está disponível; a inicialização de Hiddbg é repetida sem reiniciar a rede.
- Inicializar `hid:dbg` não cria um controle. O buffer HDLS e o Pro Controller virtual só são anexados ao receber o primeiro pacote de entrada válido.
- O controle e o buffer HDLS são liberados após aproximadamente dois segundos sem entrada válida; a sessão `hid:dbg` permanece pronta para uma nova anexação.
- A mudança é uma revisão de código ainda **pendente de build e validação no Switch físico**. Não tratar esta branch como artefato aprovado.

