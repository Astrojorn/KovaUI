# KovaUI — painel de desenvolvimento, 31/12/2026

**Checkpoint local v0.36.0 + Unreleased KUI-33 (5fabb60): Kova check + 1/1 focal de 171 cadastrados (branch).** Thumbnail WIC headless first-frame aspect-fit, crop/metadata/alpha revalidados; 16 grupos nativos acumulados (fixture raster estendida). Sem GUI ou clipboard global; KUI-22 155/155 completo historico, nao repetido. Nao e pacote/release publicada.

[Abrir painel técnico local](../painel-tecnico/index.html) · [Histórico e roadmap](ROADMAP.md) · [Changelog](../CHANGELOG.md) · [Validação atual](VALIDATION-UNRELEASED.md)

## Entregas atuais

| Marco | Testes do checkpoint | Prova/limite |
|---|---:|---|
| KUI-15 spans rich | 136/136 | DirectWrite/WIC offscreen, estilos, RGB e geometria UTF-8/ZWJ; 4.096 bytes, 256 runs, 64 handles, 8 brushes por target; não é parser Markdown nem editor completo. |
| KUI-16 Text/LiveRegion | 138/138 | UIA opt-in estático, IDs estáveis, 128 nós, 255 UTF16; provider headless e COM histórico. Não expor texto ordinário nem prometer fala do Narrator. |
| KUI-17 compact labels | 140/140 | 96 DPI 349→638/638 pixels; 144 DPI 791→1317/1337 (~98,5%), 18-DIP row, 14-DIP font; >=19 DIP recomendado. |
| KUI-18 Alt/cancel rollback | 144/144 | 8 masks, move/resize snapshot, índice refit, orphan release ignorado, opt-in; comportamento legado permanece. |
| KUI-19 PlainTextClipboard | 148/148 | Local-first; CF_UNICODETEXT opt-in autorizado, 64 KiB padrao/1 MiB maximo, token de sequencia, ABI deny-only e Clang Werror. Clipboard real nao acessado. [Contrato](PLAIN-CLIPBOARD.md). |
| KUI-20 camera direta e wheel horizontal | 152/152 release (main + branch) | 4096 cards, endpoint f32 contra oracle f64, idle opt-in, floor configuravel; per-window horizontal/raw ticks; hidden 96/144 DPI, 19 exes compilados. Main check/test release confirmados; QA native e exes sao da branch. [Contrato](direct-camera.md). |
| KUI-21 key lifecycle | 152 baseline, check branch | KEY_UP/CANCEL, repeat opt-in e purge por janela; 14/14 checks hidden HWND A/B na branch 5f1f18a, sem input/foco global. [Contrato](KEY-LIFECYCLE.md). |
| KUI-22 fundo/alinhamento | 155/155 release (branch) | WIC red441/blue1345, selection278/glyph225, clip745; alinhamento x0/3.99/7.98. Hidden consumer mixed/64-slot rollback exit0; 48 LF/64 slots globais, UIA rich ainda pendente. [Contrato](SPAN-DECORATION.md). |
| KUI-23 TabItem + blur | 2/2 focais de 157 cadastrados (branch) | UIA Tab/TabItem + Selection/SelectionItem reais, foco explicito, COM hidden e regressao TextPattern. Main fonte 6d2b211 integrada, PKMS 7073170 check/build; sem cliente UIA externo/Narrator. [Contrato](tab-selection-accessibility.md). |
| KUI-24 UIA rich geometry | 2/2 focais de 159 integrados | Branch bcb6bfd C Werror hidden provider actual mixed/UTF16/range/hit/clip/reuse/action identity; main 9f08c33 check. PKMS 18d9017 14/14 focal/build/hidden borrowed. Sem GUI/cliente externo/Narrator; viewport visivel simulado so em helper hidden. [Contrato](RICH-ACCESS-GEOMETRY.md). |
| KUI-25 UIA Canvas ListItem | 1/1 focal de 158 (branch); 160 integrados | List/ListItem/Selection real e multisselecao, 128 nodes, replace/add/remove, COM hidden; PKMS ce35054 check/build, L1 culling/clip, foco e revisao guardados. Cliente externo/Narrator e custo real pendentes. [Contrato](canvas-selection-accessibility.md). |
| KUI-26 Menu/MenuItem | 2/2 focais de 162 cadastrados (branch) | Invoke folha, ExpandCollapse só submenu real, sessão revogável e foco; provider COM hidden e C17 Werror; PKMS cb0d092 check/build e 15/15 focais observados, sem cliente externo/Narrator. [Contrato](MENU-ACCESSIBILITY.md). |
| KUI-27 OverlayScope | 3/3 focais de 165 cadastrados (branch) | Geometria modal/ancorada DIP, Tab trap, underlay ausente no registro UIA, press/release pareado, dismiss e retorno de foco; PKMS 04ceb99 Space picker/criação check/build e 2/2 focais. Sem GUI/Narrator ou provider Window/Dialog novo. [Contrato](OVERLAY-SCOPE.md). |
| KUI-28 cursor por janela | QA nativa focal; 3/3 anterior KUI-27, sem rerun | 10 cursores padrão, estado isolado por HWND próprio, WM_SETCURSOR cliente, recusa borrowed/shape inválido/active draw e reset. C17 compile/hidden 2 HWND. Sem input ou cursor global, sem GUI visível. [Contrato](CURSOR-SHAPE.md). |
| KUI-29 ActionIdSequence | 2/2 focais de 167 cadastrados | Faixa de IDs positivos reservada, geração monotônica sem reciclagem, invalidação de eventos antigos, redraw estável, sem wrap. Host deve manter alocador e validar revisões. [Contrato](ACTION-ID-SEQUENCE.md). |
| KUI-30 RasterClipboard | 2/2 focais de 169 cadastrados | WIC RGBA/crop PNG pixel-exact, limites, rejeicao sem perder pacote local e exportacao opt-in. C17 Werror; sem GUI, global autorizado nao verificado. [Contrato](RASTER-CLIPBOARD.md). |
| KUI-31 parágrafos nativos com tamanho/inset | 2/2 QA nativas ocultas (sem nova suíte de modelo) | `create_styled` opt-in, caret/hit/seleção de tamanho e x reais, clip, snapshot UIA e chave de ação stale; check, C17 Werror e consumer release exit0. [Contrato](STYLED-PARAGRAPHS.md). |
| KUI-32 raster image info | 1/1 focal de 170 cadastrados | WIC first-frame GetSize sem renderer/encoder/slot, C17 Werror PNG/BMP e bounds; crop real continua obrigatorio. PKMS 028b6de 2/2 focal e probe headless CAS/undo exit0. [Contrato](RASTER-CLIPBOARD.md). |
| KUI-33 thumbnail raster | 1/1 focal de 171 cadastrados | WIC Fant aspect-fit ate 256, no-upscale e headless pixel-exact; PKMS 63768e3 2/2 focal de470 e build da galeria atual Space. [Contrato](RASTER-CLIPBOARD.md). |

No checkpoint KUI-18 anterior, o provider à base de snapshots passou stress 128 slots (129 Name/130 live/257 setting eventos no conjunto), 10/10 equivalências de pixels legadas sem divergência; rich spans offscreen 3 linhas/3 retângulos. Veja documentação [dos pilotos](UPSTREAM-PILOTS.md) e [validation](VALIDATION-UNRELEASED.md).

## Separar benchmark do toolkit de benchmark do app

- KovaUI **0.33.0** vs Tauri fixture equivalente 10k virtual list: RAM residente privada 16,234 vs 78,289 MiB; VRAM atribuída 17,887 vs 24,137 MiB; ready title 159 vs 501 ms. Histórico de fixture simples, não v0.36+ nem Anvil completo. [Fonte e método](TAURI-COMPARISON.md).
- Aplicativos, **PKMS2 0.0.30 (KovaUI/Kova) vs referência Anvil Tauri 0.7.6 adaptada para isolamento**, fixture de 11 abas, viewport 1318×804/144 DPI: 18 snapshots por versão, RAM privada residente inicial 19,027/130,656 MiB, editor 19,566/152,781 MiB, redo 19,617/156,203 MiB. Redução observada entre 85,44–87,44% nestas fases. VRAM dedicada 24,199 vs 67,637–89,387 MiB nas medianas de estado; CPU total observada abaixo da resolução no Kova e 0,03015% Tauri, com ruído global em 4/18 e 5/18 intervalos. Esses números são de código de aplicativo completo e árvore de processos, não ganhos intrínsecos de KovaUI, linguagem ou benchmark ativo. Provas permanecem no projeto experimental PKMS2, arquivos reports/MATCHED-REPLAY-030.md e reports/RESOURCES-REPLAY-030.md. Sem comparação 1:1 integral/ISO de editor, GPU frame timing ou migração em produção.
- O piloto PKMS2 0.0.31-pre valida edição rica sintética/dirty guard e cancelamento de arraste. Ainda precisa reproduzir UI e funções reais do editor Tauri, estados do drawer e preferências de estilo. Não converter a lista de testes em percentual de paridade.

## Próximos passos

1. Validar rich toolbar compacta/docked e estados UIA do documento no consumidor com viewport/DPI pareados; completar fonte/fundo, alinhamento, case, editor/atalhos e IME/clipboard isolado sem prometer recursos antes de integrar.
2. Robustez: cancelamento/capture, múltiplas janelas, DPI, recuperação de target, long soak e rastreamento de alocações; testes reais Narrator/IME em ambiente autorizado. APIs opt-in, sem exposição de texto privado.
3. Benchmark ativo pareado com fixtures 100/1000/4096 cards no aplicativo, trajetórias e pressupostos iguais; medir CPU/GPU/VRAM/EX2 e frame presentation somente com instrumentação válida. Não trazer 10k cards do toolkit para parser do app como prova de capacidade.
4. Repetir toolkit standalone no mesmo escopo/versões em cenário leve e ativo, separar dados de apps. Revisar documentação, compatibilidade, releases e pacote só após suíte total.
5. Continuar roteiro para 1.0 (layout/docking e semântica UIA global, plataforma real verificada, documentação, gestão de recursos). Não publicar automaticamente nem alterar fluxo do Anvil de produção.

Painel local: execute painel-tecnico/atualizar.ps1 para regenerar o HTML a partir de status.json, painel-tecnico/testar.ps1 para verificar schema/links/reprodução; o launcher apenas abre manualmente o HTML local. Nada de rede, WebView ou dependência no runtime KovaUI.

KUI-34: TransientNotice, 1/1 focal (172 cadastrados); componente de notificações temporárias sem idle polling; consumidor dd78f93. KUI35 RangeValue em integração.

KUI-35 (62118f6): Slider/RangeValue nativo real, entrada local e eventos tipados com quantizacao e guarda de owner/sessao/revisao. Validacao focal 3/3 de175 cadastrados e duas fixtures C ocultas (COM e wire). Consumidor grafico PKMS2 ac1c56b, 2/2 focais e build; ajustes reais do grafo preservam preview temporario e commit no release, sem Invoke artificial. Zoom preserva os botoes da referencia. Sem novo pacote, GUI visivel ou comparacao de performance. Ver RANGE-SLIDER.md.
