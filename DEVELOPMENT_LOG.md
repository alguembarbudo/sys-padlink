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
