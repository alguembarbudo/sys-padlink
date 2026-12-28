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
- Comando corrigido para `cargo nx build -p dswitch-switch --release`, executado a partir de `switch/`.

## Configuração de build-std do Switch — 16/12/2026
- A primeira compilação do receptor chegou às dependências do alvo, mas falhou porque `core` e `alloc` não estavam disponíveis para `aarch64-nintendo-switch-freestanding`.
- Confirmado que o receptor é `no_std` e usa `alloc`; o alvo freestanding do Switch exige construir essas bibliotecas a partir de `rust-src`.
- Adicionado `switch/.cargo/config.toml` com `build-std = ["core", "alloc"]` e `build-std-features = ["compiler-builtins-mem"]`.
- A configuração fica restrita ao diretório `switch/`, sem interferir na compilação do cliente 3DS.

## Correção de ordem de linkedição do libnx — 16/12/2026
- Com `core` e `alloc` resolvidos, o link final revelou símbolo duplicado `_start`: `switch_crt0.o` do `libnx.a` competia com o entrypoint `_start` fornecido pelo runtime Rust da crate `nx`.
- A crate `nx 0.6.0` define seu próprio `_start` em `src/rrt0.s`; o `libnx.a` também contém `switch_crt0.s`.
- A solução atual copia `libnx.a` para o `OUT_DIR`, remove somente o membro `switch_crt0.o` e vincula a cópia privada `libnx_nocrt0.a`. O arquivo original de devkitPro não é alterado.

## Tentativa substituída: bibliotecas de suporte C do devkitA64 — 16/12/2026
- A filtragem de `switch_crt0.o` removeu o conflito `_start`, mas o link revelou dependências C não resolvidas em `libnx.a`: `__errno`, `close`, `aligned_alloc`, `free`, `devoptab_list`, `AddDevice`, `FindDevice`, `RemoveDevice` e funções relacionadas.
- A primeira tentativa usou `libc.a` e `libsysbase.a` para completar o ambiente newlib; foi rejeitada pelo `rust-lld` por relocations `R_AARCH64_ABS64` incompatíveis com o alvo PIE e pela dependência de `__end__`.
- Essa solução foi substituída pelo uso direto da API BSD, sem a camada POSIX/devoptab.

## Rede BSD sem camada POSIX/devoptab — 16/12/2026
- Revisada a API C do libnx: `bsdInitialize`, `bsdSocket`, `bsdBind`, `bsdFcntl`, `bsdRecvFrom`, `bsdSendTo`, `bsdClose` e `bsdExit` chamam o serviço BSD diretamente, sem criar o dispositivo POSIX `soc:` nem depender de `devoptab_list`, `AddDevice`/`FindDevice`/`RemoveDevice`.
- `switch/src/hiddbg_bridge.c` foi alterado para usar essas chamadas BSD de baixo nível. A inicialização configura a versão do protocolo com a versão de firmware já lida pelo caminho `setsys`, fornece um buffer de transfer memory estático e alinhado a página, e usa operações não bloqueantes via `bsdFcntl`.
- **16/12/2026: a compilação seguinte confirmou que os símbolos POSIX/devoptab deixaram de ser a causa do link.** O erro remanescente era específico da newlib: `libc.a` puxou `malloc/free/aligned_alloc`, mas faltavam `__getreent`, locks recursivos newlib e `_sbrk_r`.

## Alocador libnx usando o heap Rust — 16/12/2026
- Inspecionadas as implementações upstream do libnx `tmem.c`, `alloc.c` e `bsd.c), e da crate `nx 0.6.0` em `mem/alloc.rs` e `rrt0.rs`.
- Confirmado que `tmemCreateFromMemory` evita alocar a transfer memory, mas o objeto C `tmem.c` ainda contém o caminho alternativo `tmemCreate`, que referencia os hooks `__libnx_aligned_alloc` e `__libnx_free`.
- A crate Rust `nx` inicializa seu `linked_list_allocator` no runtime antes de chamar `main()`. O receptor agora exporta implementações fortes de `__libnx_alloc`, `__libnx_aligned_alloc` e `__libnx_free`, usando esse heap e um cabeçalho de alocação para recuperar o layout na liberação.
- Removida a vinculação direta de `libc.a`, que puxava newlib sem os seus hooks de inicialização. `libsysbase.a` também permanece fora; `libgcc.a` continua no grupo de link.
- As opções de compilação C seguem o modelo Switch do devkitPro (`-mtp=soft`, `-fPIC`). A opção inicial `-ftls-model=local-exec` foi removida com a adaptação BSD, que não deve emitir referências TLS; foram adicionadas seções por função/dados para descartar wrappers BSD não usados.
- **Validação local do novo link ainda pendente.** Não instalar o NSP nem considerar o receptor funcional até que o build conclua e o artefato seja revisado.


## Adaptação BSD sem segmento TLS — 16/12/2026
- A compilação de validação revelou que o objeto `bsd.o` do `libnx.a` contém os símbolos `g_bsdResult` e `g_bsdErrno` como TLS (`STT_TLS`), mas o alvo Rust freestanding não gera um segmento `PT_TLS`.
- Adicionada `switch/src/bsd_freestanding.c`, adaptação do módulo BSD do libnx (fonte upstream fixada em `switchbrew/libnx`, revisão `846b36ed45ee65afaafc683edc77cb115b58c689`). Os dois estados passam a ser globais e o ciclo de inicialização/finalização é direto, sem o contador/mutex de `ServiceGuard`.
- Essa adaptação depende de uma condição explícita: todas as chamadas BSD devem permanecer na thread principal. O receptor atual cumpre isso: inicializa a rede uma vez e executa recebimento, envio e encerramento no fluxo de `main()`.
- A ponte lê o erro BSD por `switch_bsd_last_errno()`, evitando referência direta a um símbolo TLS no objeto da ponte.
- `build.rs` compila o módulo adaptado com seções por função/dados e remove `bsd.o` e `switch_crt0.o` apenas da cópia privada de `libnx.a`. A instalação original do devkitPro permanece intacta.
- `libc.a` e `libsysbase.a` continuam fora da linkedição. A nova compilação do receptor ainda precisa ser executada; nenhuma geração de NSP foi presumida.

## Inclusões explícitas do módulo BSD — 16/12/2026
- A primeira compilação do módulo adaptado interrompeu no compilador C porque a remoção de `service_guard.h` também retirou declarações transitivas de `Permission`, `SmServiceName` e funções do SM.
- Adicionado `<switch.h>` antes dos headers específicos em `bsd_freestanding.c`, reproduzindo o conjunto central de declarações públicas do libnx sem reintroduzir o ServiceGuard nem as variáveis TLS.
- Nova compilação necessária para validar o ajuste.

## Declarações TLS no header BSD — 16/12/2026
- A compilação seguinte passou pelos tipos básicos, mas revelou que `services/bsd.h` declara `g_bsdResult` e `g_bsdErrno` como `extern __thread`.
- O qualificador agora é neutralizado somente ao incluir esse header no arquivo adaptado `bsd_freestanding.c`, e imediatamente restaurado com `#undef`; isso alinha as declarações públicas com as definições globais usadas pelo receptor single-thread.
- A alteração não afeta `hiddbg_bridge.c`, headers globais nem a instalação de libnx. Compilação ainda pendente.


## Compilação release do receptor Switch — 16/12/2026
- **Build local concluído com sucesso** após a correção das declarações TLS do header BSD.
- Comando executado em `switch/`: `cargo nx build -p dswitch-switch --release`.
- Cargo terminou o perfil release em 3,93 s; o empacotador gerou `main`, `main.npdm` e o artefato `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`.
- Este resultado confirma compilação, linkedição e geração do NSP. Não representa teste de instalação, inicialização ou operação em Nintendo Switch físico; esses testes permanecem pendentes.


## Verificação do artefato NSP — 16/12/2026
- O arquivo `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp` foi confirmado como existente e não vazio.
- Tamanho informado pelo ambiente local: 66 KiB.
- SHA-256 informado: `738e0ddead9deda28f57296561433c29acb7fc160ba1576cd771371b92f972ec`.
- O comando `file` reconheceu o contêiner como Nintendo Switch PFS0 com dois arquivos.
- Esta verificação confirma presença, tamanho, hash e assinatura de contêiner; ainda não confirma instalação, inicialização ou funcionamento no console.


## Verificador estrutural de NSP/NPDM — 16/12/2026
- Adicionado `tools/inspect_nsp.py`, ferramenta Python somente leitura para listar e validar o contêiner PFS0, confirmar a entrada `main` como NSO0 e analisar os campos META, ACID e ACI0 de `main.npdm`.
- A análise cobre nome, Program ID e faixa ACID, flags/stack/prioridade/core, permissões de filesystem, serviços acessados, capacidades ThreadInfo, SVCs e versão mínima de kernel.
- O código do `cargo-nx` foi inspecionado: `handle_nsp_format` chama `Npdm::into_npdm(..., AcidBehavior::Empty)`, que grava 0x100 bytes de assinatura ACID zerados. O verificador sinaliza isso sem confundir estrutura válida com assinatura Nintendo válida.
- A ferramenta não instala nem altera o NSP e não substitui testes de aceitação pelo firmware. Execução local pendente.

## Identificação do PFS0 como substituição ExeFS — 16/12/2026
- Inspecionado o código de `cargo-nx`: `handle_nsp_format` cria uma pasta `exefs` contendo somente `main` e `main.npdm`, e chama `Pfs0::from_directory(...)`/`write_pfs0(...)`. Portanto, o arquivo de extensão `.nsp` gerado é um PFS0 ExeFS, não um NSP de título com NCA/CNMT.
- A documentação oficial do loader do Atmosphère descreve PFS0 como substituição completa de ExeFS em `/atmosphere/contents/<program id>/exefs.nsp`, e também documenta substituição de arquivos `main`/`main.npdm` em `/exefs/`.
- Para o ID configurado `0x430000000000ACDC`, o caminho de substituição documentado é `sdmc:/atmosphere/contents/430000000000ACDC/exefs.nsp`. Não tratar o arquivo como título comum para DBI/Goldleaf.
- O NPDM ainda precisa ser inspecionado localmente; a assinatura ACID gerada pelo `cargo-nx` é vazia, e a aceitação depende do loader/firmware usado. Nenhum teste em console foi presumido.


## Restrição das permissões de filesystem do NPDM — 16/12/2026
- A inspeção do NPDM mostrou `FsAccessFlag=0xFFFFFFFFFFFFFFFF`, uma solicitação excessiva de permissões.
- O receptor só usa `fsp-srv` para montar o SD e gravar `sdmc:/3dswitch-rust.log`; não usa acesso a saves, BIS, GameCard, atualizações ou dados de outros títulos.
- Reduzido `fs_access_control.flags` para `0x0000000000200000`, somente bit 21 (`SdCard`), conforme a tabela pública de `FsAccessFlag` do NPDM.
- Próxima verificação: rebuild e reexecutar `tools/inspect_nsp.py`; confirmar que o NPDM final solicita apenas o bit SDCard antes de qualquer teste de carregamento.

## Diagnóstico de rede 3DS/Azahar — 16/12/2026
- A captura do Azahar mostra o cliente 3DS executando e aguardando a descoberta UDP na porta 6000; isso confirma a inicialização gráfica e do loop principal, mas ainda não confirma tráfego UDP nem conexão ao receiver.
- Adicionado `tools/mock_receiver.py`, receptor de teste para PC que responde ao broadcast, valida o pacote binário de 25 bytes e envia ACKs. Ele permite separar problemas de rede/descoberta do cliente de problemas específicos do receiver Switch/`hiddbg`.
- O mock não simula o controle virtual e não substitui testes no console. O teste depende de o Azahar encaminhar os datagramas UDP do ambiente emulado ao host.


## Checkpoint de inicialização e diagnóstico 3DS — 16/12/2026
- Adicionado `ctru::set_panic_hook(true)` no início do entrypoint para encaminhar panics ao applet nativo de erro do 3DS quando os serviços gráficos estiverem disponíveis.
- A inicialização agora é dividida em duas fases: APT/GFX/HID primeiro; SOC e sockets somente após pressionar A.
- Falhas de HID, SOC, bind UDP, broadcast ou timeout são exibidas na tela e mantêm o aplicativo aberto até a saída pelo HOME, em vez de encerrar via `expect()`.
- Objetivo do próximo teste no Azahar: verificar se a tela do checkpoint fica aberta antes de A; depois pressionar A para isolar a etapa SOC/UDP.
- Alteração publicada em `3ds/src/main.rs`; build e teste no Azahar ainda pendentes.


## Build do checkpoint de inicialização 3DS — 16/12/2026
- Build local do cliente 3DS executado após atualizar a branch até `88e6f97`: `cargo 3ds build -p dswitch-3ds --release`.
- **Compilação concluída com sucesso** em 2,15 s; o `cargo-3ds` gerou SMDH e 3DSX.
- Artefato: `target/armv6k-nintendo-3ds/release/dswitch-3ds.3dsx`, 461 KiB.
- SHA-256: `68f560c88aa8a0eb4929878d9a58aedf6a46cd7380d80ba26aeae13f47457842`.
- Este resultado valida compilação/empacotamento, mas ainda não valida abertura no Azahar. Próximo checkpoint: confirmar que a tela de inicialização APT/GFX/HID permanece aberta antes de iniciar SOC/rede.


## Correção de colisão da porta UDP local no cliente 3DS — 16/12/2026
- No Azahar, após a inicialização do SOC, o bind fixo do cliente em UDP/6001 retornou `address already in use` (OS error 112).
- O mock PC usa UDP/6000; as portas são diferentes e não há conflito direto mock/cliente. Como o protocolo recebe as respostas no mesmo socket que enviou a descoberta, o cliente não precisa reservar uma porta conhecida.
- Removido `CLIENT_PORT=6001`; o cliente agora faz bind em `0.0.0.0:0`, deixando o sistema escolher uma porta local livre e registra o endereço local selecionado.
- O receptor Switch e o mock já respondem ao endereço/porta de origem de cada datagrama, portanto permanecem compatíveis com a porta dinâmica.
- Próximo teste: rebuild do cliente, iniciar o mock em UDP/6000 e verificar a mensagem "Socket UDP local ativo em ..." seguida dos pedidos de descoberta e pacotes.


## Validação local do cliente com porta UDP dinâmica — 16/12/2026
- Após atualizar a branch até `4f65d42`, `cargo test -p dswitch-protocol` concluiu com **3 testes aprovados, 0 falhas**.
- `cargo 3ds build -p dswitch-3ds --release` concluiu com sucesso e gerou SMDH/3DSX.
- Artefato `target/armv6k-nintendo-3ds/release/dswitch-3ds.3dsx`: 465 KiB.
- SHA-256: `c5a15951fa9cca6521516b3927f060276191853ad5d0f473ae504086e6e71330`.
- A compilação confirma a integração do bind UDP dinâmico, mas ainda não confirma a execução no Azahar nem o recebimento pelo mock UDP. Próximo teste: iniciar `tools/mock_receiver.py`, abrir este 3DSX no Azahar, pressionar A e observar a descoberta/pacotes.


## Descoberta UDP confirmada no Azahar — 16/12/2026
- O usuário confirmou execução do novo cliente no Azahar: socket UDP local dinâmico ativo em `0.0.0.0:51980`, rede pronta e mensagem `Receptor encontrado: 192.168.0.123`.
- Isso confirma inicialização SOC/socket, envio do broadcast e recebimento da resposta de descoberta pelo cliente.
- Ainda não há confirmação observada do recebimento dos pacotes de controle de 25 bytes pelo mock; aguarda-se a saída do terminal do mock para validar o tráfego contínuo de entrada e ACKs.


## Primeiro pacote de controle recebido pelo mock — 16/12/2026
- O mock PC recebeu o pedido de descoberta do Azahar em `192.168.0.123:51980` e respondeu com sucesso.
- Em seguida recebeu um datagrama de controle válido: `Pacotes=1 tipo=0x05 botoes=0x00000001 R=(0,0) L=(0,0)`.
- O decoder do mock confirmou magic, tamanho de 25 bytes e extraiu os campos do pacote. `tipo=0x05` indica flags de botões e analógico esquerdo; `botoes=1` corresponde ao bit A, possivelmente ainda pressionado no momento em que A iniciou a rede.
- Isso confirma o caminho cliente 3DS/Azahar -> UDP -> mock PC e a estrutura do primeiro pacote. Ainda falta observar pacotes seguintes sob entradas variadas para validar botões e Circle Pad em movimento, bem como ACKs recorrentes.


## Melhoria do log do mock por mudança de entrada — 16/12/2026
- O mock agora imprime imediatamente quando qualquer campo de entrada muda (tipo, botões ou eixos), mantendo também um resumo a cada 60 pacotes sem alteração.
- Isso torna visíveis os testes de cada botão e movimento do Circle Pad sem depender de esperar o contador periódico.
- Alteração publicada em `tools/mock_receiver.py`; teste local do comportamento revisado ainda pendente.


## Instrumentação de envio UDP e leitura HID no cliente 3DS — 16/12/2026
- Como o usuário observou somente o primeiro pacote após a confirmação A, foi adicionada instrumentação no cliente 3DS para distinguir leitura HID, envio e recebimento no mock.
- Enquanto conectado, o cliente agora mostra cada mudança de botões/Circle Pad, conta datagramas UDP enviados e exibe um resumo a cada 60 envios.
- Erros de `send_to` são contabilizados e exibidos no primeiro erro e a cada 30 ocorrências; antes eram descartados silenciosamente.
- A instrumentação não altera o formato do pacote nem a frequência de envio; a compilação e o novo teste no Azahar ainda estão pendentes.


## Diagnóstico de continuidade e ACK UDP — 16/12/2026
- O usuário confirmou que Azahar leu A e `send_to` retornou 25 bytes; o mock recebeu e decodificou o primeiro pacote.
- Para evitar a lacuna anterior nos logs (resumo do cliente a cada 60 envios e mock sem resumo até 60 pacotes quando o estado permanecia constante), o cliente agora informa o progresso a cada 12 datagramas.
- O mock agora resume a cada 12 pacotes e imprime explicitamente cada ACK enviado ao cliente.
- Próximo teste: rebuild do 3DS, reiniciar o mock atualizado, iniciar a rede e observar a sequência 12/24/36 no cliente e no mock, além dos ACKs.

- Instrumentação adicional: o cliente 3DS também exibe o contador de ACKs UDP recebidos, permitindo verificar o caminho de retorno do mock ao Azahar.


## Heartbeat de sessão UDP 3DS/mock — 16/12/2026
- A ausência de pacotes após o primeiro não estava explicada apenas pelos contadores antigos; instrumentação estendida para resumir a cada segundo o número de frames do loop, pedidos de descoberta, datagramas enviados, ACKs recebidos, erros de envio/recepção e peer atual.
- O cliente agora contabiliza e relata erros inesperados de recepção, além dos erros de envio.
- O mock PC passou a usar timeout de 1 segundo e informa quando fica sem datagramas, mostrando o total válido recebido.
- Objetivo do próximo teste: localizar se o loop segue ativo, se o contador tx avança, se ACK retorna e se o host deixa de receber pacotes.
- Build e teste no Azahar após essa instrumentação ainda pendentes.

- Revisão da própria instrumentação encontrou que o contador `frames` do heartbeat estava declarado, mas não era incrementado. Corrigido antes do próximo teste; commit `c89ef97`.


## Correção do contador de frames no loop correto — 16/12/2026
- O build do usuário detectou `frames not found`: o incremento do contador tinha sido inserido por engano também no loop de espera pelo botão A, antes da declaração do contador.
- Removido o incremento indevido do loop pré-rede; permanece uma única incrementação dentro do loop de rede, depois da declaração de `frames`.
- Revisado o arquivo publicado: duas ocorrências de `while apt.main_loop()`, exatamente uma ocorrência de incremento, localizada no segundo loop (rede).
- Commit corretivo: `e47c9ee`. O cliente precisa ser recompilado; nenhum resultado de build foi presumido.


## Build do heartbeat UDP corrigido no cliente 3DS — 16/12/2026
- Após atualizar até `c78debc`, `cargo test -p dswitch-protocol` passou: 3 testes, 0 falhas.
- `cargo 3ds build -p dswitch-3ds --release` concluiu com sucesso; SMDH e 3DSX gerados.
- Artefato: `target/armv6k-nintendo-3ds/release/dswitch-3ds.3dsx`, 469 KiB.- SHA-256: `bfd24d098a51c929e9593b3b09be4a162621e09b3aa0d6824b35b4316f3fe25d`.
- O build valida que o heartbeat/diagnóstico compila, mas o comportamento contínuo de envio/ACK ainda depende de novo teste no Azahar e no mock atualizado.


## Recepção UDP não bloqueante no cliente 3DS — 16/12/2026
- Após o usuário observar que o mock recebe a descoberta e somente um pacote de entrada, a sequência do loop foi revista.
- Hipótese técnica: `recv_from()` com `set_read_timeout(1 ms)` pode bloquear no backend de socket do 3DS. Como o mock só envia ACK após 12 pacotes, isso pode criar espera circular depois do primeiro datagrama.
- Substituído o timeout de leitura por `UdpSocket::set_nonblocking(true)`. O loop já trata `WouldBlock` como ausência normal de dados; assim a leitura não deve impedir o envio contínuo de controles.
- Alteração publicada em `3ds/src/main.rs` no commit `f1d4a7b`.
- Build e teste no Azahar ainda pendentes; esta é uma correção baseada na análise do fluxo, não um resultado de runtime confirmado.


## Transmissão UDP contínua e botões confirmados no Azahar — 16/12/2026
- Após ativar `UdpSocket::set_nonblocking(true)`, o usuário confirmou que o mock recebeu continuamente 216 datagramas válidos do cliente Azahar, sem voltar à situação de apenas um pacote.
- O mock enviou ACKs nos pacotes 12, 24, 36, ... 216, confirmando o fluxo contínuo de recepção e envio de confirmações pelo PC.
- Foram observadas mudanças reais nos campos de botões, incluindo `0x00000001`, `0x00000002`, `0x00000003` e `0x00001000`; isso comprova a chegada de diferentes estados de entrada.
- Os eixos do Circle Pad permaneceram em `(0,0)` em todas as linhas fornecidas. O analógico ainda precisa de um teste dedicado.
- Status: descoberta, envio contínuo de pacotes, mudanças de botões e ACKs do mock confirmados no Azahar. Comunicação com o mock não comprova ainda o controle virtual no Switch físico.


## Circle Pad validado no mock Azahar — 16/12/2026
- O usuário confirmou movimento do Circle Pad nos quatro sentidos. O mock observou mudanças nos dois eixos, incluindo valores positivos e negativos, e retorno a `L=(0,0)` após soltar.
- Pacotes observados: 300; ACKs enviados pelo mock nos múltiplos de 12 até 288 (a saída colada termina em 300).
- Os estados de botões também foram observados durante o teste, incluindo `0x00004000`.
- **Pendência de calibração:** os valores de eixo chegaram a aproximadamente `±39422`, acima do limite normalizado esperado `±32767` definido por `map_axis` em `protocol/src/lib.rs`. Como esse resultado não deveria sair da implementação atual com clamp em ±156, verificar se o 3DSX executado corresponde ao source/build mais recente e adicionar validação do intervalo antes de declarar a escala do Circle Pad finalizada.
- Status: caminho Azahar/3DS -> mock PC, fluxo contínuo, botões e resposta do analógico comprovados. O receiver/hiddbg do Switch ainda não foi testado no console.


## Revisão da assinatura ACID e fluxo de boot2 Atmosphère — 16/12/2026
- Revisada a implementação atual do Atmosphère: o loader verifica a assinatura ACID do conteúdo-base somente quando `StorageId != None` ou o Program ID está na faixa de aplicações. `ValidateMeta` só tenta validação de dados de conteúdo quando `check_verification_data` foi ativado por essa etapa.
- A faixa de aplicações declarada por Atmosphère é `0x0100000000010000..0x01FFFFFFFFFFFFFF`; o ID deste protótipo `0x430000000000ACDC` está fora dela.
- O boot2 do Atmosphère percorre programas sinalizados e os inicia com `ProgramLocation::Make(program_id, StorageId::None)`. A documentação atual coloca a flag vazia em `/atmosphere/contents/<program_id>/flags/boot2.flag`.
- **Correção de conclusão anterior:** a assinatura ACID zerada de `cargo-nx AcidBehavior::Empty` não é, por si só, bloqueio para este fluxo específico de sysmodule personalizado (ID não-aplicação + boot2/StorageId::None). Não deve ser confundida com a assinatura de um título de aplicação.
- Confirmado na implementação Linkle usada pelo `cargo-nx` que o valor `fs_access_control.flags` é gravado tanto no ACID FAC quanto no ACI0 FAC. O verificador agora lê e compara ambos, exigindo somente `SdCard` (bit 21).
- `memory_region=2` em Linkle gera os bits PoolPartition=2, identificado pelo Atmosphère como `PoolPartition_System`; ACID flags `0x9` correspondem a Production + PoolPartition_System.
- Atualizados `README.md`, `switch/Cargo.toml` e `tools/inspect_nsp.py`. A validação do NPDM local precisa ser repetida com o novo verificador. Ainda não houve teste de boot2 nem de execução no Switch físico.


## Endurecimento do verificador NPDM — 16/12/2026
- Endurecido `tools/inspect_nsp.py`: confere agora `ACID.signed_size == acid_size - 0x100`, exige o ACID FAC completo (mínimo 0x2C bytes) e valida que o FAC começa após o cabeçalho ACID.
- O verificador mantém as checagens de perfil sysmodule Atmosphère (Program ID fora da faixa de aplicações, Production, PoolPartition_System), serviços/SVCs e comparação exata das permissões ACID FAC e ACI0 FAC (`SdCard` apenas).
- Próxima etapa local: `git pull --ff-only` e executar o verificador no PFS0 já gerado. O binário não mudou desde o último build do Switch; esta alteração é no verificador/documentação.


## Tipo de processo System explícito no NPDM — 16/12/2026
- Revisão do código Atmosphère mostrou que `MakeProgramInfoFlag` determina Application/Applet/SystemModule a partir da KAC `ApplicationType` (CapabilityId 13); o valor 0 representa `ProgramInfoFlag_SystemModule`.
- O manifesto não declarava essa capacidade explicitamente. Adicionado `program_type = "system"` em `switch/Cargo.toml`; Linkle serializa `system` como valor 0.
- Atualizado `tools/inspect_nsp.py` para identificar cada KAC pelo ID codificado (trailing-zero count de `~word`), separar SyscallMask, ApplicationType e KernelVersion, e exigir exatamente um `ApplicationType=system`.
- Verificação isolada da decodificação com as palavras KAC conhecidas: ThreadInfo=3, quatro máscaras syscall=4, ApplicationType=13, KernelVersion=14.
- A geração do NPDM será validada no próximo build do Switch; nenhuma execução no console foi presumida.


## Comparação integral ACID/ACI0 no verificador — 16/12/2026
- O verificador agora lê SAC e KAC do ACID em adição ao FAC e compara os serviços e os bytes de KAC com os limites correspondentes do ACI0.
- Isso replica as relações importantes para a validação de capacidades: serviços solicitados devem estar autorizados e os KAC de ACI0 precisam corresponder ao perfil permitido em ACID.
- A comparação estática foi adicionada em `tools/inspect_nsp.py`; ainda precisa ser executada no ambiente local contra o artefato PFS0 recém-gerado após adicionar `program_type = "system"`.


## Offset exato do ACID FAC conferido contra Linkle — 16/12/2026
- Ajustado o verificador para exigir o offset ACID FAC exato `0x240` e o tamanho exato `0x2C` emitidos pelo Linkle utilizado por `cargo-nx`.
- O offset considera os 0x100 bytes da assinatura ACID mais a estrutura `Acid` completa de 0x140 bytes (incluindo a chave pública NCA); a validação anterior só exigia um limite inferior mais permissivo.
- A mudança é somente no verificador. O próximo rebuild do Switch já incluirá a nova capacidade `program_type = "system"`; em seguida, o NPDM gerado deve passar pela versão endurecida do inspector.


## Correção das SVCs exigidas pelo startup de nx 0.6.0 — 16/12/2026
- O primeiro boot do sysmodule encerrou com Atmosphère `2168-0008 (0x10A8)`, correspondente a `UndefinedSystemCall`.
- Revisada a sequência do runtime `aarch64-switch-rs/nx` na tag `0.6.0`: `__nx_rrt0_entry` chama `svc::query_memory` (SVC `0x06`) antes de entrar em `normal_entry()`; depois, `vmem::initialize()` consulta os limites de memória via `svc::get_info` (SVC `0x29`) antes de chamar o `main()` do projeto.
- Nenhuma dessas duas SVCs constava no NPDM anterior. A ausência de `QueryMemory` é a primeira divergência cronológica e é uma causa direta compatível com o erro observado; `GetInfo` também precisa ser autorizada para completar o startup.
- Adicionadas `QueryMemory` e `GetInfo` em `switch/Cargo.toml`. O inspector passou a nomear e exigir ambas as capacidades KAC.
- **Estado:** correção publicada para novo build e inspeção estrutural. Ainda não há confirmação de boot no Switch; manter `flags/boot2.flag` removido até validar o próximo NPDM e revisar o novo teste.


## Build do receiver com SVCs de inicialização corrigidas — 16/12/2026
- O usuário atualizou até `c63d6a6` e executou `cargo nx build -p dswitch-switch --release`; build concluído com sucesso.
- `tools/inspect_nsp.py` passou integralmente: PFS0, NSO0 e NPDM estruturalmente válidos.
- NPDM declara 16 SVCs, incluindo agora `QueryMemory (0x06)` e `GetInfo (0x29)`, necessárias no startup de `nx 0.6.0`.
- ACID FAC e ACI0 FAC continuam com `0x0000000000200000` (somente SdCard); ApplicationType=system; Program ID `0x430000000000ACDC`; serviços e KAC ACID/ACI0 coerentes.
- Artefato local: `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`, 67.203 bytes.
- SHA-256: `433de064609687cb32436318f7e6fd003fbbf02c677876367efbcdbfeaf12667`.
- Uma sequência invisível antes do primeiro `export` foi rejeitada pelo Bash, mas o script continuou e o build/inspector concluíram com sucesso; `DEVKITPRO` estava disponível no ambiente efetivo.
- Próximo passo: teste controlado de boot com este novo PFS0, mantendo autostart desativado até substituir o artefato antigo e reativá-lo deliberadamente. Não declarar correção de runtime até confirmação no console.


## SVC ExitProcess identificada no crash do receiver — 16/12/2026
- O executável intermediário ELF foi localizado sem extensão em `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch`; seus endereços virtuais coincidem com os offsets relativos do módulo NSO.
- O endereço de crash `PC - base = 0xC4B0` decodifica exatamente para `nx::svc::asm::exit_process`, instrução AArch64 `svc #0x7`. O LR relativo `0xCE90` resolve para `nx::rrt0::exit`.
- A SVC `ExitProcess (0x07)` não estava na whitelist KAC. O runtime `nx 0.6.0` chama `rrt0::exit` quando `main()` retorna; o receiver também tem retornos explícitos quando `hiddbg_bridge_init()` ou `switch_net_init()` falham, e nesses caminhos grava o código de erro em `sdmc:/3dswitch-rust.log`.
- Adicionada a permissão exata `ExitProcess` ao NPDM em `switch/Cargo.toml` e ao conjunto esperado em `tools/inspect_nsp.py`. Não foram ampliadas outras permissões.
- Commits: `2fbc183` (NPDM) e `6f2aa35` (inspector).
- **Interpretação ainda pendente:** a instrução que falhou foi identificada, mas PC/LR não distinguem sozinhos um retorno normal do `main()` de um encerramento pelo caminho de panic/abort. Após rebuild e boot, verificar `sdmc:/3dswitch-rust.log`: mensagens de falha de hiddbg/rede apontam o código original; ausência do arquivo sugere falha antes da entrada em `main()` ou antes de abrir o log.
- Próxima etapa: reconstruir o receiver, confirmar que o inspector lista 17 SVCs incluindo `ExitProcess`, testar no Switch e trazer o conteúdo de `sdmc:/3dswitch-rust.log` (ou confirmar que o arquivo não foi criado). Nenhum build/hardware test foi executado por esta atualização remota.


## Rebuild com ExitProcess autorizado — 16/12/2026
- Após atualizar o checkout até `bd22ef0`, o usuário executou o build no terminal MSYS2 com `cargo nx build -p dswitch-switch --release`; o cargo-nx concluiu a geração do PFS0.
- O inspector foi executado sobre `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp` e aprovou integralmente PFS0, NSO0 e NPDM.
- NPDM confirmou 17 SVCs incluindo `ExitProcess (0x07)`; KAC e ApplicationType permanecem coerentes, ACID/ACI0 FAC continuam restritos a SdCard, serviços preservados e assinatura ACID vazia no perfil de sysmodule customizado.
- Artefato: 67.203 bytes; SHA-256 `b7664a8edafe2bd5c58dfbbbe73b24dd1a67f8ce9f0bde335315d254d4038aa5`.
- O tempo do cargo foi 0,15 s, compatível com rebuild incremental/repacotamento após mudança apenas de metadados NPDM; não houve mudança do código principal do NSO nesta etapa.
- A validação foi estrutural, não de execução. O teste de boot no Switch e a leitura de `sdmc:/3dswitch-rust.log` ainda estão pendentes. Manter o procedimento controlado: substituir primeiro o PFS0 em `sdmc:/atmosphere/contents/430000000000ACDC/exefs.nsp`, habilitar o boot2 somente para o teste e registrar o log resultante.


## Primeiro boot do Switch sem crash com o receiver — 16/12/2026
- O usuário testou no Switch físico o pacote gerado após autorizar `ExitProcess (SVC 0x07)`; o console iniciou sem o crash anterior do Atmosphère.
- Artefato testado: `dswitch-switch.nsp`, SHA-256 `b7664a8edafe2bd5c58dfbbbe73b24dd1a67f8ce9f0bde335315d254d4038aa5`.
- Este é o primeiro resultado positivo de boot/runtime do receiver; confirma que o crash de inicialização anterior foi eliminado com a permissão SVC faltante.
- Ainda não está confirmado se o receiver concluiu a inicialização de `hiddbg` e BSD/UDP, nem se o controle virtual aparece e responde ao cliente 3DS.
- Próxima verificação: ler `sdmc:/3dswitch-rust.log` e testar a conexão do 3DS. Classificar separadamente boot sem crash, controle virtual anexado e entrada 3DS recebida/aplicada.


## Receiver independente da montagem do SD — 16/12/2026
- O usuário confirmou que `boot2.flag` continua presente, mas não encontrou `3dswitch-rust.log` e não observou o controle virtual. No fluxo anterior, `fs::initialize_fspsrv_session()`, `mount_sd_card()` e `open_file()` eram executados com `expect()` antes de chamar `hiddbg_bridge_init()`; qualquer falha de FSP/SD encerrava o receiver antes de criar o controle e antes do primeiro log.
- Reordenado `switch/src/main.rs`: inicializa primeiro o controle virtual (`hiddbg`) e o receiver UDP; somente depois tenta abrir o log no SD.
- A inicialização do log agora é best-effort (`Option<FileAccessor>`): falha no FSP/SD não impede o loop UDP nem derruba o controle virtual. Os registros continuam sendo escritos quando o SD estiver disponível. Os caminhos de falha de hiddbg/rede também tentam abrir o log depois da falha para registrar o código de retorno.
- Commit: `60df2a2`.
- **Build e teste no console pendentes.** O próximo build precisa confirmar compilação da macro de log opcional; depois testar no Switch se o controle aparece mesmo quando o log não é criado. Se aparecer, a camada FSP/SD era o bloqueio da inicialização anterior.


## Build do receiver com inicialização prioritária de controle e rede — 16/12/2026
- O usuário atualizou o checkout até `75d90d9` no MSYS2 com `git pull --ff-only`.
- `cargo nx build -p dswitch-switch --release` concluiu com sucesso em 2,05 s, recompilando `dswitch-switch`.
- `tools/inspect_nsp.py` passou integralmente: PFS0, NSO0, META, ACID, ACI0, serviços, FSAC e KAC.
- NPDM manteve 17 SVCs autorizadas, incluindo `ExitProcess (0x07)`, `ApplicationType=system`, ID `0x430000000000ACDC` e FAC restrito a SdCard.
- Novo artefato `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`: 67.156 bytes; SHA-256 `1efe7236bdb2bd4b6a9b54cb604bd744c94c0d54a2aa133d0280d6a391fb4558`.
- **Estado:** build e validação estrutural confirmados pelo usuário; nova versão ainda não testada no Switch físico. Próximo passo é substituir `sdmc:/atmosphere/contents/430000000000ACDC/exefs.nsp` por este pacote, manter `boot2.flag` para o teste e verificar se o controle virtual aparece e se o log é criado.


## Reboot do Switch com inicialização prioritária de controle — 16/12/2026
- O usuário substituiu o PFS0 pela build `1efe7236bdb2bd4b6a9b54cb604bd744c94c0d54a2aa133d0280d6a391fb4558`, manteve `boot2.flag` e confirmou que o console reiniciou sem problemas.
- Resultado: o fluxo de boot2 com a versão que inicializa hiddbg e UDP antes da tentativa de montar o SD não reproduziu o crash anterior.
- Ainda não confirmado se o controle virtual aparece, se `3dswitch-rust.log` foi criado ou se o receiver responde ao cliente 3DS.
- Próxima verificação: confirmar a presença do controle virtual na tela de controles do Switch; em seguida, testar o cliente 3DS e verificar o log quando disponível.


## Verificação HDLS e tolerância à inicialização tardia no boot2 — 16/12/2026
- Revisada a sequência do bridge contra libnx `hiddbg.c/hiddbg.h` e o inicializador de controle do sys-botbase. Tipo `HidDeviceType_FullKey3`, interface Bluetooth e work buffer alinhado de 0x1000 bytes correspondem ao padrão conhecido de HDLS.
- O bridge antes retornava diretamente o resultado de `hiddbgSetHdlsState()` sem confirmar pelo comando HDLS se o dispositivo estava realmente anexado. Agora chama `hiddbgIsHdlsVirtualDeviceAttached(g_session, g_controller, &attached)` e expõe o estágio de inicialização para diagnóstico (SM, set:sys, leitura da versão, hid:dbg, work buffer, attach, set state e verificação).
- O receiver agora tenta inicializar o hiddbg até 30 vezes, com intervalo de 1 segundo, limpando qualquer estado parcial antes da tentativa seguinte. Isso cobre serviços Horizon indisponíveis no instante em que o Atmosphère dispara o programa pelo boot2.
- O log SD é tentado antes da inicialização dos serviços e permanece opcional; erros incluem etapa, tentativa e Result quando o filesystem está disponível.
- Corrigido também um erro de ciclo de vida: anteriormente, qualquer falha do BSD/UDP chamava `hiddbg_bridge_shutdown()`, removendo um controle virtual que já tivesse sido anexado. Agora o controller permanece anexado enquanto a rede tenta inicializar novamente a cada segundo; uma falha de rede não apaga mais a evidência/estado do HDLS.
- Commits: `f2e2cb7` (etapas + confirmação HDLS), `873015e` (retry de boot2 e preservação do controle durante retry de rede).
- **Build e teste físico pendentes.** Próximo passo: `git pull --ff-only`, rebuild do Switch e inspector. No teste físico, verificar se o controle aparece mesmo antes de abrir o 3DS; depois verificar `3dswitch-rust.log` para identificar a etapa e Result se não aparecer.

## Build e validação estrutural após verificação HDLS — 16/12/2026
- O usuário atualizou o checkout local até o commit `0f94d64` com `git pull --ff-only`.
- `cargo nx build -p dswitch-switch --release` concluiu com sucesso; compilação release finalizada em 1,68 s e PFS0 gerado com `main` e `main.npdm`.
- `tools/inspect_nsp.py` aprovou as verificações estruturais de PFS0, NSO0 e NPDM.
- O NPDM confirma nome `3DSWITCH`, Program ID `0x430000000000ACDC`, ApplicationType `system`, permissões de filesystem somente SdCard, serviços `bsd:s`, `fsp-srv`, `hid:dbg`, `set:sys` e 17 SVCs autorizadas, incluindo `ExitProcess`.
- Artefato local: `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`, 67.920 bytes.
- SHA-256: `e5a86af5d385e3f4b584a20f049fa545e6bddadf0557b92b4a9a21017330467f`.
- **Status:** build e validação estrutural confirmados pelo usuário. Ainda não há resultado de boot/teste físico desta versão nem confirmação de que HDLS anexou o controle.
- Próximo teste: fazer backup do `exefs.nsp` atual no SD, substituí-lo por este artefato, manter `flags/boot2.flag` ativo durante o teste, reiniciar o Switch e verificar o controle virtual antes de abrir o cliente 3DS. Consultar `sdmc:/3dswitch-rust.log` para a etapa/Result de hiddbg se o controle não aparecer.

## Teste físico após build com verificação HDLS — 16/12/2026
- O usuário instalou no SD o artefato gerado com SHA-256 `e5a86af5d385e3f4b584a20f049fa545e6bddadf0557b92b4a9a21017330467f`, manteve `flags/boot2.flag` e reiniciou o Switch.
- O console iniciou sem crash, porém **o controle virtual não apareceu** na tela de controles.
- O resultado confirma apenas que o sysmodule não provocou o crash de boot anterior; não confirma sucesso do `hiddbg`.
- A revisão do fluxo contra libnx e sys-botbase confirma que `FullKey3`, interface Bluetooth, work buffer alinhado de 0x1000 bytes e a sequência attach/set-state correspondem ao padrão HDLS utilizado por projetos existentes.
- Próxima evidência necessária: conteúdo (ou ausência) de `sdmc:/3dswitch-rust.log`. O código atual registra tentativa, etapa HDLS e Result; isso permitirá distinguir falha em SM, set:sys, hid:dbg, criação do work buffer, attach do dispositivo, publicação do estado ou verificação.
- Não iniciar ainda o cliente 3DS nem fazer outro rebuild sem obter esse diagnóstico.

## Diagnóstico ausente e retry de montagem do log SD — 16/12/2026
- O usuário confirmou que, após instalar a build `e5a86af5d385e3f4b584a20f049fa545e6bddadf0557b92b4a9a21017330467f` e reiniciar com `boot2.flag`, o controle virtual não apareceu e o arquivo `sdmc:/3dswitch-rust.log` também não foi criado.
- A revisão identificou que `open_diagnostic_log()` só era chamado uma vez no início do `main()`. Em boot2, se `fsp-srv`/SD ainda não estivesse disponível nesse instante, o receiver continuava sem log e não repetia a inicialização, mesmo durante os 30 retries de hiddbg.
- Também foi evitado chamar `initialize_fspsrv_session()` novamente quando a sessão já estiver inicializada; a crate `nx 0.6.0` contém uma asserção de debug contra inicialização duplicada. A montagem SD passa a ser controlada por estado para não duplicar mounts.
- Alterado `switch/src/main.rs` no commit `76d5e95`: o receiver agora tenta abrir o log após cada falha de hiddbg, durante as tentativas de rede e periodicamente no loop UDP; após cada linha, solicita flush do arquivo. A tentativa FSP foi retirada do início, para não tocar no serviço de arquivos antes de tentar anexar o controle.
- A alteração é diagnóstica e não muda o protocolo UDP nem a sequência HDLS. **Build e novo teste físico ainda pendentes.**
- Próxima etapa: atualizar a branch, compilar e inspecionar o NSP; repetir o boot2 e procurar `sdmc:/3dswitch-rust.log`. Se o arquivo continuar ausente, investigar se o boot2 realmente iniciou o entrypoint e/ou adicionar outro canal de diagnóstico que não dependa da montagem do SD.

## Build e validação do diagnóstico SD com retry — 16/12/2026
- O usuário atualizou o checkout local até `57124b9` com `git pull --ff-only`.
- `cargo nx build -p dswitch-switch --release` concluiu com sucesso em 1,69 s; o NSP foi gerado com `main` e `main.npdm`.
- `tools/inspect_nsp.py` passou integralmente nas verificações PFS0, NSO0 e NPDM.
- NPDM confirmou ApplicationType `system`, Program ID `0x430000000000ACDC`, ACID/ACI0 FAC somente SdCard, serviços `bsd:s`, `fsp-srv`, `hid:dbg`, `set:sys`, e 17 SVCs autorizadas incluindo `ExitProcess`.
- Artefato local: `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`, 68.732 bytes.
- SHA-256: `4778cbdb3c69ddb1015c8ba78b334a1858594a224bb730e6695b6fc8de7cc489`.
- **Status:** compilação e validação estrutural confirmadas pelo usuário; teste físico desta revisão ainda pendente. O inspetor não valida execução no Switch.
- Próxima etapa: backup do ExeFS atual, instalar esta versão no caminho Atmosphère `.../430000000000ACDC/exefs.nsp`, manter `boot2.flag` ativo para o teste e reiniciar. Verificar se o novo retry consegue criar `sdmc:/3dswitch-rust.log`; se aparecer, enviar seu conteúdo para identificar etapa e Result de hiddbg.

## Correção do heap e inicialização de versão do runtime sysmodule — 16/12/2026
- A segunda build com retry SD ainda não criou controle nem `3dswitch-rust.log`; isso sugere que a execução pode estar parando antes de entrar em `main()`, onde começam os retries HDLS e o log.
- Inspecionado diretamente o fluxo `normal_entry()` do runtime `nx 0.6.0`: a sequência é `initialize_heap()`, inicialização do allocator, depois `initialize_version()`, e só então a chamada de `main()`.
- A implementação local de `initialize_heap()` solicitava `0x02000000` (32 MiB) com `svc::set_heap_size(...).unwrap()`. Esse tamanho é inadequado para o `PoolPartition_System` de um sysmodule. Um exemplo público de sysmodule Rust funcional usa 8 MiB e exige múltiplos de 2 MiB: https://github.com/Angle-Brackets/kickstand/blob/fe8114eea55b0402020dbfa454dafb27a106ffe0/daemon/sysmodule/src/main.rs.
- O inicializador padrão `initialize_version()` do próprio `nx 0.6.0` também chama `set:sys` uma única vez e usa `unwrap()` antes de executar `main()`. Em boot2, isso pode transformar uma indisponibilidade transitória do serviço em panic antes dos retries do receiver: https://github.com/aarch64-switch-rs/nx/blob/0.6.0/src/rrt0.rs.
- Commit `047a5e0`: heap do sysmodule reduzido a 8 MiB (alinhado a 2 MiB) e override forte de `__nx__rrt0_initialize_version` adicionado para repetir a obtenção da versão Horizon até `set:sys` responder, preservando o caminho HBL quando uma versão é fornecida pelo loader.
- O bridge C mantém sua leitura própria do firmware para configurar a versão ABI do libnx (`hosversionSet`) antes de chamar `hiddbg`.
- **Status:** revisão estática e alteração remota concluídas; build/inspeção local e novo teste físico ainda pendentes. Não declarar a hipótese do heap como causa confirmada até o próximo resultado no console.

## Inspeção NSP após correção do heap/runtime sysmodule — 16/12/2026
- O usuário forneceu a saída de `tools/inspect_nsp.py` para o artefato local `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`.
- Tamanho: 69.276 bytes.
- SHA-256: `4f907de052002158786cec05b89fa5b52635e1d6b570ddee7311ff4b94f5d94b`.
- PFS0 contém `main` NSO0 (68.224 bytes) e `main.npdm` (956 bytes).
- Inspeção confirmou NPDM estruturalmente válido: nome `3DSWITCH`, ID `0x430000000000ACDC`, perfil de sysmodule, pool partition 2, FAC apenas SdCard, serviços `bsd:s`, `fsp-srv`, `hid:dbg`, `set:sys` e 17 SVCs, incluindo `ExitProcess`.
- Resultado do inspetor: PFS0, NSO0 e NPDM passaram.
- **Limite da validação:** a saída fornecida não inclui o transcript do `git pull` nem do comando de build; portanto, o histórico registra a existência e a inspeção válida do artefato, mas não afirma separadamente o resultado textual desses comandos. O inspetor também não valida boot2 nem execução em console.
- Próxima etapa: instalar esse artefato exato, identificado pelo SHA-256 acima, como ExeFS do sysmodule, reiniciar com `boot2.flag` e verificar se o controle aparece e se algum log é criado.

## Correção do inicializador de heap do runtime nx — 16/12/2026
- No teste físico do artefato com SHA-256 `4f907de052002158786cec05b89fa5b52635e1d6b570ddee7311ff4b94f5d94b`, o controle virtual continuou ausente; o arquivo `sdmc:/3dswitch-rust.log` também não apareceu. Isso ainda não distingue falha antes de `main()` de falha na inicialização HDLS seguida de indisponibilidade do SD.
- Revisão direta de `nx 0.6.0` confirmou a ordem real: `__nx_rrt0_entry` usa `QueryMemory`; `normal_entry()` executa `vmem::initialize()` (consultas `GetInfo`) antes de `initialize_heap()`; depois inicializa o allocator, chama `initialize_version()` e finalmente `main()`. O NPDM já declara `QueryMemory` e `GetInfo`.
- Comparação com o sysmodule Rust de referência Kickstand encontrou uma diferença concreta: o inicializador padrão `nx::mem::alloc::configure_heap()` não apenas solicita o heap com `SetHeapSize`; também consulta a região com `QueryMemory` e, caso faltem permissões de leitura/escrita, chama `SetMemoryPermission`. Nossa implementação manual de `initialize_heap()` pulava essa validação/configuração, e o NPDM não autorizava a SVC `SetMemoryPermission (0x02)`.
- Alterado `switch/src/main.rs`: removida a implementação manual de `initialize_heap()`; agora o projeto define o heap de 8 MiB com `nx::alloc_set_default_heap_size!(SYSTEM_MODULE_HEAP_SIZE)` e usa `nx::rrt0_initialize_heap!()`, preservando a configuração de permissões do runtime oficial.
- Alterado `switch/Cargo.toml`: adicionada somente a SVC `SetMemoryPermission` à whitelist KAC.
- Alterado `tools/inspect_nsp.py`: o mapa e o conjunto obrigatório de SVCs agora incluem `SetMemoryPermission (0x02)`.
- Commits: `ce6ca14` (inicializador oficial), `8720fcf` (permissão NPDM), `39e0b1a` (inspetor).
- **Estado:** alteração remota concluída; build local, inspeção do novo NSP e teste físico ainda pendentes. A hipótese de permissões insuficientes do heap é plausível e agora coberta pelo caminho padrão da crate, mas ainda não está confirmada como causa única.
- Próximo passo: atualizar a branch, compilar e rodar `tools/inspect_nsp.py`; confirmar que o inspector lista 18 SVCs com `SetMemoryPermission (0x02)`; só então instalar e testar o novo artefato no Switch.


## Build e inspeção após correção do inicializador de heap — 16/12/2026
- Para preservar o checkout local anterior, que estava em outra branch e continha alterações locais, foi criado um clone separado em `C:\Users\dias\sys-padlink-3dswitch-rust`, diretamente da branch `prototype/3dswitch-rust`.
- Commit compilado: `1734cd715cad62460750759ef449d6a9d8391938`.
- O usuário executou `cargo nx build -p dswitch-switch --release` a partir de `switch/`; o perfil release terminou com sucesso e o empacotador gerou `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`.
- `tools/inspect_nsp.py` passou integralmente: PFS0, NSO0 e NPDM.
- O NPDM lista **18 SVCs**, incluindo `SetMemoryPermission (0x02)`, `SetHeapSize`, `QueryMemory` e `ExitProcess`. Program ID `0x430000000000ACDC`, ApplicationType `system`, pool partition 2, FAC restrito a SdCard e serviços `bsd:s`, `fsp-srv`, `hid:dbg`, `set:sys`.
- Artefato: `target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`, 69.472 bytes.
- SHA-256: `e1180cca5a2893ea4caf333c74f2cf1550527e0a28180fc3a39fc95f233fe8c4`.
- **Estado:** build e validação estrutural confirmados pelo usuário. O inspetor não valida carregamento pelo boot2 nem execução no Switch físico; o novo teste de hardware permanece pendente.
- Próximo passo: fazer backup do `exefs.nsp` atual, instalar exatamente este artefato em `sdmc:/atmosphere/contents/430000000000ACDC/exefs.nsp`, manter `flags/boot2.flag` ativo para o teste e reiniciar. Verificar primeiro se o controle virtual aparece e, depois, se `sdmc:/3dswitch-rust.log` é criado.


## Confirmação de timestamp do artefato de heap — 16/12/2026
- Após questionamento sobre possível artefato antigo (build anterior por volta de 19:03), o usuário verificou os timestamps no clone separado `C:\Users\dias\sys-padlink-3dswitch-rust`.
- Relógio local na verificação: `2026-12-16 19:33:42 -0300`.
- `switch/src/main.rs` modificado às `19:24:01.021 -0300`; `switch/Cargo.toml` às `19:24:00.999 -0300`.
- Executável Switch atualizado às `19:24:34.080 -0300`; PFS0 `dswitch-switch.nsp` atualizado às `19:24:34.125 -0300`.
- Tamanho do NSP: 69.472 bytes. SHA-256 recalculado pelo usuário: `e1180cca5a2893ea4caf333c74f2cf1550527e0a28180fc3a39fc95f233fe8c4`, idêntico ao valor da inspeção estrutural.
- Conclusão: timestamp e hash confirmam que o artefato inspecionado foi gerado após o build das 19:24, e não é o arquivo antigo das 19:03. O build e a inspeção já haviam terminado com códigos 0 na saída anterior.
- Nota: a primeira linha do comando de timestamp continha um caractere invisível/extra antes da atribuição de `repo`; o shell manteve a variável correta da sessão anterior, como demonstrado pelos caminhos absolutos e timestamps retornados.
- Teste físico no Switch continua pendente.

## 2026-12-28 — receptor Rust com rede independente e controle sob demanda

- Criada a branch isolada `rust/on-demand-hiddbg-20261228` a partir de `prototype/3dswitch-rust`; `main` e a branch-base não foram alteradas.
- Revisão do estado anterior: o receiver tentava inicializar `hid:dbg`, anexar o buffer HDLS e criar o controle virtual antes de abrir UDP. Se essa inicialização falhasse, o processo podia retornar sem disponibilizar a descoberta de rede.
- `switch/src/hiddbg_bridge.c`: separado o bootstrap do Service Manager da inicialização de `hid:dbg`; a sessão SM permanece ativa porque a implementação BSD freestanding resolve `bsd:s`/ `bsd:u` por meio dela.
- `hiddbg_bridge_init()` agora prepara apenas o serviço `hid:dbg`; a anexação do buffer HDLS e do Pro Controller foi movida para o caminho de primeira entrada, em `hiddbg_bridge_apply()`.
- Adicionada `hiddbg_bridge_release()`: neutraliza o estado, destaca o dispositivo e libera o work buffer sem encerrar `hid:dbg`. A limpeza de falhas parciais tenta liberar recursos antes de uma nova tentativa.
- `switch/src/main.rs`: o processo inicializa SM, sobe o listener UDP e só então tenta `hid:dbg` em intervalos aproximados de um segundo. A descoberta continua respondendo enquanto Hiddbg está indisponível.
- O primeiro pacote válido aciona a anexação do controle. O controle e o work buffer são liberados após aproximadamente 2 segundos sem entrada; ACKs continuam sendo enviados a cada 12 pacotes válidos.
- Incluído `<string.h>` explicitamente no bridge para as chamadas `memset`.
- Revisão estática adicional confirmou que o BSD freestanding usa `smGetServiceWrapper`, por isso SM precisa estar ativo antes de `switch_net_init()` e não pode ser encerrado em cada falha transitória de Hiddbg.
- Commits desta branch: `b197a63` (primeira separação do bridge), `c4deb63` (loop UDP independente e anexação sob demanda), `80f5f68` (sessão SM mantida durante retries), `3bec283` (SM inicializado antes do BSD), `449b660` (resultado de liberação baseado na limpeza efetiva), `bd5adfc` (retry quando detach/work buffer falha), `a7fc939` (limite de frequência dos retries após falha de atualização), `99fb74c` (limpeza também após falha no primeiro apply/anexação parcial).
- **Validação:** revisão estática remota concluída. Este ambiente não dispõe de `cargo`, `rustc` nem acesso de rede para clonar e compilar; nenhum build, inspeção NSP ou teste em hardware foi declarado para esta alteração.
- **Próximos testes locais:** `cargo test -p dswitch-protocol`; `cargo nx build -p dswitch-switch --release` a partir de `switch/`; executar `python tools/inspect_nsp.py target/aarch64-nintendo-switch-freestanding/release/dswitch-switch.nsp`; depois testar boot2, resposta UDP de descoberta sem controle anexado, anexação ao primeiro pacote, liberação após 2 s e anexação novamente após novo pacote.

