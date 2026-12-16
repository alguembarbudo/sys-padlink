# Sys-PadLink — Development Log

## 2026-12-14 — protocolo UDP v2

- Branch isolada `work/protocol-v2-20261214` criada a partir de
  `tmp/gemini-review-20261214`; a branch de origem permanece preservada.
- Pacote UDP v2 de 28 bytes com versão e sequência de 16 bits.
- ACK binário de 8 bytes com resultado OK, stale ou error.
- Switch mantém compatibilidade com o pacote legado v1 de 25 bytes.
- Cliente 3DS negocia v2 por handshake e mantém fallback para v1.
- Switch rejeita datagramas v2 duplicados ou antigos com comparação modular.
- Build e testes no hardware/emulador ainda pendentes.

## Próximas etapas

1. Compilar os alvos Switch e 3DS e corrigir incompatibilidades.
2. Validar handshake, ACK, sequência, fallback v1 e estabilidade UDP.
3. Implementar Virtual Pad na tela inferior do 3DS.
4. Adicionar ajustes de deadzone e sensibilidade aos analógicos.
5. Avaliar telemetria e perfis por jogo.

## 2026-12-14 — Virtual Pad e ajuste de analógicos

- Adicionado modo de entrada tátil com três estados: OFF, RIGHT STICK e VIRTUAL PAD.
- Layout virtual exibe 14 comandos do Pro Controller, com hitboxes compartilhadas
  entre desenho e leitura de toque; o 3DS ativa um único botão tátil por vez.
- Virtual Pad ocupa a tela inferior durante a sessão e combina com entradas físicas.
- Deadzone e sensibilidade dos analógicos configuráveis no menu.
- Configuração legada `touchscreen_right_stick=0/1` continua válida.
- Valores padrão de deadzone/sensibilidade: 8% e 100%.
- Build e testes reais ainda pendentes.

## 2026-12-14 — C-Stick e telemetria do 3DS

- Adicionado modo C-Stick opcional (New 3DS) como quarta opção de entrada
  analógica direita. A inicialização IRRST é opcional e, se falhar, não
  interrompe Circle Pad, touchscreen ou Virtual Pad.
- Painel de conexão passa a mostrar bateria do 3DS, sinal Wi-Fi (0–3) e
  leitura do brilho real da tela superior via GSPLCD quando suportada.
- Leituras de bateria, Wi-Fi e LCD são atualizadas uma vez por segundo.
- O painel identifica quando o C-Stick não está disponível.
- Corrigido o vetor de ícones do menu para cobrir todos os cartões.
- Normalizada a indentação dos blocos de handshake e recepção v2 no Switch.
- A leitura do brilho é informativa; o app não altera a configuração do console.
- Build e testes em dispositivo/emulador ainda pendentes.

## 2026-12-14 — revisão do formato v2

- Acrescentadas verificações de compilação para garantir pacote V2 de 28 bytes
  e ACK de 8 bytes nos headers 3DS e Switch.
- Indicador superior diferencia descoberta automática do IP configurado.
- API de bateria confirmada como percentual; leitura LCD permanece informativa.

## 2026-12-14 — documentação de usuário

- README atualizado para descrever Right Input, Virtual Pad, C-Stick,
  deadzone/sensibilidade e telemetria do 3DS.
- Incluída referência à especificação UDP v2.

## 2026-12-14 — correção da inicialização UDP no 3DS

- Removida a chamada a `setsockopt(SOL_SOCKET, SO_BROADCAST, ...)` do cliente 3DS.
- No libctru, `SO_BROADCAST` é definido como `0x0000` e marcado como desnecessário/compatibilidade; enviar essa opção ao serviço SOC podia resultar em `EINVAL`.
- O broadcast UDP do 3DS não depende dessa chamada.
- Em caso de falha real no `bind()`, o código agora preserva `errno` antes de fechar o socket.
- Recompilação e teste de execução desta correção ainda pendentes.

## 2026-12-14 — diagnóstico de inicialização do sysmodule Switch

- Adicionados logs de inicialização para `hiddbgInitialize`, alocação da work buffer,
  `socketInitialize`, attach da work buffer, criação do dispositivo virtual,
  criação do socket UDP e `bind()` na porta 6000.
- Build com `-DDEBUG` grava `sdmc:/sys-padlink-debug.log`, inclusive quando
  a inicialização falha antes de abrir o socket.
- Registrados datagramas recebidos com IP/porta de origem e resultados dos envios
  de resposta/ACK, com flush imediato do arquivo.
- Build diagnóstica temporária; ainda não validada em execução no console.

## 2026-12-14 — prioridade para conexão UDP unicast no 3DS

- O cliente 3DS agora lê primeiro `sdmc:/3ds/padlink.ini` e tenta consultar o Switch diretamente pelo IP configurado.
- A descoberta por broadcast só é usada quando não existe IP estático válido; assim, um erro EACCES (13) no broadcast não interrompe a tentativa de conexão unicast.
- O painel mantém o resultado real da consulta direta em `SW`, em vez de deixar a mensagem antiga de falha do broadcast aparentar ser o estado da conexão.
- Build e teste no Azahar/hardware ainda pendentes para esta alteração.


## 2026-12-15 — servidor UDP independente do Hiddbg e botão STOP TX

- O sysmodule associa o socket UDP à porta 6000 antes de tentar anexar o buffer Hiddbg e o controle virtual.
- Falhas de inicialização do Hiddbg, do buffer ou do dispositivo virtual não encerram o servidor UDP; PADLINK_STATUS e PADLINK_V2_HELLO continuam disponíveis para diagnóstico e negociação.
- PADLINK_STATUS informa o estado do buffer e do dispositivo virtual, além do último resultado Hiddbg.
- O laço do sysmodule não depende mais de appletMainLoop.
- O cliente 3DS ganha botão tátil STOP TX na tela inferior. O botão envia PADLINK_RELEASE, interrompe o envio contínuo, fecha somente a sessão UDP e retorna ao menu sem fechar o aplicativo.
- O botão ocupa os 18 pixels superiores da tela inferior para não conflitar com as hitboxes do Virtual Pad.
- START + SELECT continua como atalho de saída do aplicativo.
- Build e validação no Switch/Azahar ainda pendentes.


## 2026-12-15 — Sysmodule startup diagnostics

- Moved BSD/socket initialization ahead of optional HID/Hiddbg setup.
- Removed fatal startup aborts for HID initialization failures; those errors are recorded while UDP diagnostics continue whenever the socket service is available.
- Added explicit startup result logging for SM, socket, SetSys, HID, and Hiddbg.
- Build the diagnostic NSP with \`DEFINES=-DDEBUG\` to write \`sdmc:/sys-padlink-debug.log\`.
- Functional Switch/Azahar validation remains pending; no runtime success is claimed.


## 2026-12-15 — Global START + SELECT exit shortcut

- Fixed the setup menu so START + SELECT is checked with `hidKeysHeld()` on every menu frame, including the main menu, button mapping, and input-test screens.
- Save current settings before returning the menu's exit result.
- Replaced the dashboard footer hint with an always-visible START + SELECT exit instruction.
- The existing transmission-loop shortcut and STOP TX behavior are unchanged.
- Runtime validation on Azahar is pending.


## 2026-12-15 — Interface visual, controles e PT-BR

- Criado preparador de miniaturas de controles em Python padrão, sem Pillow ou ImageMagick.
- A folha de referências já versionada gera cinco miniaturas BGR8 compactas: Joy-Con, DualSense, Xbox, Steam Deck e controle retrô.
- Miniaturas são convertidas e incorporadas ao executável 3DS durante o build; Switch Pro mantém o desenho vetorial nativo.
- Menu principal, mapeamento, teste de entrada, Virtual Pad, transmissão e estados de conexão foram localizados para português brasileiro.
- Adicionado suporte a glifos UTF-8 para Á, Ã, Ç, É, Í, Ó, Õ e Ú no renderizador bitmap.
- Adicionada renderização com largura máxima para impedir que textos ultrapassem cartões e cabeçalhos.
- Os rótulos do Virtual Pad foram encurtados/localizados e o botão de parada passou a exibir apenas “PARAR”.
- O helper de imagens e as alterações visuais ainda precisam de compilação e validação em Azahar; comunicação UDP, STOP TX e START + SELECT não foram alterados intencionalmente.

- Revisão posterior: corrigida a chamada do renderizador para o framebuffer legado e removida uma regra de dependência de imagens com caminho relativo inválido no sub-build; as imagens são geradas antes da compilação recursiva.
- Encurtados os textos de instrução do Virtual Pad e localizados os estados do teste de entrada.
- Os caminhos das miniaturas agora usam a raiz do projeto 3DS nos contextos externo e recursivo do Make; os recortes foram ajustados para preservar as alças e os nomes dos modelos refletem os controles das imagens.


## 2026-12-15 — Renderer warning cleanup and mixed-band Wi-Fi

- Changed the 3DS bitmap font storage to `u8`, matching the glyph renderer return type and removing pointer-signedness warnings.
- Removed an unused renderer color variable.
- Documented mixed 2.4 GHz/5 GHz operation: the router must bridge the bands and permit client-to-client traffic; configured static-IP unicast can work across routed subnets when UDP port 6000 is allowed in both directions.
- Automatic discovery remains broadcast-based and is normally limited to the local broadcast domain. Guest/client isolation can still block communication.
- These changes do not alter protocol v1/v2, STOP TX, or START + SELECT behavior.
- Rebuild and Azahar validation are pending.


## 2026-12-15 — miniaturas transparentes e perfis individuais de Joy-Con

- O preparador agora gera miniaturas BGRA8 com fundo cinza removido por máscara
  conectada às bordas e suavização alfa; o framebuffer faz composição alfa sobre
  o cartão do tema, sem retângulo cinza/branco atrás dos controles.
- Adicionada arte raster própria do Switch Pro e miniaturas independentes para
  Joy-Con esquerdo e direito, além do par Joy-Con existente.
- A seleção passa a apresentar Switch Pro, Joy-Con, Joy-Con esquerdo, Joy-Con
  direito, DualSense, Xbox, Steam Deck e Retro.
- Os IDs antigos de 0 a 5 foram mantidos para preservar configurações já salvas;
  os novos Joy-Con individuais usam IDs 6 e 7.
- Os perfis de controle não alteram pacotes UDP, descoberta, STOP TX ou
  START + SELECT.
- Compilação 3DS e validação visual no Azahar ainda pendentes.


## 2026-12-16 — PSC e controle virtual sob demanda

- Portado para branch separada o ciclo PSC de suspensão/retomada anteriormente compilado e testado localmente.
- O módulo participa do PSC, destaca o controle antes de dormir e reabre o socket UDP após despertar.
- O controle virtual e o work buffer Hiddbg são anexados somente quando chega um pacote de entrada válido.
- O despertar não recria o controle automaticamente; a primeira entrada válida após a retomada faz a anexação sob demanda.
- `PADLINK_RELEASE` neutraliza e libera o controle virtual e o work buffer.
- Um timeout de 3 segundos sem entradas válidas libera o controle após desconexão inesperada.
- O loop mantém poll finito de 100 ms para atender PSC e verificar inatividade; os formatos UDP v1/v2 e o ACK v2 permanecem inalterados.
- NSP compilado com sucesso na worktree isolada `sys-padlink-qol-test`.
- Validação completa no Switch confirmada: nenhum controle virtual no boot sem transmissão; anexação no primeiro pacote válido; liberação imediata por STOP TX; liberação automática após 3 segundos sem entradas; retorno após suspensão/retomada, com nova anexação somente quando chegam entradas do 3DS.
- Revisão de robustez: a expiração da lease agora é verificada em toda iteração do loop, mesmo quando chegam datagramas UDP de diagnóstico ou inválidos; recompilação e confirmação em hardware desta última alteração pendentes.

## 2026-12-16 — PSC opcional para descoberta UDP

- A inicialização do sysmodule não encerra mais quando o registro no PSC falha.
- O servidor UDP continua iniciando sempre que o serviço de sockets consegue inicializar e associar a porta 6000.
- O PSC permanece responsável pela integração de eventos de suspensão/retomada quando disponível; sem ele, o loop de rede continua ativo e mantém a recuperação do socket por erro.
- A alteração evita que uma falha independente no serviço de energia impeça o 3DS de descobrir o Switch.
- Alteração estática revisada; build e teste no Switch ainda pendentes.
